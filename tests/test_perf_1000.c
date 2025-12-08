/*
 * Copyright (C) 2024 Embedded Property System
 * 
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 */

#include "system_properties.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdint.h>
#include <sys/socket.h>
#include <sys/types.h>

#define NUM_TEST_PROPERTIES 6000

static char* test_properties[NUM_TEST_PROPERTIES];

// Get current time in microseconds
static uint64_t get_time_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

// Simple MIPS inline-assembly memcpy-like function for benchmarking
static void *mips_memcpy_asm(void *dst, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;

    size_t n_words = n / 4;
    size_t n_tail = n % 4;

    if (n_words) {
        __asm__ volatile (
            "1:\n\t"
            "beqz   %0, 2f\n\t"
            "nop\n\t"
            "lw     $t0, 0(%1)\n\t"
            "sw     $t0, 0(%2)\n\t"
            "addiu  %1, %1, 4\n\t"
            "addiu  %2, %2, 4\n\t"
            "addiu  %0, %0, -1\n\t"
            "b      1b\n\t"
            "nop\n\t"
            "2:\n\t"
            : "+r" (n_words), "+r" (s), "+r" (d)
            :
            : "t0", "memory"
        );
    }

    while (n_tail--) {
        *d++ = *s++;
    }

    return dst;
}

// Benchmark the MIPS inline-asm memcpy by copying 1 MiB
static void test_mips_memcpy_asm_1m(void) {
    const size_t bytes = 1024 * 1024; // 1 MiB
    unsigned char *src = (unsigned char *)malloc(bytes);
    unsigned char *dst = (unsigned char *)malloc(bytes);
    if (!src || !dst) {
        fprintf(stderr, "Failed to allocate buffers for mips_memcpy_asm test\n");
        free(src);
        free(dst);
        return;
    }

    for (size_t i = 0; i < bytes; ++i) {
        src[i] = (unsigned char)(i & 0xFFu);
    }

    mips_memcpy_asm(dst, src, bytes);

    const int runs = 5;
    uint64_t best = UINT64_MAX;
    uint64_t sum = 0;

    for (int i = 0; i < runs; ++i) {
        uint64_t start = get_time_us();
        mips_memcpy_asm(dst, src, bytes);
        uint64_t end = get_time_us();
        uint64_t elapsed = end - start;
        if (elapsed < best) best = elapsed;
        sum += elapsed;
    }

    double best_s = best / 1000000.0;
    double mean_s = (sum / (double)runs) / 1000000.0;
    double best_mb_s = bytes / (1024.0 * 1024.0) / best_s;
    double mean_mb_s = bytes / (1024.0 * 1024.0) / mean_s;

    printf("\n=== mips_memcpy_asm 1MiB Benchmark ===\n");
    printf("Size: %zu bytes (1 MiB), runs=%d\n", bytes, runs);
    printf("Best: %llu us (%.6f s), Throughput: %.2f MiB/s\n",
           (unsigned long long)best, best_s, best_mb_s);
    printf("Mean: %llu us (%.6f s), Throughput: %.2f MiB/s\n",
           (unsigned long long)(sum / runs), mean_s, mean_mb_s);

    free(src);
    free(dst);
}

// Unix domain socket throughput test helper: one message size
static void run_unix_socket_test_size(size_t msg_size) {
    const size_t total_bytes = 4 * 1024 * 1024;     // ~4 MiB per direction
    const size_t iterations  = total_bytes / msg_size;

    int sv[2] = { -1, -1 };
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
        perror("socketpair");
        return;
    }

    unsigned char *buf = (unsigned char *)malloc(msg_size);
    if (!buf) {
        fprintf(stderr, "Failed to allocate buffer for unix socket test (msg_size=%zu)\n", msg_size);
        close(sv[0]);
        close(sv[1]);
        return;
    }

    for (size_t i = 0; i < msg_size; ++i) {
        buf[i] = (unsigned char)(i & 0xFFu);
    }

    uint64_t start = get_time_us();
    size_t sent_total = 0;
    size_t recv_total = 0;

    for (size_t i = 0; i < iterations; ++i) {
        size_t off = 0;
        while (off < msg_size) {
            ssize_t n = send(sv[0], buf + off, msg_size - off, 0);
            if (n <= 0) {
                perror("send");
                goto out;
            }
            off += (size_t)n;
            sent_total += (size_t)n;
        }

        off = 0;
        while (off < msg_size) {
            ssize_t n = recv(sv[1], buf + off, msg_size - off, 0);
            if (n <= 0) {
                perror("recv");
                goto out;
            }
            off += (size_t)n;
            recv_total += (size_t)n;
        }
    }

out:;
    {
        uint64_t end = get_time_us();
        uint64_t elapsed = (end > start) ? (end - start) : 0;

        double elapsed_s = elapsed / 1000000.0;
        double sent_mib  = sent_total / (1024.0 * 1024.0);
        double recv_mib  = recv_total / (1024.0 * 1024.0);
        double thr_send  = elapsed_s > 0.0 ? sent_mib / elapsed_s : 0.0;
        double thr_recv  = elapsed_s > 0.0 ? recv_mib / elapsed_s : 0.0;
        double msgs_per_sec = elapsed_s > 0.0 ? iterations / elapsed_s : 0.0;

        printf("  [msg_size=%5zu] iterations=%5zu, elapsed=%8llu us (%.6f s)\n",
               msg_size, iterations, (unsigned long long)elapsed, elapsed_s);
        printf("    bytes: sent=%zu (%.2f MiB), recv=%zu (%.2f MiB)\n",
               sent_total, sent_mib, recv_total, recv_mib);
        printf("    throughput: send=%.2f MiB/s, recv=%.2f MiB/s, msgs=%.2f /s\n",
               thr_send, thr_recv, msgs_per_sec);
    }

    free(buf);
    close(sv[0]);
    close(sv[1]);
}

// Run unix domain socket throughput tests for several message sizes
static void test_unix_socket_throughput(void) {
    const size_t sizes[] = { 64, 512, 1500, 4000 };
    const size_t count = sizeof(sizes) / sizeof(sizes[0]);

    printf("\n=== Unix Domain Socket Throughput Test (socketpair, multi-size) ===\n");
    for (size_t i = 0; i < count; ++i) {
        run_unix_socket_test_size(sizes[i]);
    }
}

static void init_test_properties(void) {
    for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
        char* name = malloc(64);
        snprintf(name, 64, "test%d.perf%d.prop%d", i % 10, i % 10, i);
        test_properties[i] = name;
    }
}

static void cleanup_test_properties(void) {
    for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
        free(test_properties[i]);
    }
}

static void test_set_1000_properties(void) {
    printf("\n=== Setting %d Properties ===\n", NUM_TEST_PROPERTIES);
    
    uint64_t start = get_time_us();
    
    for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
        char value[32];
        snprintf(value, sizeof(value), "val%d", i);
        int ret = property_set(test_properties[i], value);
        if (ret < 0) {
            fprintf(stderr, "Failed to set property %s\n", test_properties[i]);
        }
    }
    
    uint64_t end = get_time_us();
    uint64_t elapsed = end - start;
    
    printf("Time elapsed: %llu us (%.3f s)\n", 
           (unsigned long long)elapsed, elapsed / 1000000.0);
    printf("Average time per set: %.3f us\n", elapsed / (double)NUM_TEST_PROPERTIES);
    printf("Throughput: %.2f ops/sec\n", NUM_TEST_PROPERTIES * 1000000.0 / elapsed);
}

static void test_traverse_1000_properties(void) {
    printf("\n=== Traversing (Get) %d Properties ===\n", NUM_TEST_PROPERTIES);
    
    char value[PROP_VALUE_MAX];
    uint64_t start = get_time_us();
    
    for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
        int len = property_get(test_properties[i], value, sizeof(value));
        if (len <= 0) {
             fprintf(stderr, "Failed to get property %s\n", test_properties[i]);
        }
    }
    
    uint64_t end = get_time_us();
    uint64_t elapsed = end - start;
    
    printf("Time elapsed: %llu us (%.3f s)\n", 
           (unsigned long long)elapsed, elapsed / 1000000.0);
    printf("Average time per get: %.3f us\n", elapsed / (double)NUM_TEST_PROPERTIES);
    printf("Throughput: %.2f ops/sec\n", NUM_TEST_PROPERTIES * 1000000.0 / elapsed);
}

struct foreach_ctx {
    char* buf;
    size_t size;
    size_t off;
    int count;
};

// Callback for property_foreach: append "key=value" lines into buffer
static void prop_callback(const struct prop_info *pi, const char* name, const char* value, uint32_t serial, void *cookie) {
    (void)pi;
    (void)serial;
    struct foreach_ctx* ctx = (struct foreach_ctx*)cookie;
    if (!ctx || !ctx->buf || ctx->size == 0) {
        return;
    }

    // Reserve space for "key=value\n" and terminator guard
    int written = snprintf(ctx->buf + ctx->off, ctx->size - ctx->off, "%s=%s\n", name, value);
    if (written > 0) {
        size_t w = (size_t)written;
        if (ctx->off + w < ctx->size) {
            ctx->off += w;
        } else {
            // Truncate if buffer is insufficient
            ctx->off = ctx->size - 1;
            ctx->buf[ctx->off] = '\0';
        }
    }
    ctx->count++;
}

static void test_foreach_traversal(void) {
    printf("\n=== Foreach Traversal of All Properties ===\n");

    // Allocate a single buffer to hold all key=value lines
    const size_t line_max = PROP_NAME_MAX + PROP_VALUE_MAX + 2; // '=' and '\n'
    const size_t buf_size = line_max * NUM_TEST_PROPERTIES;
    char* buf = (char*)malloc(buf_size);
    if (!buf) {
        fprintf(stderr, "Failed to allocate buffer for foreach output\n");
        return;
    }
    buf[0] = '\0';

    struct foreach_ctx ctx = {
        .buf = buf,
        .size = buf_size,
        .off = 0,
        .count = 0,
    };

    uint64_t start = get_time_us();
    property_foreach(prop_callback, &ctx);
    uint64_t end = get_time_us();
    uint64_t elapsed = end - start;

    // Ensure buffer is null-terminated for safe string handling
    if (ctx.off < ctx.size) {
        ctx.buf[ctx.off] = '\0';
    } else {
        ctx.buf[ctx.size - 1] = '\0';
    }

    printf("Total properties found: %d\n", ctx.count);
    printf("Buffered bytes: %zu (capacity %zu)\n", ctx.off, ctx.size);
    printf("Final buffer data size: %zu bytes\n", ctx.off);
    printf("Time elapsed: %llu us (%.3f s)\n",
           (unsigned long long)elapsed, elapsed / 1000000.0);
    double avg_us = ctx.count ? (double)elapsed / ctx.count : 0.0;
    printf("Average time per entry: %.3f us\n", avg_us);

    // Capture first 2 and last 2 lines with line numbers
    struct line_view {
        const char* ptr;
        size_t len;
        int idx;
    };

    struct line_view heads[2];
    struct line_view tails[2];
    int head_count = 0;
    int tail_count = 0;
    int total_lines = 0;

    for (size_t i = 0; i < ctx.off;) {
        const char* line_start = ctx.buf + i;
        const char* nl = memchr(line_start, '\n', ctx.off - i);
        size_t line_len = nl ? (size_t)(nl - line_start) : ctx.off - i;

        if (head_count < 2) {
            heads[head_count].ptr = line_start;
            heads[head_count].len = line_len;
            heads[head_count].idx = total_lines;
            head_count++;
        }

        if (tail_count < 2) {
            tails[tail_count].ptr = line_start;
            tails[tail_count].len = line_len;
            tails[tail_count].idx = total_lines;
            tail_count++;
        } else {
            tails[0] = tails[1];
            tails[1].ptr = line_start;
            tails[1].len = line_len;
            tails[1].idx = total_lines;
        }

        total_lines++;
        i += line_len + 1; // skip newline
    }

    for (int i = 0; i < head_count; i++) {
        printf("[line %04d] %.*s\n", heads[i].idx, (int)heads[i].len, heads[i].ptr);
    }
    // Avoid duplicate prints if fewer than 4 lines
    int skip_head_overlap = (head_count == 2 && tail_count == 2 && heads[1].idx == tails[0].idx);
    int start_tail = skip_head_overlap ? 1 : 0;
    for (int i = start_tail; i < tail_count; i++) {
        printf("[line %04d] %.*s\n", tails[i].idx, (int)tails[i].len, tails[i].ptr);
    }

    free(buf);
}

int main(int argc, char** argv) {
    // Initialize property system
    if (property_system_init(NULL) < 0) {
        fprintf(stderr, "Failed to initialize property system\n");
        return 1;
    }
    
    init_test_properties();

    // Platform-level baselines first
    test_mips_memcpy_asm_1m();
    test_unix_socket_throughput();

    // Property system benchmarks
    test_set_1000_properties();
    test_traverse_1000_properties();
    test_foreach_traversal();
    
    cleanup_test_properties();
    
    return 0;
}
