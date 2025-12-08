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
#include <signal.h>
#include <pthread.h>

/**
 * @file watcher_example.c
 * @brief Property change monitoring example
 */

static volatile int g_stop_demo = 0;

static void signal_handler(int sig) {
    printf("\nReceived signal %d, stopping demo...\n", sig);
    g_stop_demo = 1;
}

typedef struct {
    const char* property_name;
    int watch_duration;
} watcher_args_t;

static void* property_watcher_thread(void* arg) {
    watcher_args_t* args = (watcher_args_t*)arg;
    
    printf("Watcher: Starting to watch property '%s'\n", args->property_name);
    
    // Find the property
    const struct prop_info* pi = property_find(args->property_name);
    if (!pi) {
        printf("Watcher: Property '%s' not found, waiting for it to be created...\n", 
               args->property_name);
        
        // Wait for property to be created
        while (!g_stop_demo) {
            sleep(1);
            pi = property_find(args->property_name);
            if (pi) {
                printf("Watcher: Property '%s' found!\n", args->property_name);
                break;
            }
        }
        
        if (!pi) {
            printf("Watcher: Property '%s' never appeared\n", args->property_name);
            return NULL;
        }
    }
    
    uint32_t old_serial = property_serial(pi);
    printf("Watcher: Initial serial for '%s': %u\n", args->property_name, old_serial);
    
    // Monitor changes
    int change_count = 0;
    while (!g_stop_demo && change_count < 10) {
        uint32_t new_serial;
        int ret = property_wait(pi, old_serial, &new_serial, 1000); // 1 second timeout
        
        if (ret == 0) {
            // Property changed
            char value[PROP_VALUE_MAX];
            property_get(args->property_name, value, sizeof(value));
            
            printf("Watcher: Property '%s' changed to '%s' (serial: %u -> %u)\n",
                   args->property_name, value, old_serial, new_serial);
            
            old_serial = new_serial;
            change_count++;
        }
        // If ret < 0, it's a timeout, just continue
    }
    
    printf("Watcher: Finished watching '%s' (%d changes detected)\n", 
           args->property_name, change_count);
    return NULL;
}

static void* property_updater_thread(void* arg) {
    const char* property_name = (const char*)arg;
    
    printf("Updater: Starting to update property '%s'\n", property_name);
    
    // Create the property first
    property_set(property_name, "initial_value");
    
    // Update it periodically
    for (int i = 1; i <= 10 && !g_stop_demo; i++) {
        sleep(2);  // Wait 2 seconds between updates
        
        char new_value[64];
        snprintf(new_value, sizeof(new_value), "value_%d", i);
        
        printf("Updater: Setting '%s' = '%s'\n", property_name, new_value);
        property_set(property_name, new_value);
    }
    
    printf("Updater: Finished updating '%s'\n", property_name);
    return NULL;
}

int main(void) {
    printf("=== Property Watcher Demo ===\n");
    printf("This demo shows property change monitoring\n");
    printf("Press Ctrl+C to stop\n\n");
    
    // Set up signal handling
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    // Initialize property system
    if (property_system_init("/tmp/watcher_demo_properties") < 0) {
        fprintf(stderr, "Failed to initialize property system\n");
        return 1;
    }
    
    printf("Property system initialized\n");
    
    // Set up watcher arguments
    watcher_args_t watcher_args = {
        .property_name = "demo.watched_property",
        .watch_duration = 30
    };
    
    // Create threads
    pthread_t watcher_thread, updater_thread;
    
    // Start watcher thread
    if (pthread_create(&watcher_thread, NULL, property_watcher_thread, &watcher_args) != 0) {
        perror("pthread_create watcher");
        return 1;
    }
    
    // Start updater thread
    if (pthread_create(&updater_thread, NULL, property_updater_thread, 
                      (void*)watcher_args.property_name) != 0) {
        perror("pthread_create updater");
        pthread_cancel(watcher_thread);
        return 1;
    }
    
    printf("Demo threads started\n");
    printf("- Watcher thread: monitoring '%s'\n", watcher_args.property_name);
    printf("- Updater thread: updating '%s' every 2 seconds\n", watcher_args.property_name);
    printf("\n");
    
    // Wait for threads to complete or signal
    pthread_join(updater_thread, NULL);
    
    // Give watcher a moment to detect final change
    sleep(1);
    g_stop_demo = 1;
    
    pthread_join(watcher_thread, NULL);
    
    printf("\n=== Demo completed ===\n");
    
    // Show final property value
    char final_value[PROP_VALUE_MAX];
    if (property_get(watcher_args.property_name, final_value, sizeof(final_value)) > 0) {
        printf("Final value of '%s': '%s'\n", watcher_args.property_name, final_value);
    }
    
    return 0;
}