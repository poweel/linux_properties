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
#include <sys/wait.h>

/**
 * @file service_example.c
 * @brief Property service usage example
 */

static volatile int g_stop_demo = 0;

static void signal_handler(int sig) {
    printf("\nReceived signal %d, stopping demo...\n", sig);
    g_stop_demo = 1;
}

static void client_demo(void) {
    printf("=== Client Demo ===\n");
    
    // Initialize client
    if (property_system_init(NULL) < 0) {
        fprintf(stderr, "Client: Failed to initialize property system\n");
        return;
    }
    
    printf("Client: Initialized property system\n");
    
    // Set some properties
    printf("Client: Setting properties...\n");
    property_set("demo.client.pid", "12345");
    property_set("demo.client.name", "test_client");
    property_set("demo.status", "running");
    
    // Read properties
    char value[PROP_VALUE_MAX];
    
    if (property_get("demo.client.pid", value, sizeof(value)) > 0) {
        printf("Client: demo.client.pid = %s\n", value);
    }
    
    if (property_get("demo.status", value, sizeof(value)) > 0) {
        printf("Client: demo.status = %s\n", value);
    }
    
    // Update properties periodically
    for (int i = 0; i < 5 && !g_stop_demo; i++) {
        char counter_str[32];
        snprintf(counter_str, sizeof(counter_str), "%d", i);
        
        property_set("demo.counter", counter_str);
        printf("Client: Set demo.counter = %s\n", counter_str);
        
        sleep(2);
    }
    
    property_set("demo.status", "finished");
    printf("Client: Demo completed\n");
}

static int run_service(void) {
    printf("=== Starting Property Service ===\n");
    
    // Launch the property service as background process
    // In a real embedded system, this would typically be started by init system
    
    // Try different possible paths for the property_service executable
    const char* service_commands[] = {
        "../property_service /tmp/property_service_demo &",
        "./property_service /tmp/property_service_demo &", 
        "../build/property_service /tmp/property_service_demo &",
        "./build/property_service /tmp/property_service_demo &"
    };
    
    int service_started = 0;
    for (int i = 0; i < 4; i++) {
        if (system(service_commands[i]) == 0) {
            printf("Service: Started property service with command: %s\n", service_commands[i]);
            service_started = 1;
            break;
        }
    }
    
    if (!service_started) {
        fprintf(stderr, "Failed to start property service\n");
        fprintf(stderr, "Make sure property_service executable is built and available\n");
        fprintf(stderr, "You can manually start it with: ./property_service /tmp/property_service_demo\n");
        return 1;
    }
    
    // Give service time to initialize
    sleep(2);
    
    // Initialize client connection to the running service
    if (property_system_init(NULL) < 0) {
        fprintf(stderr, "Failed to connect to property service\n");
        return 1;
    }
    
    // Set some initial properties
    property_set("service.name", "demo_service");
    property_set("service.version", "1.0.0");  
    property_set("service.status", "running");
    
    printf("Service: Initial properties set via service\n");
    
    // Keep the service running (in real systems, this would be managed by init)
    while (!g_stop_demo) {
        sleep(1);
    }
    
    property_set("service.status", "stopping");
    return 0;
}

int main(int argc, char* argv[]) {
    // Set up signal handling
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    if (argc > 1 && strcmp(argv[1], "--client-only") == 0) {
        // Run as client only (assumes service is already running)
        client_demo();
        return 0;
    }
    
    printf("=== Property Service Demo ===\n");
    printf("This demo shows client-server property operations\n");
    printf("Press Ctrl+C to stop\n\n");
    
    // Fork to run service and client
    pid_t service_pid = fork();
    
    if (service_pid == 0) {
        // Child process: run property service
        return run_service();
    } else if (service_pid > 0) {
        // Parent process: run client demo after a short delay
        sleep(1);  // Give service time to start
        
        client_demo();
        
        // Stop the service
        printf("\nStopping property service...\n");
        kill(service_pid, SIGTERM);
        
        // Wait for service to exit
        int status;
        waitpid(service_pid, &status, 0);
        
        printf("Demo completed\n");
        return 0;
    } else {
        perror("fork");
        return 1;
    }
}