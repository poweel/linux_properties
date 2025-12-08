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
#include <unistd.h>

/**
 * @file proplist.c
 * @brief List properties and monitor changes
 */

static void usage(const char* program) {
    printf("Usage: %s [options]\n", program);
    printf("\n");
    printf("List system properties.\n");
    printf("\n");
    printf("Options:\n");
    printf("  -w <property>   Watch for changes to specific property\n");
    printf("  -t <timeout>    Timeout for watch mode (seconds, 0 = no timeout)\n");
    printf("  -h              Show this help\n");
    printf("\n");
    printf("Without options, lists all properties.\n");
}

static void print_property_callback(const struct prop_info* pi, const char* name, 
                                   const char* value, uint32_t serial, void* cookie) {
    int* count = (int*)cookie;
    
    printf("%-30s = [%s] (serial: %u)\n", name, value, serial);
    
    if (count) {
        (*count)++;
    }
}

static int watch_property(const char* name, int timeout_sec) {
    const struct prop_info* pi = property_find(name);
    if (!pi) {
        printf("Property '%s' not found\n", name);
        return 1;
    }

    uint32_t old_serial = property_serial(pi);
    printf("Watching property '%s' (current serial: %u)\n", name, old_serial);
    printf("Press Ctrl+C to stop...\n");

    while (1) {
        uint32_t new_serial;
        int timeout_ms = timeout_sec > 0 ? timeout_sec * 1000 : 0;
        
        int ret = property_wait(pi, old_serial, &new_serial, timeout_ms);
        if (ret < 0) {
            if (timeout_sec > 0) {
                printf("Timeout waiting for property change\n");
                return 1;
            }
            continue;  // Keep waiting if no timeout
        }

        // Property changed, read new value
        char value[PROP_VALUE_MAX];
        property_get(name, value, sizeof(value));
        
        printf("Property '%s' changed: [%s] (serial: %u -> %u)\n", 
               name, value, old_serial, new_serial);
        
        old_serial = new_serial;
    }

    return 0;
}

int main(int argc, char* argv[]) {
    const char* watch_property_name = NULL;
    int timeout_sec = 0;
    int opt;

    while ((opt = getopt(argc, argv, "w:t:h")) != -1) {
        switch (opt) {
            case 'w':
                watch_property_name = optarg;
                break;
            case 't':
                timeout_sec = atoi(optarg);
                break;
            case 'h':
                usage(argv[0]);
                return 0;
            default:
                usage(argv[0]);
                return 1;
        }
    }

    // Initialize property system
    if (property_system_init(NULL) < 0) {
        fprintf(stderr, "Failed to initialize property system\n");
        return 1;
    }

    if (watch_property_name) {
        return watch_property(watch_property_name, timeout_sec);
    }

    // List all properties
    printf("System Properties:\n");
    printf("%-30s   %s\n", "Name", "Value");
    printf("%-30s   %s\n", "----", "-----");
    
    int count = 0;
    int total = property_foreach(print_property_callback, &count);
    
    if (total == 0) {
        printf("Property enumeration not implemented or no properties found\n");
        printf("Note: This is a limitation of the current implementation\n");
    } else {
        printf("\nTotal: %d properties\n", count);
    }

    return 0;
}