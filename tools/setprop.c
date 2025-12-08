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
 * @file setprop.c
 * @brief Set property value command-line tool
 */

static void usage(const char* program) {
    printf("Usage: %s <property_name> <value>\n", program);
    printf("\n");
    printf("Set system property value.\n");
    printf("\n");
    printf("Arguments:\n");
    printf("  property_name   Name of the property to set\n");
    printf("  value          Value to set\n");
    printf("\n");
    printf("Limitations:\n");
    printf("  - Property name must be less than %d characters\n", PROP_NAME_MAX);
    printf("  - Property value must be less than %d characters\n", PROP_VALUE_MAX);
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        usage(argv[0]);
        return 1;
    }

    const char* property_name = argv[1];
    const char* property_value = argv[2];

    // Validate input
    if (strlen(property_name) >= PROP_NAME_MAX) {
        fprintf(stderr, "Error: Property name too long (max %d characters)\n", PROP_NAME_MAX - 1);
        return 1;
    }

    if (strlen(property_value) >= PROP_VALUE_MAX) {
        fprintf(stderr, "Error: Property value too long (max %d characters)\n", PROP_VALUE_MAX - 1);
        return 1;
    }

    // Initialize property system
    if (property_system_init(NULL) < 0) {
        fprintf(stderr, "Failed to initialize property system\n");
        return 1;
    }

    // Set the property
    if (property_set(property_name, property_value) < 0) {
        fprintf(stderr, "Failed to set property '%s'\n", property_name);
        return 1;
    }

    printf("Property '%s' set to '%s'\n", property_name, property_value);
    return 0;
}