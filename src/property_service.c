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
#include "prop_area.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>
#include <sys/time.h>
#include <signal.h>
#include <errno.h>

/**
 * @file property_service.c
 * @brief Lightweight property service for embedded systems
 */

/* Global state */
static int g_service_socket = -1;
static volatile int g_service_running = 0;
static struct prop_area* g_prop_area = NULL;
static const char* g_socket_path = "/tmp/property_service";

/* Internal functions */
static int create_service_socket(const char* socket_path);
static void handle_client_connection(int client_fd);
static void handle_property_set_request(const struct prop_msg* msg);
static void signal_handler(int sig);

/**
 * Initialize property service
 */
int property_service_init(const char* socket_path) {
    if (socket_path) {
        g_socket_path = socket_path;
    }

    // Initialize property system
    if (property_system_init(NULL) < 0) {
        fprintf(stderr, "Failed to initialize property system\n");
        return -1;
    }

    // Get property area handle
    g_prop_area = property_get_area_handle();
    if (!g_prop_area) {
        fprintf(stderr, "Failed to get property area handle\n");
        return -1;
    }

    // Create service socket
    g_service_socket = create_service_socket(g_socket_path);
    if (g_service_socket < 0) {
        fprintf(stderr, "Failed to create service socket\n");
        return -1;
    }

    // Set up signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    printf("Property service initialized on %s\n", g_socket_path);
    printf("Shared memory size: %d bytes\n", PA_SIZE_DEFAULT);
    return 0;
}

/**
 * Create Unix domain socket for service
 */
static int create_service_socket(const char* socket_path) {
    int sockfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("socket");
        return -1;
    }

    // Remove existing socket file
    unlink(socket_path);

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path) - 1);

    if (bind(sockfd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(sockfd);
        return -1;
    }

    if (listen(sockfd, 5) < 0) {
        perror("listen");
        close(sockfd);
        unlink(socket_path);
        return -1;
    }

    return sockfd;
}

/**
 * Run property service main loop
 */
int property_service_run(void) {
    if (g_service_socket < 0) {
        fprintf(stderr, "Service not initialized\n");
        return -1;
    }

    g_service_running = 1;
    printf("Property service running...\n");

    while (g_service_running) {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(g_service_socket, &read_fds);

        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        int ret = select(g_service_socket + 1, &read_fds, NULL, NULL, &timeout);
        if (ret < 0) {
            if (errno == EINTR) {
                continue;  // Interrupted by signal
            }
            perror("select");
            break;
        }

        if (ret == 0) {
            continue;  // Timeout
        }

        if (FD_ISSET(g_service_socket, &read_fds)) {
            int client_fd = accept(g_service_socket, NULL, NULL);
            if (client_fd >= 0) {
                handle_client_connection(client_fd);
                close(client_fd);
            }
        }
    }

    printf("Property service stopped\n");
    return 0;
}

/**
 * Handle client connection
 */
static void handle_client_connection(int client_fd) {
    struct prop_msg msg;
    ssize_t bytes_received = recv(client_fd, &msg, sizeof(msg), 0);
    
    if (bytes_received != sizeof(msg)) {
        fprintf(stderr, "Invalid message size: %zd\n", bytes_received);
        return;
    }

    switch (msg.cmd) {
        case PROP_MSG_SETPROP2:
            handle_property_set_request(&msg);
            break;
        default:
            fprintf(stderr, "Unknown command: 0x%x\n", msg.cmd);
            break;
    }
}

/**
 * Handle property set request
 */
static void handle_property_set_request(const struct prop_msg* msg) {
    if (!msg) {
        return;
    }

    // Ensure null termination
    char name[PROP_NAME_MAX];
    char value[PROP_VALUE_MAX];
    
    strncpy(name, msg->name, PROP_NAME_MAX - 1);
    name[PROP_NAME_MAX - 1] = '\0';
    
    strncpy(value, msg->value, PROP_VALUE_MAX - 1);
    value[PROP_VALUE_MAX - 1] = '\0';

    // Setting property (removed verbose output)

    // Basic validation
    if (strlen(name) == 0) {
        fprintf(stderr, "Empty property name\n");
        return;
    }

    // Check if property exists
    const struct prop_info* existing = prop_area_find(g_prop_area, name);
    
    if (existing) {
        // Update existing property
        if (strlen(value) < PROP_VALUE_MAX) {
            if (prop_area_update(g_prop_area, (struct prop_info*)existing, 
                                value, strlen(value)) < 0) {
                fprintf(stderr, "Failed to update property %s\n", name);
            }
        } else {
            fprintf(stderr, "Property value too long for update: %s\n", name);
        }
    } else {
        // Add new property
        if (prop_area_add(g_prop_area, name, value) < 0) {
            fprintf(stderr, "Failed to add property %s\n", name);
        }
    }
}

/**
 * Signal handler
 */
static void signal_handler(int sig) {
    printf("Received signal %d, stopping service...\n", sig);
    g_service_running = 0;
}

/**
 * Stop property service
 */
void property_service_stop(void) {
    g_service_running = 0;
    
    if (g_service_socket >= 0) {
        close(g_service_socket);
        unlink(g_socket_path);
        g_service_socket = -1;
    }
}

/**
 * Main function for property service daemon
 */
int main(int argc, char* argv[]) {
    const char* socket_path = NULL;
    
    // Parse command line arguments
    if (argc > 1) {
        socket_path = argv[1];
    }
    
    printf("Starting Embedded Property Service V0.0.1 ...\n");
    
    // Initialize the service
    if (property_service_init(socket_path) < 0) {
        fprintf(stderr, "Failed to initialize property service\n");
        return 1;
    }
    
    printf("Property service initialized successfully\n");
    printf("Socket path: %s\n", g_socket_path);
    printf("Use Ctrl+C to stop the service\n");
    
    // Run the service
    int result = property_service_run();
    
    // Cleanup
    property_service_stop();
    
    if (result < 0) {
        fprintf(stderr, "Property service encountered an error\n");
        return 1;
    }
    
    printf("Property service stopped\n");
    return 0;
}