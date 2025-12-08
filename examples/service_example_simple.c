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

/**
 * @file service_example_simple.c
 * @brief Simplified property service usage example
 * 
 * This example shows how to use the property system with a running service.
 * Start the property service first: ./property_service
 */

static volatile int g_stop_demo = 0;

static void signal_handler(int sig) {
    printf("\nReceived signal %d, stopping demo...\n", sig);
    g_stop_demo = 1;
}

int main(int argc, char* argv[]) {
    // Set up signal handling
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    printf("=== Property Service Client Demo ===\n");
    printf("Make sure property service is running first:\n");
    printf("  ./property_service &\n\n");
    
    // Initialize client connection
    printf("1. Connecting to property service...\n");
    if (property_system_init(NULL) < 0) {
        fprintf(stderr, "Failed to connect to property service\n");
        fprintf(stderr, "Make sure the property service is running:\n");
        fprintf(stderr, "  ./property_service &\n");
        return 1;
    }
    printf("   Connected successfully\n\n");
    
    // Set properties through the service
    printf("2. Setting properties through service...\n");
    const char* properties[][2] = {
        {"demo.app.name", "ServiceClientDemo"},
        {"demo.app.version", "1.0.0"},
        {"demo.client.pid", ""},  // Will be filled with actual PID
        {"demo.session.start_time", ""},  // Will be filled with timestamp
        {"demo.config.debug", "true"}
    };
    
    // Set PID and timestamp
    char pid_str[32], time_str[32];
    snprintf(pid_str, sizeof(pid_str), "%d", getpid());
    snprintf(time_str, sizeof(time_str), "%ld", time(NULL));
    
    property_set("demo.client.pid", pid_str);
    property_set("demo.session.start_time", time_str);
    
    for (int i = 0; i < 3; i++) {
        if (property_set(properties[i][0], properties[i][1]) == 0) {
            printf("   Set: %s = %s\n", properties[i][0], properties[i][1]);
        } else {
            printf("   Failed to set: %s\n", properties[i][0]);
        }
        usleep(100000);  // 100ms delay
    }
    
    printf("   Set: demo.client.pid = %s\n", pid_str);
    printf("   Set: demo.session.start_time = %s\n", time_str);
    printf("\n");
    
    // Read back all properties
    printf("3. Reading properties back...\n");
    char value[PROP_VALUE_MAX];
    
    const char* read_properties[] = {
        "demo.app.name",
        "demo.app.version", 
        "demo.client.pid",
        "demo.session.start_time",
        "demo.config.debug"
    };
    
    for (int i = 0; i < 5; i++) {
        int len = property_get(read_properties[i], value, sizeof(value));
        if (len > 0) {
            printf("   %s = %s\n", read_properties[i], value);
        } else {
            printf("   %s = (not found)\n", read_properties[i]);
        }
    }
    printf("\n");
    
    // Update some properties periodically
    printf("4. Starting periodic updates (press Ctrl+C to stop)...\n");
    int counter = 0;
    
    while (!g_stop_demo) {
        // Update counter
        char counter_str[32];
        snprintf(counter_str, sizeof(counter_str), "%d", ++counter);
        property_set("demo.counter", counter_str);
        
        // Update status
        const char* statuses[] = {"running", "processing", "waiting", "active"};
        property_set("demo.status", statuses[counter % 4]);
        
        printf("   Update %d: counter=%s, status=%s\n", 
               counter, counter_str, statuses[counter % 4]);
        
        sleep(2);
        
        // Stop after 10 updates if not interrupted
        if (counter >= 10) {
            printf("   Reached 10 updates, stopping...\n");
            break;
        }
    }
    
    // Cleanup
    printf("\n5. Setting final status...\n");
    property_set("demo.status", "stopped");
    property_set("demo.session.end_time", time_str);
    
    printf("   Demo completed successfully\n");
    printf("\nTo see all properties, run: ./proplist\n");
    
    return 0;
}
