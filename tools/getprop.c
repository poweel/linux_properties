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

/**
 * @file getprop.c
 * @brief Get property value command-line tool
 */

static void usage(const char* program) {
    printf("Usage: %s [property_name] [default_value]\n", program);
    printf("\n");
    printf("Get system property value.\n");
    printf("\n");
    printf("Options:\n");
    printf("  property_name   Name of the property to get\n");
    printf("  default_value   Default value if property doesn't exist\n");
    printf("\n");
    printf("If no property name is specified, all properties are listed.\n");
}

static void print_property_callback(const struct prop_info* pi, const char* name, 
                                   const char* value, uint32_t serial, void* cookie) {
    (void)pi;    // Unused
    (void)serial; // Unused 
    (void)cookie; // Unused
    
    printf("[%s]: [%s]\n", name, value);
}

int main(int argc, char* argv[]) {
    if (argc > 3) {
        usage(argv[0]);
        return 1;
    }

    // Initialize property system
    if (property_system_init(NULL) < 0) {
        fprintf(stderr, "Failed to initialize property system\n");
        return 1;
    }

    if (argc == 1) {
        // List all properties
        printf("Listing all properties:\n");
        int count = property_foreach(print_property_callback, NULL);
        if (count == 0) {
            printf("No properties found or enumeration not implemented\n");
        }
        return 0;
    }

    const char* property_name = argv[1];
    const char* default_value = (argc >= 3) ? argv[2] : "";

    char value[PROP_VALUE_MAX];
    int len = property_get(property_name, value, sizeof(value));

    if (len > 0) {
        printf("%s\n", value);
    } else if (strlen(default_value) > 0) {
        printf("%s\n", default_value);
    } else {
        // Property not found and no default value
        return 1;
    }

    return 0;
}