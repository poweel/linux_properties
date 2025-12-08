/*
 * Copyright (C) 2024 Embedded Property System
 * 
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef _SYSTEM_PROPERTIES_H
#define _SYSTEM_PROPERTIES_H

#include <stdint.h>
#include <stdatomic.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file system_properties.h
 * @brief Embedded System Property System - Public API
 * 
 * This is a simplified version of Android's property system designed for
 * embedded systems. It provides high-performance key-value storage with
 * lock-free reads and centralized write control.
 */

/* Property system constants */
#ifndef PROP_NAME_MAX
#define PROP_NAME_MAX   32   /* Maximum property name length */
#endif

#ifndef PROP_VALUE_MAX
#define PROP_VALUE_MAX  92   /* Maximum property value length */
#endif

#define PROP_MSG_SETPROP2 0x00020001

/* Forward declarations (opaque to clients) */
struct prop_info;
struct prop_area;

/* Property callback function type */
typedef void (*prop_callback_fn)(const struct prop_info* pi, const char* name, 
                                const char* value, uint32_t serial, void* cookie);

/**
 * Initialize the property system
 * @param property_filename Path to property storage file (default: "/dev/properties")
 * @return 0 on success, -1 on error
 */
int property_system_init(const char* property_filename);

/**
 * Find a property by name
 * @param name Property name
 * @return Property info pointer or NULL if not found
 */
const struct prop_info* property_find(const char* name);

/**
 * Get property value
 * @param name Property name
 * @param value Buffer to store value
 * @param value_len Buffer length
 * @return Length of value on success, -1 on error
 */
int property_get(const char* name, char* value, int value_len);

/**
 * Set property value
 * @param name Property name
 * @param value Property value
 * @return 0 on success, -1 on error
 */
int property_set(const char* name, const char* value);

/**
 * Read property value using callback (most efficient)
 * @param pi Property info from property_find()
 * @param callback Callback function
 * @param cookie User data passed to callback
 */
void property_read_callback(const struct prop_info* pi, prop_callback_fn callback, void* cookie);

/**
 * Wait for property to change
 * @param pi Property info
 * @param old_serial Previous serial number
 * @param new_serial_ptr Pointer to store new serial number
 * @param timeout_ms Timeout in milliseconds (0 = no timeout)
 * @return 0 on success, -1 on timeout or error
 */
int property_wait(const struct prop_info* pi, uint32_t old_serial, 
                  uint32_t* new_serial_ptr, int timeout_ms);

/**
 * Iterate over all properties
 * @param callback Function called for each property
 * @param cookie User data passed to callback
 * @return Number of properties processed
 */
int property_foreach(prop_callback_fn callback, void* cookie);

/**
 * Get property serial number (for change detection)
 * @param pi Property info
 * @return Current serial number
 */
uint32_t property_serial(const struct prop_info* pi);

/**
 * Get internal property area handle (for service implementation)
 * @return Property area pointer or NULL if not initialized
 * @note This is an internal function for service implementation
 */
struct prop_area* property_get_area_handle(void);

/**
 * Initialize property service (for servers)
 * @param socket_path Unix domain socket path (default: "/tmp/property_service")
 * @return 0 on success, -1 on error
 */
int property_service_init(const char* socket_path);

/**
 * Run property service main loop (blocking)
 * @return Never returns on success, -1 on error
 */
int property_service_run(void);

/**
 * Stop property service
 */
void property_service_stop(void);

/* Internal structures (for advanced usage) */

/* Property message for client-server communication */
struct prop_msg {
    uint32_t cmd;
    char name[PROP_NAME_MAX];
    char value[PROP_VALUE_MAX];
};

#ifdef __cplusplus
}
#endif

#endif /* _SYSTEM_PROPERTIES_H */