/*
 * Copyright (C) 2024 Embedded Property System
 * Based on Android Open Source Project
 * 
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 */

#include "system_properties.h"
#include "prop_area.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <sys/time.h>

/**
 * @file system_properties.c
 * @brief System properties API implementation
 */

/* Global state */
static struct prop_area* g_prop_area = NULL;
static const char* g_property_filename = "/tmp/properties";

/* Internal functions */
static uint32_t read_property_value(const struct prop_info* pi, char* value);
static int connect_to_property_service(const char* socket_path);

/**
 * Initialize the property system
 */
int property_system_init(const char* property_filename) {
    if (property_filename) {
        g_property_filename = property_filename;
    }

    // Try to open existing property area
    g_prop_area = prop_area_open(g_property_filename);
    if (!g_prop_area) {
        // Create new property area
        g_prop_area = prop_area_create(g_property_filename, PA_SIZE_DEFAULT);
        if (!g_prop_area) {
            return -1;
        }
    }

    return 0;
}

/**
 * Find a property by name
 */
const struct prop_info* property_find(const char* name) {
    if (!g_prop_area) {
        property_system_init(NULL);
        if (!g_prop_area) {
            return NULL;
        }
    }

    return prop_area_find(g_prop_area, name);
}

/**
 * Read property value with lock-free mechanism
 */
static uint32_t read_property_value(const struct prop_info* pi, char* value) {
    if (!pi || !value) {
        return 0;
    }

    uint32_t new_serial;
    uint32_t serial;

    // Lock-free read with dirty backup mechanism
    do {
        new_serial = atomic_load_explicit(&pi->serial, memory_order_acquire);
        serial = new_serial;
        uint32_t len = SERIAL_VALUE_LEN(serial);

        if (len >= PROP_VALUE_MAX) {
            // Long property, return error message
            memcpy(value, pi->long_property.error_message, 
                   sizeof(pi->long_property.error_message));
            value[sizeof(pi->long_property.error_message) - 1] = '\0';
            return strlen(value);
        }

        if (SERIAL_DIRTY(serial)) {
            // Read from dirty backup area
            char* dirty_backup = prop_area_dirty_backup(g_prop_area);
            memcpy(value, dirty_backup, len + 1);
        } else {
            // Read directly from property
            memcpy(value, pi->value, len + 1);
        }

        // Memory fence to ensure read completion before serial check
        atomic_thread_fence(memory_order_acquire);
        new_serial = atomic_load_explicit(&pi->serial, memory_order_relaxed);

    } while (serial != new_serial);

    return SERIAL_VALUE_LEN(serial);
}

/**
 * Get property value
 */
int property_get(const char* name, char* value, int value_len) {
    if (!name || !value || value_len <= 0) {
        return -1;
    }

    const struct prop_info* pi = property_find(name);
    if (!pi) {
        value[0] = '\0';
        return 0;
    }

    char temp_value[PROP_VALUE_MAX];
    uint32_t len = read_property_value(pi, temp_value);
    
    if (len >= value_len) {
        len = value_len - 1;
    }
    
    memcpy(value, temp_value, len);
    value[len] = '\0';
    
    return len;
}

/**
 * Connect to property service
 */
static int connect_to_property_service(const char* socket_path) {
    int sockfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sockfd < 0) {
        return -1;
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socket_path ? socket_path : "/tmp/property_service", 
            sizeof(addr.sun_path) - 1);

    if (connect(sockfd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        close(sockfd);
        return -1;
    }

    return sockfd;
}

/**
 * Set property value
 */
int property_set(const char* name, const char* value) {
    if (!name || !value) {
        return -1;
    }

    if (strlen(name) >= PROP_NAME_MAX || strlen(value) >= PROP_VALUE_MAX) {
        return -1;
    }

    // First check if property exists and try direct update
    const struct prop_info* pi = property_find(name);
    if (pi && strlen(value) < PROP_VALUE_MAX) {
        // Try direct update for short values
        if (prop_area_update(g_prop_area, (struct prop_info*)pi, value, strlen(value)) == 0) {
            return 0;
        }
    }

    // Connect to property service for new properties or failed updates
    int sockfd = connect_to_property_service(NULL);
    if (sockfd < 0) {
        // Fallback: try to add directly to property area
        if (g_prop_area) {
            return prop_area_add(g_prop_area, name, value);
        }
        return -1;
    }

    // Send property set message
    struct prop_msg msg;
    memset(&msg, 0, sizeof(msg));
    msg.cmd = PROP_MSG_SETPROP2;
    strncpy(msg.name, name, PROP_NAME_MAX - 1);
    strncpy(msg.value, value, PROP_VALUE_MAX - 1);

    ssize_t sent = send(sockfd, &msg, sizeof(msg), 0);
    close(sockfd);

    return (sent == sizeof(msg)) ? 0 : -1;
}

/**
 * Read property using callback
 */
void property_read_callback(const struct prop_info* pi, prop_callback_fn callback, void* cookie) {
    if (!pi || !callback) {
        return;
    }

    char value[PROP_VALUE_MAX];
    uint32_t serial = read_property_value(pi, value);
    
    callback(pi, pi->name, value, serial, cookie);
}

/**
 * Wait for property to change
 */
int property_wait(const struct prop_info* pi, uint32_t old_serial, 
                  uint32_t* new_serial_ptr, int timeout_ms) {
    if (!pi) {
        return -1;
    }

    // Simple polling implementation for embedded systems
    // In a real implementation, you might use futex or other notification mechanisms
    
    int checks = timeout_ms > 0 ? timeout_ms / 10 : 100;  // Check every 10ms
    
    for (int i = 0; i < checks; i++) {
        uint32_t current_serial = atomic_load(&pi->serial);
        if (current_serial != old_serial) {
            if (new_serial_ptr) {
                *new_serial_ptr = current_serial;
            }
            return 0;
        }
        
        usleep(10000);  // Sleep 10ms
    }
    
    return -1;  // Timeout
}

/**
 * Iterate over all properties
 */
int property_foreach(prop_callback_fn callback, void* cookie) {
    if (!callback || !g_prop_area) {
        return -1;
    }

    // Use the prop_area enumeration function
    return prop_area_foreach(g_prop_area, callback, cookie);
}

/**
 * Get property serial number
 */
uint32_t property_serial(const struct prop_info* pi) {
    if (!pi) {
        return 0;
    }
    return atomic_load(&pi->serial);
}

/**
 * Get internal property area handle (for service implementation)
 */
struct prop_area* property_get_area_handle(void) {
    return g_prop_area;
}