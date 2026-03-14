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

#ifndef _CHANNEL_H
#define _CHANNEL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file channel.h
 * @brief Lightweight many-to-one inter-thread communication channel
 *
 * Implements a ring-buffer-based channel protected by a mutex and two
 * condition variables:
 *   - cond_readable: signalled when data becomes available for reading
 *   - cond_writable: signalled when space becomes available for writing
 *
 * Multiple writer threads may send data concurrently; a single reader
 * thread consumes the data.  Both blocking and non-blocking modes are
 * supported for every read/write call.
 *
 * The ring buffer size must be a power of two.
 */

/* Opaque channel handle */
typedef struct channel channel_t;

/** Flag: wait until the operation can complete */
#define CHANNEL_BLOCKING     1
/** Flag: return immediately with an error if the operation cannot complete */
#define CHANNEL_NONBLOCKING  0

/**
 * Create a channel with the given ring-buffer capacity.
 *
 * @param buf_size  Capacity in bytes.  Must be a power of two and >= 2.
 * @return          Pointer to the new channel, or NULL on failure.
 */
channel_t *channel_create(size_t buf_size);

/**
 * Destroy a channel and release all associated resources.
 *
 * Any threads currently blocked inside channel_read() or channel_write()
 * will be unblocked and will receive an error return value (-1).
 *
 * @param ch  Channel to destroy.
 */
void channel_destroy(channel_t *ch);

/**
 * Write @p len bytes from @p data into the channel.
 *
 * If the ring buffer does not have enough free space for the entire
 * write:
 *   - Blocking mode (CHANNEL_BLOCKING):   wait until space is available.
 *   - Non-blocking mode (CHANNEL_NONBLOCKING): return -1 immediately.
 *
 * @p len must be <= the channel capacity (buf_size passed to channel_create).
 *
 * @param ch       Target channel.
 * @param data     Source buffer.
 * @param len      Number of bytes to write.
 * @param blocking CHANNEL_BLOCKING or CHANNEL_NONBLOCKING.
 * @return         0 on success, -1 on error (buffer full in non-blocking
 *                 mode, invalid arguments, or channel destroyed).
 */
int channel_write(channel_t *ch, const void *data, size_t len, int blocking);

/**
 * Read exactly @p len bytes from the channel into @p buf.
 *
 * If the ring buffer does not contain enough data for the entire read:
 *   - Blocking mode (CHANNEL_BLOCKING):   wait until data is available.
 *   - Non-blocking mode (CHANNEL_NONBLOCKING): return -1 immediately.
 *
 * @p len must be <= the channel capacity (buf_size passed to channel_create).
 *
 * @param ch       Source channel.
 * @param buf      Destination buffer (must hold at least @p len bytes).
 * @param len      Number of bytes to read.
 * @param blocking CHANNEL_BLOCKING or CHANNEL_NONBLOCKING.
 * @return         Number of bytes read (== @p len) on success, -1 on error
 *                 (buffer empty in non-blocking mode, invalid arguments, or
 *                 channel destroyed).
 */
int channel_read(channel_t *ch, void *buf, size_t len, int blocking);

/**
 * Return the number of bytes currently stored in the channel.
 *
 * @param ch  Channel to query.
 * @return    Bytes available for reading, or 0 if @p ch is NULL.
 */
size_t channel_data_len(channel_t *ch);

/**
 * Return the number of bytes of free space currently available in the channel.
 *
 * @param ch  Channel to query.
 * @return    Bytes available for writing, or 0 if @p ch is NULL.
 */
size_t channel_space_len(channel_t *ch);

#ifdef __cplusplus
}
#endif

#endif /* _CHANNEL_H */
