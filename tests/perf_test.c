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
#include <pthread.h>

/**
 * @file perf_test.c
 * @brief Performance test for property system read/write operations
 */

#define TEST_PROPERTY_FILE "/tmp/properties"
#define NUM_TEST_PROPERTIES 100
#define NUM_READ_ITERATIONS 10000
#define NUM_WRITE_ITERATIONS 1000

static const char* test_properties[NUM_TEST_PROPERTIES];

// Generate test property names
static void init_test_properties(void) {
    for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
        char* name = malloc(32);
        snprintf(name, 32, "test.perf.prop%d", i);
        test_properties[i] = name;
    }
}

static void cleanup_test_properties(void) {
    for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
        free((void*)test_properties[i]);
    }
}

// Get current time in microseconds
static uint64_t get_time_us(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

// Test sequential read performance
static void test_sequential_reads(void) {
    printf("\n=== Sequential Read Performance Test ===\n");
    
    // Initialize properties
    for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
        char value[32];
        snprintf(value, sizeof(value), "value%d", i);
        property_set(test_properties[i], value);
    }
    
    char value[PROP_VALUE_MAX];
    uint64_t start = get_time_us();
    
    for (int iter = 0; iter < NUM_READ_ITERATIONS; iter++) {
        for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
            property_get(test_properties[i], value, sizeof(value));
        }
    }
    
    uint64_t end = get_time_us();
    uint64_t elapsed = end - start;
    uint64_t total_ops = (uint64_t)NUM_READ_ITERATIONS * NUM_TEST_PROPERTIES;
    
    printf("Total reads: %llu\n", (unsigned long long)total_ops);
    printf("Time elapsed: %llu us (%.3f s)\n", 
           (unsigned long long)elapsed, elapsed / 1000000.0);
    printf("Throughput: %.2f ops/sec\n", total_ops * 1000000.0 / elapsed);
    printf("Average latency: %.3f us/op\n", elapsed / (double)total_ops);
}

// Test sequential write performance
static void test_sequential_writes(void) {
    printf("\n=== Sequential Write Performance Test ===\n");
    
    char value[32];
    uint64_t start = get_time_us();
    
    for (int iter = 0; iter < NUM_WRITE_ITERATIONS; iter++) {
        for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
            snprintf(value, sizeof(value), "value%d_%d", i, iter);
            property_set(test_properties[i], value);
        }
    }
    
    uint64_t end = get_time_us();
    uint64_t elapsed = end - start;
    uint64_t total_ops = (uint64_t)NUM_WRITE_ITERATIONS * NUM_TEST_PROPERTIES;
    
    printf("Total writes: %llu\n", (unsigned long long)total_ops);
    printf("Time elapsed: %llu us (%.3f s)\n", 
           (unsigned long long)elapsed, elapsed / 1000000.0);
    printf("Throughput: %.2f ops/sec\n", total_ops * 1000000.0 / elapsed);
    printf("Average latency: %.3f us/op\n", elapsed / (double)total_ops);
}

// Test mixed read/write performance
static void test_mixed_operations(void) {
    printf("\n=== Mixed Read/Write Performance Test ===\n");
    
    // Initialize properties
    for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
        char value[32];
        snprintf(value, sizeof(value), "value%d", i);
        property_set(test_properties[i], value);
    }
    
    char value[PROP_VALUE_MAX];
    uint64_t start = get_time_us();
    uint64_t reads = 0, writes = 0;
    
    for (int iter = 0; iter < NUM_WRITE_ITERATIONS; iter++) {
        // Write to all properties
        for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
            snprintf(value, sizeof(value), "value%d_%d", i, iter);
            property_set(test_properties[i], value);
            writes++;
        }
        
        // Read from all properties (10x more reads than writes)
        for (int j = 0; j < 10; j++) {
            for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
                property_get(test_properties[i], value, sizeof(value));
                reads++;
            }
        }
    }
    
    uint64_t end = get_time_us();
    uint64_t elapsed = end - start;
    uint64_t total_ops = reads + writes;
    
    printf("Total operations: %llu (reads: %llu, writes: %llu)\n", 
           (unsigned long long)total_ops, 
           (unsigned long long)reads, 
           (unsigned long long)writes);
    printf("Time elapsed: %llu us (%.3f s)\n", 
           (unsigned long long)elapsed, elapsed / 1000000.0);
    printf("Throughput: %.2f ops/sec\n", total_ops * 1000000.0 / elapsed);
    printf("Read throughput: %.2f ops/sec\n", reads * 1000000.0 / elapsed);
    printf("Write throughput: %.2f ops/sec\n", writes * 1000000.0 / elapsed);
}

// Test concurrent read performance
#define NUM_READER_THREADS 4
static volatile int g_readers_running = 1;
static volatile uint32_t g_total_reads_high = 0;
static volatile uint32_t g_total_reads_low = 0;

static void* reader_thread_func(void* arg) {
    (void)arg;  // Unused parameter
    char value[PROP_VALUE_MAX];
    uint32_t local_reads = 0;
    
    while (g_readers_running) {
        for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
            property_get(test_properties[i], value, sizeof(value));
            local_reads++;
        }
    }
    
    // Use 32-bit atomic operations for 32-bit systems
    uint32_t old_val, new_val;
    do {
        old_val = g_total_reads_low;
        new_val = old_val + local_reads;
        if (new_val < old_val) {
            // Overflow, increment high part
            __sync_add_and_fetch(&g_total_reads_high, 1);
        }
    } while (!__sync_bool_compare_and_swap(&g_total_reads_low, old_val, new_val));
    
    return NULL;
}

static void test_concurrent_reads(void) {
    printf("\n=== Concurrent Read Performance Test ===\n");
    printf("Using %d reader threads\n", NUM_READER_THREADS);
    
    // Initialize properties
    for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
        char value[32];
        snprintf(value, sizeof(value), "value%d", i);
        property_set(test_properties[i], value);
    }
    
    pthread_t threads[NUM_READER_THREADS];
    g_readers_running = 1;
    g_total_reads_high = 0;
    g_total_reads_low = 0;
    
    uint64_t start = get_time_us();
    
    // Start reader threads
    for (int i = 0; i < NUM_READER_THREADS; i++) {
        pthread_create(&threads[i], NULL, reader_thread_func, NULL);
    }
    
    // Let threads run for 2 seconds
    sleep(2);
    g_readers_running = 0;
    
    // Wait for threads to complete
    for (int i = 0; i < NUM_READER_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
    
    uint64_t end = get_time_us();
    uint64_t elapsed = end - start;
    
    // Combine high and low parts
    uint64_t total_reads = ((uint64_t)g_total_reads_high << 32) | g_total_reads_low;
    
    printf("Total reads: %llu\n", (unsigned long long)total_reads);
    printf("Time elapsed: %llu us (%.3f s)\n", 
           (unsigned long long)elapsed, elapsed / 1000000.0);
    printf("Throughput: %.2f ops/sec\n", total_reads * 1000000.0 / elapsed);
    printf("Per-thread throughput: %.2f ops/sec\n", 
           total_reads * 1000000.0 / elapsed / NUM_READER_THREADS);
}

// Test property_find performance (most efficient read method)
static void test_property_find_performance(void) {
    printf("\n=== Property Find Performance Test ===\n");
    
    // Initialize properties
    for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
        char value[32];
        snprintf(value, sizeof(value), "value%d", i);
        property_set(test_properties[i], value);
    }
    
    uint64_t start = get_time_us();
    
    for (int iter = 0; iter < NUM_READ_ITERATIONS; iter++) {
        for (int i = 0; i < NUM_TEST_PROPERTIES; i++) {
            const struct prop_info* pi = property_find(test_properties[i]);
            if (pi) {
                // Just verify it's not NULL
                (void)pi;
            }
        }
    }
    
    uint64_t end = get_time_us();
    uint64_t elapsed = end - start;
    uint64_t total_ops = (uint64_t)NUM_READ_ITERATIONS * NUM_TEST_PROPERTIES;
    
    printf("Total finds: %llu\n", (unsigned long long)total_ops);
    printf("Time elapsed: %llu us (%.3f s)\n", 
           (unsigned long long)elapsed, elapsed / 1000000.0);
    printf("Throughput: %.2f ops/sec\n", total_ops * 1000000.0 / elapsed);
    printf("Average latency: %.3f us/op\n", elapsed / (double)total_ops);
}

int main(int argc, char* argv[]) {
    (void)argc;  // Unused parameter
    (void)argv;  // Unused parameter
    printf("=== Property System Performance Test ===\n");
    printf("Property file: %s\n", TEST_PROPERTY_FILE);
    printf("Test properties: %d\n", NUM_TEST_PROPERTIES);
    printf("Read iterations: %d\n", NUM_READ_ITERATIONS);
    printf("Write iterations: %d\n", NUM_WRITE_ITERATIONS);
    
    // Initialize test properties
    init_test_properties();
    
    // Initialize property system
    if (property_system_init(TEST_PROPERTY_FILE) < 0) {
        fprintf(stderr, "Failed to initialize property system\n");
        cleanup_test_properties();
        return 1;
    }
    
    // Run performance tests
    test_sequential_reads();
    test_sequential_writes();
    test_mixed_operations();
    test_concurrent_reads();
    test_property_find_performance();
    
    printf("\n=== Performance Test Completed ===\n");
    
    cleanup_test_properties();
    return 0;
}

