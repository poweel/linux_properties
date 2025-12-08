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
#include <assert.h>
#include <unistd.h>

/**
 * @file test_basic.c
 * @brief Basic functionality tests
 */

#define TEST_PROPERTY_FILE "/tmp/test_properties"

static int test_count = 0;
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
} while(0)

static int test_initialization(void) {
    // Remove old test file
    unlink(TEST_PROPERTY_FILE);
    
    // Test initialization
    int ret = property_system_init(TEST_PROPERTY_FILE);
    return (ret == 0);
}

static int test_basic_set_get(void) {
    // Test setting and getting a simple property
    int ret = property_set("test.basic", "hello");
    if (ret != 0) return 0;
    
    char value[PROP_VALUE_MAX];
    int len = property_get("test.basic", value, sizeof(value));
    
    return (len > 0 && strcmp(value, "hello") == 0);
}

static int test_property_update(void) {
    // Set initial value
    property_set("test.update", "initial");
    
    char value[PROP_VALUE_MAX];
    property_get("test.update", value, sizeof(value));
    if (strcmp(value, "initial") != 0) return 0;
    
    // Update value
    property_set("test.update", "updated");
    property_get("test.update", value, sizeof(value));
    
    return (strcmp(value, "updated") == 0);
}

static int test_hierarchical_properties(void) {
    // Test dot-separated property names
    const char* props[][2] = {
        {"app.config.timeout", "30"},
        {"app.config.retries", "3"},
        {"app.status", "running"},
        {"system.version", "1.0"}
    };
    
    int num_props = sizeof(props) / sizeof(props[0]);
    
    // Set all properties
    for (int i = 0; i < num_props; i++) {
        if (property_set(props[i][0], props[i][1]) != 0) {
            return 0;
        }
    }
    
    // Verify all properties
    for (int i = 0; i < num_props; i++) {
        char value[PROP_VALUE_MAX];
        int len = property_get(props[i][0], value, sizeof(value));
        
        if (len <= 0 || strcmp(value, props[i][1]) != 0) {
            return 0;
        }
    }
    
    return 1;
}

static int test_property_find(void) {
    // Set a test property
    property_set("test.find", "found");
    
    // Test finding existing property
    const struct prop_info* pi = property_find("test.find");
    if (!pi) return 0;
    
    // Test serial number
    uint32_t serial = property_serial(pi);
    if (serial == 0) return 0;
    
    // Test finding non-existent property
    pi = property_find("test.nonexistent");
    if (pi) return 0;  // Should be NULL
    
    return 1;
}

static int test_property_limits(void) {
    // Test maximum name length
    char long_name[PROP_NAME_MAX + 10];
    memset(long_name, 'a', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';
    
    int ret = property_set(long_name, "value");
    if (ret == 0) return 0;  // Should fail
    
    // Test maximum value length
    char long_value[PROP_VALUE_MAX + 10];
    memset(long_value, 'b', sizeof(long_value) - 1);
    long_value[sizeof(long_value) - 1] = '\0';
    
    ret = property_set("test.longvalue", long_value);
    if (ret == 0) return 0;  // Should fail
    
    // Test valid maximum lengths
    char max_name[PROP_NAME_MAX - 1];
    memset(max_name, 'c', sizeof(max_name) - 1);
    max_name[sizeof(max_name) - 1] = '\0';
    
    char max_value[PROP_VALUE_MAX - 1];
    memset(max_value, 'd', sizeof(max_value) - 1);
    max_value[sizeof(max_value) - 1] = '\0';
    
    ret = property_set(max_name, max_value);
    if (ret != 0) return 0;  // Should succeed
    
    // Verify the property
    char read_value[PROP_VALUE_MAX];
    int len = property_get(max_name, read_value, sizeof(read_value));
    
    return (len > 0 && strcmp(read_value, max_value) == 0);
}

static int test_empty_values(void) {
    // Test empty property value
    int ret = property_set("test.empty", "");
    if (ret != 0) return 0;
    
    char value[PROP_VALUE_MAX];
    int len = property_get("test.empty", value, sizeof(value));
    
    return (len == 0 && value[0] == '\0');
}

static int test_nonexistent_property(void) {
    char value[PROP_VALUE_MAX];
    int len = property_get("definitely.does.not.exist", value, sizeof(value));
    
    // Should return 0 length and empty string
    return (len == 0 && value[0] == '\0');
}

static void callback_test_func(const struct prop_info* pi, const char* name, 
                              const char* value, uint32_t serial, void* cookie) {
    int* callback_called = (int*)cookie;
    *callback_called = 1;
    
    // Verify parameters are reasonable
    if (!pi || !name || !value || serial == 0) {
        *callback_called = -1;  // Error
    }
}

static int test_property_callback(void) {
    // Set a test property
    property_set("test.callback", "callback_value");
    
    const struct prop_info* pi = property_find("test.callback");
    if (!pi) return 0;
    
    int callback_called = 0;
    property_read_callback(pi, callback_test_func, &callback_called);
    
    return (callback_called == 1);
}

int main(void) {
    printf("=== Basic Property System Tests ===\n\n");
    
    RUN_TEST(test_initialization);
    RUN_TEST(test_basic_set_get);
    RUN_TEST(test_property_update);
    RUN_TEST(test_hierarchical_properties);
    RUN_TEST(test_property_find);
    RUN_TEST(test_property_limits);
    RUN_TEST(test_empty_values);
    RUN_TEST(test_nonexistent_property);
    RUN_TEST(test_property_callback);
    
    printf("\n=== Test Results ===\n");
    printf("Tests run: %d\n", test_count);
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