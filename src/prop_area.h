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

#ifndef _PROP_AREA_H
#define _PROP_AREA_H

#include <stdint.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file prop_area.h
 * @brief Property storage area management - Internal header
 */

/* Property system constants */
#define PROP_NAME_MAX     32   /* Maximum property name length */
#define PROP_VALUE_MAX    92   /* Maximum property value length */

#define PROP_AREA_MAGIC   0x504f5250
#define PROP_AREA_VERSION 0xfc6ed0ab

/* Memory alignment for embedded systems */
#define EMBEDDED_ALIGN(x, a) (((x) + (a) - 1) & ~((a) - 1))

/* Forward declarations */
struct prop_trie_node;
struct prop_info;

/**
 * Property storage area header
 * This is the main structure that manages the shared memory region
 */
struct prop_area {
    uint32_t magic_;                    // Magic number for validation
    uint32_t version_;                  // Version identifier
    atomic_uint_least32_t serial_;     // Global serial number
    uint32_t root_offset_;              // Offset to root trie node
    uint32_t reserved_[27];             // Reserved for future use
    uint32_t bytes_used_;               // Bytes currently used
    char data_[0];                      // Dynamic data area
};

/**
 * Trie node structure for property name indexing
 * Uses offset-based addressing for shared memory compatibility
 */
struct prop_trie_node {
    uint32_t namelen;                       // Length of this name segment
    atomic_uint_least32_t prop;            // Offset to prop_info (0 if no property)
    atomic_uint_least32_t left;            // Left sibling offset (BST)
    atomic_uint_least32_t right;           // Right sibling offset (BST)
    atomic_uint_least32_t children;        // Child nodes offset (next level)
    char name[0];                           // Name segment (null-terminated)
};

/**
 * Property information structure
 * Contains the actual property data and metadata
 */
struct prop_info {
    atomic_uint_least32_t serial;          // Serial number (includes length and dirty bit)
    union {
        char value[PROP_VALUE_MAX];         // Short property value
        struct {
            char error_message[56];         // Error message for long properties
            uint32_t offset;                // Offset to actual long value
        } long_property;
    };
    char name[0];                           // Property name (null-terminated)
};

/* Serial number bit layout */
#define SERIAL_VALUE_LEN(serial) ((serial) >> 24)
#define SERIAL_DIRTY(serial) ((serial) & 1)

/* Memory management functions */
struct prop_area* prop_area_create(const char* filename, size_t size);
struct prop_area* prop_area_open(const char* filename);
void prop_area_close(struct prop_area* pa);

/* Object allocation within prop_area */
void* prop_area_allocate_obj(struct prop_area* pa, size_t size, uint32_t* offset);
struct prop_trie_node* prop_area_new_trie_node(struct prop_area* pa, 
                                               const char* name, uint32_t namelen,
                                               uint32_t* offset);
struct prop_info* prop_area_new_prop_info(struct prop_area* pa,
                                          const char* name, uint32_t namelen,
                                          const char* value, uint32_t valuelen,
                                          uint32_t* offset);

/* Property operations */
const struct prop_info* prop_area_find(struct prop_area* pa, const char* name);
int prop_area_add(struct prop_area* pa, const char* name, const char* value);
int prop_area_update(struct prop_area* pa, struct prop_info* pi, 
                     const char* value, uint32_t len);

/* Property enumeration */
typedef void (*prop_area_callback_fn)(const struct prop_info* pi, const char* name, 
                                      const char* value, uint32_t serial, void* cookie);
int prop_area_foreach(struct prop_area* pa, prop_area_callback_fn callback, void* cookie);

/* Utility functions */
void* prop_area_offset_to_ptr(struct prop_area* pa, uint32_t offset);
uint32_t prop_area_ptr_to_offset(struct prop_area* pa, void* ptr);
char* prop_area_dirty_backup(struct prop_area* pa);

/* Constants */
#define PA_SIZE_DEFAULT (1024 * 1024)  // 1MB default size
#define PA_SIZE_MAX     (1024 * 1024) // 1MB maximum size

#ifdef __cplusplus
}
#endif

#endif /* _PROP_AREA_H */