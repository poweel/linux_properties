/*
 * Copyright (C) 2024 Embedded Property System
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "channel.h"

#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>

/**
 * @file channel.c
 * @brief Lightweight many-to-one inter-thread communication channel
 *
 * Design:
 *   - Ring buffer: fixed power-of-two capacity allocated at creation time.
 *     Read/write positions are monotonically increasing size_t counters.
 *     The actual buffer index is obtained with (pos & mask).  This avoids
 *     the head == tail ambiguity between "empty" and "full" without
 *     sacrificing one slot.
 *   - One mutex guards all accesses to the shared state.
 *   - cond_readable: broadcasted after every write so readers wake up.
 *   - cond_writable: broadcasted after every read so writers wake up.
 */

struct channel {
    uint8_t        *buf;          /* ring buffer storage            */
    size_t          size;         /* capacity in bytes (power of 2) */
    size_t          mask;         /* size - 1, used for fast modulo */
    size_t          read_pos;     /* monotonically increasing read  */
    size_t          write_pos;    /* monotonically increasing write */
    int             destroyed;    /* set to 1 to unblock waiters    */
    pthread_mutex_t mutex;
    pthread_cond_t  cond_readable;
    pthread_cond_t  cond_writable;
};

/* --------------------------------------------------------------------------
 * Internal helpers
 * -------------------------------------------------------------------------- */

/* Number of bytes currently stored in the buffer (caller holds mutex). */
static inline size_t buf_data_len(const struct channel *ch)
{
    return ch->write_pos - ch->read_pos;
}

/* Number of free bytes in the buffer (caller holds mutex). */
static inline size_t buf_space_len(const struct channel *ch)
{
    return ch->size - buf_data_len(ch);
}

/* Copy len bytes FROM data INTO the ring buffer starting at write_pos.
 * The caller must have already verified that len <= buf_space_len(ch). */
static void ring_write(struct channel *ch, const uint8_t *data, size_t len)
{
    size_t start = ch->write_pos & ch->mask;
    size_t end   = start + len;

    if (end <= ch->size) {
        /* Contiguous: fits without wrapping */
        memcpy(ch->buf + start, data, len);
    } else {
        /* Split: first chunk up to the end of the buffer, then wrap */
        size_t first = ch->size - start;
        memcpy(ch->buf + start, data,         first);
        memcpy(ch->buf,         data + first, len - first);
    }
    ch->write_pos += len;
}

/* Copy len bytes FROM the ring buffer starting at read_pos INTO buf.
 * The caller must have already verified that len <= buf_data_len(ch). */
static void ring_read(struct channel *ch, uint8_t *buf, size_t len)
{
    size_t start = ch->read_pos & ch->mask;
    size_t end   = start + len;

    if (end <= ch->size) {
        memcpy(buf, ch->buf + start, len);
    } else {
        size_t first = ch->size - start;
        memcpy(buf,         ch->buf + start, first);
        memcpy(buf + first, ch->buf,         len - first);
    }
    ch->read_pos += len;
}

/* Return 1 if n is a power of two and >= 2, else 0. */
static int is_power_of_two(size_t n)
{
    return (n >= 2) && ((n & (n - 1)) == 0);
}

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

channel_t *channel_create(size_t buf_size)
{
    if (!is_power_of_two(buf_size)) {
        return NULL;
    }

    struct channel *ch = calloc(1, sizeof(*ch));
    if (!ch) {
        return NULL;
    }

    ch->buf = malloc(buf_size);
    if (!ch->buf) {
        free(ch);
        return NULL;
    }

    ch->size      = buf_size;
    ch->mask      = buf_size - 1;
    ch->read_pos  = 0;
    ch->write_pos = 0;
    ch->destroyed = 0;

    if (pthread_mutex_init(&ch->mutex, NULL) != 0) {
        free(ch->buf);
        free(ch);
        return NULL;
    }
    if (pthread_cond_init(&ch->cond_readable, NULL) != 0) {
        pthread_mutex_destroy(&ch->mutex);
        free(ch->buf);
        free(ch);
        return NULL;
    }
    if (pthread_cond_init(&ch->cond_writable, NULL) != 0) {
        pthread_cond_destroy(&ch->cond_readable);
        pthread_mutex_destroy(&ch->mutex);
        free(ch->buf);
        free(ch);
        return NULL;
    }

    return ch;
}

void channel_destroy(channel_t *ch)
{
    if (!ch) {
        return;
    }

    pthread_mutex_lock(&ch->mutex);
    ch->destroyed = 1;
    pthread_cond_broadcast(&ch->cond_readable);
    pthread_cond_broadcast(&ch->cond_writable);
    pthread_mutex_unlock(&ch->mutex);

    pthread_cond_destroy(&ch->cond_readable);
    pthread_cond_destroy(&ch->cond_writable);
    pthread_mutex_destroy(&ch->mutex);
    free(ch->buf);
    free(ch);
}

int channel_write(channel_t *ch, const void *data, size_t len, int blocking)
{
    if (!ch || !data) {
        return -1;
    }
    if (len == 0) {
        return 0;
    }
    if (len > ch->size) {
        /* Impossible to fit even in an empty buffer */
        return -1;
    }

    pthread_mutex_lock(&ch->mutex);

    /* Wait until there is enough free space for the entire write */
    while (!ch->destroyed && buf_space_len(ch) < len) {
        if (!blocking) {
            pthread_mutex_unlock(&ch->mutex);
            return -1;
        }
        pthread_cond_wait(&ch->cond_writable, &ch->mutex);
    }

    if (ch->destroyed) {
        pthread_mutex_unlock(&ch->mutex);
        return -1;
    }

    ring_write(ch, (const uint8_t *)data, len);

    /* Wake up any reader waiting for data */
    pthread_cond_broadcast(&ch->cond_readable);
    pthread_mutex_unlock(&ch->mutex);

    return 0;
}

int channel_read(channel_t *ch, void *buf, size_t len, int blocking)
{
    if (!ch || !buf) {
        return -1;
    }
    if (len == 0) {
        return 0;
    }
    if (len > ch->size) {
        return -1;
    }

    pthread_mutex_lock(&ch->mutex);

    /* Wait until there are enough bytes to satisfy the full read */
    while (!ch->destroyed && buf_data_len(ch) < len) {
        if (!blocking) {
            pthread_mutex_unlock(&ch->mutex);
            return -1;
        }
        pthread_cond_wait(&ch->cond_readable, &ch->mutex);
    }

    if (ch->destroyed && buf_data_len(ch) < len) {
        pthread_mutex_unlock(&ch->mutex);
        return -1;
    }

    ring_read(ch, (uint8_t *)buf, len);

    /* Wake up any writer waiting for free space */
    pthread_cond_broadcast(&ch->cond_writable);
    pthread_mutex_unlock(&ch->mutex);

    return (int)len;
}

size_t channel_data_len(channel_t *ch)
{
    if (!ch) {
        return 0;
    }
    pthread_mutex_lock(&ch->mutex);
    size_t len = buf_data_len(ch);
    pthread_mutex_unlock(&ch->mutex);
    return len;
}

size_t channel_space_len(channel_t *ch)
{
    if (!ch) {
        return 0;
    }
    pthread_mutex_lock(&ch->mutex);
    size_t space = buf_space_len(ch);
    pthread_mutex_unlock(&ch->mutex);
    return space;
}
