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
#include <string.h>
#include <unistd.h>

/**
 * @file basic_example.c
 * @brief Basic usage example for the property system
 */

static void property_callback(const struct prop_info* pi, const char* name, 
                             const char* value, uint32_t serial, void* cookie) {
    printf("Callback: %s = %s (serial: %u)\n", name, value, serial);
}

int main(void) {
    printf("=== Embedded Property System - Basic Example ===\n\n");

    // Initialize the property system
    printf("1. Initializing property system...\n");
    if (property_system_init("/tmp/example_properties") < 0) {
        fprintf(stderr, "Failed to initialize property system\n");
        return 1;
    }
    printf("   Property system initialized successfully\n\n");

    // Set some properties
    printf("2. Setting properties...\n");
    
    const char* properties[][2] = {
        {"system.version", "1.0.0"},
        {"device.name", "embedded_device"},
        {"network.enabled", "true"},
        {"debug.level", "2"},
        {"app.config.max_connections", "100"}
    };
    
    int num_properties = sizeof(properties) / sizeof(properties[0]);
    
    for (int i = 0; i < num_properties; i++) {
        printf("   Setting %s = %s\n", properties[i][0], properties[i][1]);
        if (property_set(properties[i][0], properties[i][1]) < 0) {
            fprintf(stderr, "   Failed to set property %s\n", properties[i][0]);
        }
    }
    printf("\n");

    // Read properties back
    printf("3. Reading properties...\n");
    
    for (int i = 0; i < num_properties; i++) {
        char value[PROP_VALUE_MAX];
        int len = property_get(properties[i][0], value, sizeof(value));
        
        if (len > 0) {
            printf("   %s = %s\n", properties[i][0], value);
        } else {
            printf("   %s = (not found)\n", properties[i][0]);
        }
    }
    printf("\n");

    // Demonstrate property finding and callback reading
    printf("4. Using property_find() and callbacks...\n");
    
    const struct prop_info* pi = property_find("system.version");
    if (pi) {
        printf("   Found property 'system.version'\n");
        printf("   Serial number: %u\n", property_serial(pi));
        
        printf("   Reading via callback: ");
        property_read_callback(pi, property_callback, NULL);
    } else {
        printf("   Property 'system.version' not found\n");
    }
    printf("\n");

    // Update an existing property
    printf("5. Updating property...\n");
    printf("   Updating system.version to '1.0.1'\n");
    
    if (property_set("system.version", "1.0.1") == 0) {
        char new_value[PROP_VALUE_MAX];
        property_get("system.version", new_value, sizeof(new_value));
        printf("   Updated value: %s\n", new_value);
    } else {
        printf("   Failed to update property\n");
    }
    printf("\n");

    // Test default values
    printf("6. Testing default values...\n");
    
    char value[PROP_VALUE_MAX];
    int len = property_get("nonexistent.property", value, sizeof(value));
    
    if (len == 0) {
        printf("   Property 'nonexistent.property' not found (as expected)\n");
    } else {
        printf("   Unexpected: found value '%s' for nonexistent property\n", value);
    }
    printf("\n");

    // Demonstrate hierarchical properties
    printf("7. Hierarchical properties...\n");
    
    const char* hierarchical_props[][2] = {
        {"net.interface.eth0.ip", "192.168.1.100"},
        {"net.interface.eth0.mask", "255.255.255.0"},
        {"net.interface.wlan0.ip", "192.168.2.50"},
        {"net.interface.wlan0.ssid", "MyWiFi"}
    };
    
    int num_hier_props = sizeof(hierarchical_props) / sizeof(hierarchical_props[0]);
    
    for (int i = 0; i < num_hier_props; i++) {
        printf("   Setting %s = %s\n", hierarchical_props[i][0], hierarchical_props[i][1]);
        property_set(hierarchical_props[i][0], hierarchical_props[i][1]);
    }
    
    printf("   Reading back:\n");
    for (int i = 0; i < num_hier_props; i++) {
        property_get(hierarchical_props[i][0], value, sizeof(value));
        printf("     %s = %s\n", hierarchical_props[i][0], value);
    }
    printf("\n");

    printf("=== Example completed successfully ===\n");
    return 0;
}