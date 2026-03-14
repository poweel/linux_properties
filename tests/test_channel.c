/*
 * Copyright (C) 2024 Embedded Property System
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 */

/**
 * @file test_channel.c
 * @brief Tests for the lightweight many-to-one communication channel
 */

#include "channel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <pthread.h>
#include <unistd.h>

static int test_count  = 0;
static int test_passed = 0;

#define RUN_TEST(test_func) do { \
    test_count++; \
    printf("Running " #test_func "... "); \
    fflush(stdout); \
    if (test_func()) { \
        printf("PASS\n"); \
        test_passed++; \
    } else { \
        printf("FAIL\n"); \
    } \
} while (0)

/* --------------------------------------------------------------------------
 * Basic creation / destruction
 * -------------------------------------------------------------------------- */

static int test_create_destroy(void)
{
    /* Valid power-of-two sizes */
    channel_t *ch = channel_create(64);
    if (!ch) return 0;
    channel_destroy(ch);

    ch = channel_create(1024);
    if (!ch) return 0;
    channel_destroy(ch);

    /* Invalid sizes must fail */
    if (channel_create(0))   return 0;
    if (channel_create(1))   return 0;  /* < 2 */
    if (channel_create(63))  return 0;  /* not power of two */
    if (channel_create(100)) return 0;

    return 1;
}

/* --------------------------------------------------------------------------
 * Non-blocking single-threaded write / read
 * -------------------------------------------------------------------------- */

static int test_nonblocking_write_read(void)
{
    channel_t *ch = channel_create(16);
    if (!ch) return 0;

    const char *msg = "Hello";
    size_t      len = strlen(msg);

    /* Write should succeed */
    if (channel_write(ch, msg, len, CHANNEL_NONBLOCKING) != 0) {
        channel_destroy(ch);
        return 0;
    }

    /* data_len / space_len queries */
    if (channel_data_len(ch)  != len)       { channel_destroy(ch); return 0; }
    if (channel_space_len(ch) != 16 - len)  { channel_destroy(ch); return 0; }

    /* Read back */
    char buf[16] = {0};
    int  ret = channel_read(ch, buf, len, CHANNEL_NONBLOCKING);
    if (ret != (int)len)             { channel_destroy(ch); return 0; }
    if (memcmp(buf, msg, len) != 0)  { channel_destroy(ch); return 0; }

    /* Buffer should now be empty */
    if (channel_data_len(ch) != 0) { channel_destroy(ch); return 0; }

    channel_destroy(ch);
    return 1;
}

/* --------------------------------------------------------------------------
 * Non-blocking overflow: write more than capacity
 * -------------------------------------------------------------------------- */

static int test_nonblocking_full(void)
{
    channel_t *ch = channel_create(8);
    if (!ch) return 0;

    uint8_t data[8] = {1, 2, 3, 4, 5, 6, 7, 8};

    /* Fill the buffer completely */
    if (channel_write(ch, data, 8, CHANNEL_NONBLOCKING) != 0) {
        channel_destroy(ch);
        return 0;
    }

    /* One more byte must fail in non-blocking mode */
    uint8_t extra = 0xff;
    if (channel_write(ch, &extra, 1, CHANNEL_NONBLOCKING) != -1) {
        channel_destroy(ch);
        return 0;
    }

    channel_destroy(ch);
    return 1;
}

/* --------------------------------------------------------------------------
 * Non-blocking underflow: read from empty buffer
 * -------------------------------------------------------------------------- */

static int test_nonblocking_empty(void)
{
    channel_t *ch = channel_create(8);
    if (!ch) return 0;

    uint8_t buf[4];
    if (channel_read(ch, buf, 4, CHANNEL_NONBLOCKING) != -1) {
        channel_destroy(ch);
        return 0;
    }

    channel_destroy(ch);
    return 1;
}

/* --------------------------------------------------------------------------
 * Wrap-around: fill / drain multiple times to exercise ring logic
 * -------------------------------------------------------------------------- */

static int test_wraparound(void)
{
    channel_t *ch = channel_create(8);
    if (!ch) return 0;

    uint8_t wbuf[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    uint8_t rbuf[4] = {0};

    for (int i = 0; i < 10; i++) {
        wbuf[0] = (uint8_t)i;
        if (channel_write(ch, wbuf, 4, CHANNEL_NONBLOCKING) != 0) {
            channel_destroy(ch);
            return 0;
        }
        int ret = channel_read(ch, rbuf, 4, CHANNEL_NONBLOCKING);
        if (ret != 4 || rbuf[0] != (uint8_t)i || rbuf[1] != 0xBB) {
            channel_destroy(ch);
            return 0;
        }
    }

    channel_destroy(ch);
    return 1;
}

/* --------------------------------------------------------------------------
 * Blocking write: producer/consumer threads
 * -------------------------------------------------------------------------- */

#define PROD_ITEMS 20

typedef struct {
    channel_t *ch;
    int        id;
} thread_arg_t;

static void *producer_thread(void *arg)
{
    thread_arg_t *ta = (thread_arg_t *)arg;
    for (int i = 0; i < PROD_ITEMS; i++) {
        uint8_t byte = (uint8_t)(ta->id * PROD_ITEMS + i);
        channel_write(ta->ch, &byte, 1, CHANNEL_BLOCKING);
        usleep(500);
    }
    return NULL;
}

static int test_blocking_many_writers(void)
{
#define NUM_WRITERS 4
    channel_t    *ch = channel_create(16);
    if (!ch) return 0;

    pthread_t    threads[NUM_WRITERS];
    thread_arg_t args[NUM_WRITERS];

    for (int i = 0; i < NUM_WRITERS; i++) {
        args[i].ch = ch;
        args[i].id = i;
        pthread_create(&threads[i], NULL, producer_thread, &args[i]);
    }

    int total = NUM_WRITERS * PROD_ITEMS;
    for (int i = 0; i < total; i++) {
        uint8_t byte;
        int ret = channel_read(ch, &byte, 1, CHANNEL_BLOCKING);
        if (ret != 1) {
            /* drain remaining and fail */
            for (int j = 0; j < NUM_WRITERS; j++) {
                pthread_join(threads[j], NULL);
            }
            channel_destroy(ch);
            return 0;
        }
    }

    for (int i = 0; i < NUM_WRITERS; i++) {
        pthread_join(threads[i], NULL);
    }

    channel_destroy(ch);
    return 1;
#undef NUM_WRITERS
}

/* --------------------------------------------------------------------------
 * Blocking read: reader waits for data produced by a delayed writer
 * -------------------------------------------------------------------------- */

typedef struct {
    channel_t  *ch;
    const char *msg;
    int         delay_us;
} delayed_write_arg_t;

static void *delayed_writer_thread(void *arg)
{
    delayed_write_arg_t *a = (delayed_write_arg_t *)arg;
    usleep(a->delay_us);
    channel_write(a->ch, a->msg, strlen(a->msg), CHANNEL_BLOCKING);
    return NULL;
}

static int test_blocking_read_waits(void)
{
    channel_t *ch = channel_create(64);
    if (!ch) return 0;

    const char          *msg = "WakeUp";
    delayed_write_arg_t  arg = { ch, msg, 30000 /* 30 ms */ };

    pthread_t tid;
    pthread_create(&tid, NULL, delayed_writer_thread, &arg);

    char buf[16] = {0};
    int  ret = channel_read(ch, buf, strlen(msg), CHANNEL_BLOCKING);

    pthread_join(tid, NULL);

    if (ret != (int)strlen(msg) || memcmp(buf, msg, strlen(msg)) != 0) {
        channel_destroy(ch);
        return 0;
    }

    channel_destroy(ch);
    return 1;
}

/* --------------------------------------------------------------------------
 * Blocking write: writer waits while reader drains after a delay
 * -------------------------------------------------------------------------- */

typedef struct {
    channel_t *ch;
    size_t     read_len;
    int        delay_us;
} delayed_read_arg_t;

static void *delayed_reader_thread(void *arg)
{
    delayed_read_arg_t *a = (delayed_read_arg_t *)arg;
    usleep(a->delay_us);
    uint8_t *buf = malloc(a->read_len);
    if (buf) {
        channel_read(a->ch, buf, a->read_len, CHANNEL_BLOCKING);
        free(buf);
    }
    return NULL;
}

static int test_blocking_write_waits(void)
{
    /* 8-byte buffer; we will fill it and then try to write 4 more bytes */
    channel_t *ch = channel_create(8);
    if (!ch) return 0;

    uint8_t fill[8] = {0};
    if (channel_write(ch, fill, 8, CHANNEL_NONBLOCKING) != 0) {
        channel_destroy(ch);
        return 0;
    }

    /* Launch a reader that will drain 4 bytes after 30 ms */
    delayed_read_arg_t arg = { ch, 4, 30000 };
    pthread_t tid;
    pthread_create(&tid, NULL, delayed_reader_thread, &arg);

    /* This write must block until the reader creates room */
    uint8_t extra[4] = {0xDE, 0xAD, 0xBE, 0xEF};
    int ret = channel_write(ch, extra, 4, CHANNEL_BLOCKING);

    pthread_join(tid, NULL);

    if (ret != 0) {
        channel_destroy(ch);
        return 0;
    }

    channel_destroy(ch);
    return 1;
}

/* --------------------------------------------------------------------------
 * Large message spanning the entire buffer
 * -------------------------------------------------------------------------- */

static int test_full_capacity_message(void)
{
    const size_t cap = 256;
    channel_t   *ch  = channel_create(cap);
    if (!ch) return 0;

    uint8_t *wbuf = malloc(cap);
    uint8_t *rbuf = malloc(cap);
    if (!wbuf || !rbuf) {
        free(wbuf); free(rbuf);
        channel_destroy(ch);
        return 0;
    }

    for (size_t i = 0; i < cap; i++) {
        wbuf[i] = (uint8_t)(i & 0xFF);
    }

    if (channel_write(ch, wbuf, cap, CHANNEL_NONBLOCKING) != 0) {
        free(wbuf); free(rbuf);
        channel_destroy(ch);
        return 0;
    }
    if (channel_data_len(ch) != cap) {
        free(wbuf); free(rbuf);
        channel_destroy(ch);
        return 0;
    }

    int ret = channel_read(ch, rbuf, cap, CHANNEL_NONBLOCKING);
    if (ret != (int)cap || memcmp(wbuf, rbuf, cap) != 0) {
        free(wbuf); free(rbuf);
        channel_destroy(ch);
        return 0;
    }

    free(wbuf); free(rbuf);
    channel_destroy(ch);
    return 1;
}

/* --------------------------------------------------------------------------
 * NULL / invalid-argument safety
 * -------------------------------------------------------------------------- */

static int test_null_safety(void)
{
    /* NULL channel */
    if (channel_write(NULL, "x", 1, CHANNEL_NONBLOCKING) != -1) return 0;
    char null_read_buf[1];
    if (channel_read(NULL, null_read_buf, 1, CHANNEL_NONBLOCKING) != -1) return 0;
    if (channel_data_len(NULL)  != 0) return 0;
    if (channel_space_len(NULL) != 0) return 0;

    channel_t *ch = channel_create(8);
    if (!ch) return 0;

    /* NULL data pointer */
    if (channel_write(ch, NULL, 1, CHANNEL_NONBLOCKING) != -1) {
        channel_destroy(ch); return 0;
    }
    if (channel_read(ch, NULL, 1, CHANNEL_NONBLOCKING) != -1) {
        channel_destroy(ch); return 0;
    }

    /* len > capacity */
    uint8_t buf[16] = {0};
    if (channel_write(ch, buf, 9, CHANNEL_NONBLOCKING) != -1) {
        channel_destroy(ch); return 0;
    }
    if (channel_read(ch, buf, 9, CHANNEL_NONBLOCKING) != -1) {
        channel_destroy(ch); return 0;
    }

    /* Zero-length operations are no-ops */
    if (channel_write(ch, buf, 0, CHANNEL_NONBLOCKING) != 0) {
        channel_destroy(ch); return 0;
    }
    if (channel_read(ch, buf, 0, CHANNEL_NONBLOCKING) != 0) {
        channel_destroy(ch); return 0;
    }

    channel_destroy(ch);
    return 1;
}

/* --------------------------------------------------------------------------
 * main
 * -------------------------------------------------------------------------- */

int main(void)
{
    printf("=== Channel Tests ===\n\n");

    RUN_TEST(test_create_destroy);
    RUN_TEST(test_nonblocking_write_read);
    RUN_TEST(test_nonblocking_full);
    RUN_TEST(test_nonblocking_empty);
    RUN_TEST(test_wraparound);
    RUN_TEST(test_full_capacity_message);
    RUN_TEST(test_null_safety);
    RUN_TEST(test_blocking_read_waits);
    RUN_TEST(test_blocking_write_waits);
    RUN_TEST(test_blocking_many_writers);

    printf("\n=== Test Results ===\n");
    printf("Tests run:    %d\n", test_count);
    printf("Tests passed: %d\n", test_passed);
    printf("Tests failed: %d\n", test_count - test_passed);

    if (test_passed == test_count) {
        printf("All tests PASSED!\n");
        return 0;
    } else {
        printf("Some tests FAILED!\n");
        return 1;
    }
}
