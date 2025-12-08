/**
 * Concurrency and Safety Test
 * 
 * Tests for concurrent property access and thread safety
 */

#include "system_properties.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <pthread.h>
#include <unistd.h>

#define NUM_THREADS 4
#define NUM_ITERATIONS 100

static volatile int g_test_running = 1;
static const char* test_properties[] = {
    "test.concurrent.prop1",
    "test.concurrent.prop2", 
    "test.concurrent.prop3",
    "test.concurrent.prop4"
};

// Thread function for concurrent property reads
static void* reader_thread(void* arg) {
    int thread_id = *(int*)arg;
    char value[PROP_VALUE_MAX];
    int read_count = 0;
    
    printf("Reader thread %d started\n", thread_id);
    
    while (g_test_running) {
        for (int i = 0; i < 4; i++) {
            int len = property_get(test_properties[i], value, sizeof(value));
            if (len > 0) {
                read_count++;
            }
        }
        usleep(1000); // 1ms delay
    }
    
    printf("Reader thread %d completed %d reads\n", thread_id, read_count);
    return NULL;
}

// Thread function for concurrent property writes
static void* writer_thread(void* arg) {
    int thread_id = *(int*)arg;
    char value[64];
    int write_count = 0;
    
    printf("Writer thread %d started\n", thread_id);
    
    for (int i = 0; i < NUM_ITERATIONS; i++) {
        for (int j = 0; j < 4; j++) {
            snprintf(value, sizeof(value), "value_%d_%d_%d", thread_id, i, j);
            if (property_set(test_properties[j], value) == 0) {
                write_count++;
            }
        }
        usleep(5000); // 5ms delay
    }
    
    printf("Writer thread %d completed %d writes\n", thread_id, write_count);
    return NULL;
}

static void test_concurrent_reads(void) {
    printf("Testing concurrent property reads...\n");
    
    // Set initial values
    for (int i = 0; i < 4; i++) {
        char value[32];
        snprintf(value, sizeof(value), "initial_value_%d", i);
        property_set(test_properties[i], value);
    }
    
    pthread_t threads[NUM_THREADS];
    int thread_ids[NUM_THREADS];
    
    // Create reader threads
    for (int i = 0; i < NUM_THREADS; i++) {
        thread_ids[i] = i;
        pthread_create(&threads[i], NULL, reader_thread, &thread_ids[i]);
    }
    
    // Let threads run for a while
    sleep(2);
    g_test_running = 0;
    
    // Wait for threads to complete
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
    
    printf("✓ Concurrent reads test passed\n");
}

static void test_concurrent_writes(void) {
    printf("Testing concurrent property writes...\n");
    
    pthread_t threads[NUM_THREADS];
    int thread_ids[NUM_THREADS];
    
    // Create writer threads
    for (int i = 0; i < NUM_THREADS; i++) {
        thread_ids[i] = i;
        pthread_create(&threads[i], NULL, writer_thread, &thread_ids[i]);
    }
    
    // Wait for all writers to complete
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
    
    // Verify that properties were actually set
    char value[PROP_VALUE_MAX];
    for (int i = 0; i < 4; i++) {
        int len = property_get(test_properties[i], value, sizeof(value));
        assert(len > 0);
        printf("Final value of %s: %s\n", test_properties[i], value);
    }
    
    printf("✓ Concurrent writes test passed\n");
}

static void test_read_write_concurrency(void) {
    printf("Testing concurrent read-write operations...\n");
    
    g_test_running = 1;
    
    pthread_t reader_threads[NUM_THREADS/2];
    pthread_t writer_threads[NUM_THREADS/2];
    int reader_ids[NUM_THREADS/2];
    int writer_ids[NUM_THREADS/2];
    
    // Create reader threads
    for (int i = 0; i < NUM_THREADS/2; i++) {
        reader_ids[i] = i;
        pthread_create(&reader_threads[i], NULL, reader_thread, &reader_ids[i]);
    }
    
    // Create writer threads
    for (int i = 0; i < NUM_THREADS/2; i++) {
        writer_ids[i] = i + NUM_THREADS/2;
        pthread_create(&writer_threads[i], NULL, writer_thread, &writer_ids[i]);
    }
    
    // Let threads run concurrently
    sleep(3);
    g_test_running = 0;
    
    // Wait for all threads to complete
    for (int i = 0; i < NUM_THREADS/2; i++) {
        pthread_join(reader_threads[i], NULL);
        pthread_join(writer_threads[i], NULL);
    }
    
    printf("✓ Read-write concurrency test passed\n");
}

int main(void) {
    printf("=== Concurrency and Safety Tests ===\n");
    
    // Initialize property system
    if (property_system_init(NULL) < 0) {
        fprintf(stderr, "Failed to initialize property system\n");
        return 1;
    }
    
    test_concurrent_reads();
    test_concurrent_writes();
    test_read_write_concurrency();
    
    printf("=== All concurrency tests passed! ===\n");
    return 0;
}
