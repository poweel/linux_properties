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

#include "prop_area.h"
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>

/**
 * @file prop_area.c
 * @brief Property storage area implementation
 */

/* Internal helper functions */
static void* allocate_obj(struct prop_area* pa, size_t size, uint32_t* offset);
static struct prop_trie_node* find_property(struct prop_area* pa, 
                                           struct prop_trie_node* const trie,
                                           const char* name, uint32_t namelen,
                                           const char* value, uint32_t valuelen,
                                           bool alloc_if_needed);
static int cmp_prop_name(const char* one, uint32_t one_len, 
                        const char* two, uint32_t two_len);

/**
 * Create a new property area
 */
struct prop_area* prop_area_create(const char* filename, size_t size) {
    if (size < sizeof(struct prop_area) + 1024) {
        size = PA_SIZE_DEFAULT;
    }
    if (size > PA_SIZE_MAX) {
        size = PA_SIZE_MAX;
    }

    // Creating property area file

    // Create and initialize the file
    int fd = open(filename, O_RDWR | O_CREAT | O_EXCL, 0644);
    if (fd < 0) {
        if (errno == EEXIST) {
            // File exists, try to open it
            return prop_area_open(filename);
        }
        return NULL;
    }

    // Set file size
    if (ftruncate(fd, size) < 0) {
        close(fd);
        unlink(filename);
        return NULL;
    }

    // Map the file
    void* ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    
    if (ptr == MAP_FAILED) {
        unlink(filename);
        return NULL;
    }

    // Initialize the prop_area
    struct prop_area* pa = (struct prop_area*)ptr;
    memset(pa, 0, sizeof(struct prop_area));
    
    pa->magic_ = PROP_AREA_MAGIC;
    pa->version_ = PROP_AREA_VERSION;
    atomic_init(&pa->serial_, 1);
    
    // Start allocation from offset 4 to avoid offset 0 (which represents NULL)
    // This is consistent with Android's implementation
    pa->bytes_used_ = 4;

    // Create root trie node
    uint32_t root_offset = 0;
    struct prop_trie_node* root = prop_area_new_trie_node(pa, "", 0, &root_offset);
    if (!root) {
        munmap(ptr, size);
        unlink(filename);
        return NULL;
    }
    
    // Save root offset
    pa->root_offset_ = root_offset;

    return pa;
}

/**
 * Open existing property area
 */
struct prop_area* prop_area_open(const char* filename) {
    int fd = open(filename, O_RDWR);
    if (fd < 0) {
        return NULL;
    }

    struct stat st;
    if (fstat(fd, &st) < 0) {
        close(fd);
        return NULL;
    }

    void* ptr = mmap(NULL, st.st_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    
    if (ptr == MAP_FAILED) {
        return NULL;
    }

    struct prop_area* pa = (struct prop_area*)ptr;
    
    // Validate magic and version
    if (pa->magic_ != PROP_AREA_MAGIC || pa->version_ != PROP_AREA_VERSION) {
        munmap(ptr, st.st_size);
        return NULL;
    }

    // Check if root_offset_ is valid
    // In our implementation, valid offsets start from 4, so 0 indicates uninitialized
    if (pa->root_offset_ == 0) {
        munmap(ptr, st.st_size);
        unlink(filename);
        return NULL; // Force recreation
    }
    return pa;
}

/**
 * Close property area
 */
void prop_area_close(struct prop_area* pa) {
    if (pa) {
        // We don't know the exact size, but munmap will handle it
        munmap(pa, PA_SIZE_MAX);
    }
}

/**
 * Allocate object within property area
 */
static void* allocate_obj(struct prop_area* pa, size_t size, uint32_t* offset) {
    const size_t aligned = EMBEDDED_ALIGN(size, sizeof(uint32_t));
    
    // Calculate available space in data area (reserve PROP_VALUE_MAX bytes for dirty backup)
    size_t available_space = PA_SIZE_DEFAULT - sizeof(struct prop_area) - PROP_VALUE_MAX;
    
    // Bounds check
    if (pa->bytes_used_ + aligned > available_space) {
        return NULL;
    }

    *offset = pa->bytes_used_;
    pa->bytes_used_ += aligned;
    
    return pa->data_ + *offset;
}

/**
 * Public wrapper for allocate_obj
 */
void* prop_area_allocate_obj(struct prop_area* pa, size_t size, uint32_t* offset) {
    return allocate_obj(pa, size, offset);
}

/**
 * Create new trie node
 */
struct prop_trie_node* prop_area_new_trie_node(struct prop_area* pa, 
                                               const char* name, uint32_t namelen,
                                               uint32_t* offset) {
    uint32_t node_offset;
    const size_t size = sizeof(struct prop_trie_node) + namelen + 1;
    struct prop_trie_node* node = allocate_obj(pa, size, &node_offset);
    
    if (!node) {
        return NULL;
    }

    memset(node, 0, sizeof(struct prop_trie_node));
    node->namelen = namelen;
    if (namelen > 0 && name) {
        memcpy(node->name, name, namelen);
    }
    node->name[namelen] = '\0';

    if (offset) {
        *offset = node_offset;
    }

    return node;
}

/**
 * Create new property info
 */
struct prop_info* prop_area_new_prop_info(struct prop_area* pa,
                                          const char* name, uint32_t namelen,
                                          const char* value, uint32_t valuelen,
                                          uint32_t* offset) {
    uint32_t info_offset;
    const size_t size = sizeof(struct prop_info) + namelen + 1;
    struct prop_info* info = allocate_obj(pa, size, &info_offset);
    
    if (!info) {
        return NULL;
    }

    memset(info, 0, sizeof(struct prop_info));
    
    // Set property name
    memcpy(info->name, name, namelen);
    info->name[namelen] = '\0';

    // Set value (handle long properties)
    if (valuelen < PROP_VALUE_MAX) {
        memcpy(info->value, value, valuelen);
        info->value[valuelen] = '\0';
        
        // Set serial with length in upper 8 bits
        uint32_t serial = (valuelen << 24) | 2;  // Version 2, not dirty
        atomic_init(&info->serial, serial);
    } else {
        // Long property - store error message
        snprintf(info->long_property.error_message, 56, 
                "Property value too long (%u > %d)", valuelen, PROP_VALUE_MAX - 1);
        
        // Set serial with kLongFlag
        uint32_t serial = (0xff << 24) | 2;  // Max length, version 2
        atomic_init(&info->serial, serial);
    }

    if (offset) {
        *offset = info_offset;
    }

    return info;
}

/**
 * Compare property names
 */
static int cmp_prop_name(const char* one, uint32_t one_len, 
                        const char* two, uint32_t two_len) {
    if (one_len < two_len) return -1;
    if (one_len > two_len) return 1;
    return strncmp(one, two, one_len);
}

/**
 * Find property in trie structure
 */
static struct prop_trie_node* find_property(struct prop_area* pa, 
                                           struct prop_trie_node* const trie,
                                           const char* name, uint32_t namelen,
                                           const char* value, uint32_t valuelen,
                                           bool alloc_if_needed) {
    if (!name || namelen == 0) {
        return NULL;
    }

    const char* remaining_name = name;
    struct prop_trie_node* current = trie;

    while (true) {
        const char* sep = strchr(remaining_name, '.');
        const bool want_subtree = (sep != NULL);
        const uint32_t substr_size = want_subtree ? sep - remaining_name : strlen(remaining_name);

        if (substr_size == 0) {
            return NULL;
        }

        struct prop_trie_node* root = NULL;
        uint32_t children_offset = atomic_load_explicit(&current->children, memory_order_acquire);
        if (children_offset != 0) {
            root = (struct prop_trie_node*)(pa->data_ + children_offset);
        }

        // Search for matching child
        struct prop_trie_node* child = root;
        while (child) {
            const int ret = cmp_prop_name(substr_size ? remaining_name : name, substr_size,
                                        child->name, child->namelen);
            if (ret == 0) {
                if (want_subtree) {
                    current = child;
                    remaining_name = sep + 1;
                    goto next_level;
                } else {
                    // Found exact match
                    if (alloc_if_needed && atomic_load(&child->prop) == 0) {
                        // Need to create prop_info
                        uint32_t prop_offset;
                        struct prop_info* prop_info = 
                            prop_area_new_prop_info(pa, name, namelen, value, valuelen, &prop_offset);
                        if (prop_info) {
                            atomic_store(&child->prop, prop_offset);
                        }
                    }
                    return child;
                }
            }

            // Navigate BST
            uint32_t next_offset = (ret < 0) ? 
                atomic_load_explicit(&child->left, memory_order_acquire) :
                atomic_load_explicit(&child->right, memory_order_acquire);
            
            child = next_offset ? (struct prop_trie_node*)(pa->data_ + next_offset) : NULL;
        }

        // Child not found
        if (!alloc_if_needed) {
            return NULL;
        }

        // Create new child node
        uint32_t new_child_offset;
        struct prop_trie_node* new_child = 
            prop_area_new_trie_node(pa, remaining_name, substr_size, &new_child_offset);
        if (!new_child) {
            return NULL;
        }

        // Insert into BST
        if (root == NULL) {
            atomic_store(&current->children, new_child_offset);
        } else {
            struct prop_trie_node* insert_point = root;
            while (true) {
                const int ret = cmp_prop_name(remaining_name, substr_size,
                                            insert_point->name, insert_point->namelen);
                atomic_uint_least32_t* next_ptr = (ret < 0) ? &insert_point->left : &insert_point->right;
                uint32_t next_offset = atomic_load(next_ptr);
                
                if (next_offset == 0) {
                    atomic_store(next_ptr, new_child_offset);
                    break;
                }
                insert_point = (struct prop_trie_node*)(pa->data_ + next_offset);
            }
        }

        if (want_subtree) {
            current = new_child;
            remaining_name = sep + 1;
        } else {
            // Create property info for new node
            uint32_t prop_offset;
            struct prop_info* prop_info = 
                prop_area_new_prop_info(pa, name, namelen, value, valuelen, &prop_offset);
            if (prop_info) {
                atomic_store(&new_child->prop, prop_offset);
            }
            return new_child;
        }

next_level:;
    }
}

/**
 * Find property by name
 */
const struct prop_info* prop_area_find(struct prop_area* pa, const char* name) {
    if (!pa || !name) {
        return NULL;
    }

    // Get root node using offset
    struct prop_trie_node* root = (struct prop_trie_node*)prop_area_offset_to_ptr(pa, pa->root_offset_);
    if (!root) {
        return NULL;
    }
    
    struct prop_trie_node* node = find_property(pa, root, name, strlen(name), NULL, 0, false);
    if (!node) {
        return NULL;
    }

    uint32_t prop_offset = atomic_load(&node->prop);
    if (prop_offset == 0) {
        return NULL;
    }

    return (struct prop_info*)(pa->data_ + prop_offset);
}

/**
 * Add new property
 */
int prop_area_add(struct prop_area* pa, const char* name, const char* value) {
    if (!pa || !name || !value) {
        return -1;
    }

    // Get root node
    struct prop_trie_node* root = (struct prop_trie_node*)prop_area_offset_to_ptr(pa, pa->root_offset_);
    if (!root) {
        return -1;
    }
    
    struct prop_trie_node* node = find_property(pa, root, name, strlen(name), 
                                               value, strlen(value), true);
    return node ? 0 : -1;
}

/**
 * Update existing property
 */
int prop_area_update(struct prop_area* pa, struct prop_info* pi, 
                     const char* value, uint32_t len) {
    if (!pa || !pi || !value || len >= PROP_VALUE_MAX) {
        return -1;
    }

    // Get old serial
    uint32_t old_serial = atomic_load(&pi->serial);
    
    // Backup old value to dirty area
    char* dirty_backup = prop_area_dirty_backup(pa);
    uint32_t old_len = SERIAL_VALUE_LEN(old_serial);
    memcpy(dirty_backup, pi->value, old_len + 1);
    
    // Set dirty bit
    atomic_store(&pi->serial, old_serial | 1);
    
    // Write new value
    memcpy(pi->value, value, len);
    pi->value[len] = '\0';
    
    // Clear dirty bit and update serial
    uint32_t new_serial = (len << 24) | ((old_serial + 2) & 0xffffff);
    atomic_store(&pi->serial, new_serial);
    
    return 0;
}

/**
 * Utility functions
 */
void* prop_area_offset_to_ptr(struct prop_area* pa, uint32_t offset) {
    if (offset == 0) {
        return NULL; // 0 represents NULL pointer
    }
    
    // Bounds check: offset should be at least 4 (our minimum) and less than bytes_used_
    if (offset < 4 || offset >= pa->bytes_used_) {
        return NULL;
    }
    
    return pa->data_ + offset;
}

uint32_t prop_area_ptr_to_offset(struct prop_area* pa, void* ptr) {
    return ptr ? ((char*)ptr - pa->data_) : 0;
}

char* prop_area_dirty_backup(struct prop_area* pa) {
    // Dirty backup area is at the very end of the memory area
    // We need to calculate the total size, but since we don't store it,
    // let's use a fixed offset approach for now
    return pa->data_ + PA_SIZE_DEFAULT - sizeof(struct prop_area) - PROP_VALUE_MAX;
}

/* Forward declaration for trie traversal */
static void traverse_trie_node(struct prop_area* pa, struct prop_trie_node* node,
                               char* name_buffer, int name_len,
                               prop_area_callback_fn callback, void* cookie, int* count);

/**
 * Enumerate all properties in the area
 */
int prop_area_foreach(struct prop_area* pa, prop_area_callback_fn callback, void* cookie) {
    if (!pa || !callback) {
        return -1;
    }
    
    if (pa->root_offset_ == 0 || pa->root_offset_ < 4) {
        return 0;
    }
    
    struct prop_trie_node* root = (struct prop_trie_node*)prop_area_offset_to_ptr(pa, pa->root_offset_);
    if (!root) {
        return -1;
    }
    
    char name_buffer[PROP_NAME_MAX * 10];  // Large buffer for deep nesting
    int count = 0;
    
    // Start traversal from root's children
    uint32_t child_offset = atomic_load(&root->children);
    if (child_offset == 0) {
        return 0;
    }
    
    struct prop_trie_node* child = (struct prop_trie_node*)prop_area_offset_to_ptr(pa, child_offset);
    if (child) {
        traverse_trie_node(pa, child, name_buffer, 0, callback, cookie, &count);
    }
    return count;
}

/**
 * Recursively traverse trie nodes
 */
static void traverse_trie_node(struct prop_area* pa, struct prop_trie_node* node,
                               char* name_buffer, int name_len,
                               prop_area_callback_fn callback, void* cookie, int* count) {
    if (!node) {
        return;
    }
    
    // Add this node's name to the buffer
    int new_name_len = name_len;
    if (node->namelen > 0) {
        if (name_len > 0) {
            name_buffer[new_name_len++] = '.';  // Add separator
        }
        memcpy(name_buffer + new_name_len, node->name, node->namelen);
        new_name_len += node->namelen;
    }
    name_buffer[new_name_len] = '\0';  // Null terminate
    
    // If this node has a property, call the callback
    uint32_t prop_offset = atomic_load(&node->prop);
    if (prop_offset != 0) {
        struct prop_info* pi = (struct prop_info*)prop_area_offset_to_ptr(pa, prop_offset);
        if (pi) {
            uint32_t serial = atomic_load(&pi->serial);
            uint32_t len = SERIAL_VALUE_LEN(serial);
            
            // Read the value safely
            char value[PROP_VALUE_MAX];
            if (SERIAL_DIRTY(serial)) {
                memcpy(value, prop_area_dirty_backup(pa), len + 1);
            } else {
                memcpy(value, pi->value, len + 1);
            }
            value[len] = '\0';  // Ensure null termination
            
            callback(pi, name_buffer, value, serial, cookie);
            (*count)++;
        }
    }
    
    // Traverse children (down the tree)
    uint32_t child_offset = atomic_load(&node->children);
    if (child_offset != 0) {
        struct prop_trie_node* child = (struct prop_trie_node*)prop_area_offset_to_ptr(pa, child_offset);
        if (child) {
            traverse_trie_node(pa, child, name_buffer, new_name_len, callback, cookie, count);
        }
    }
    
    // Traverse siblings (same level, right side of BST)
    uint32_t right_offset = atomic_load(&node->right);
    if (right_offset != 0) {
        struct prop_trie_node* right = (struct prop_trie_node*)prop_area_offset_to_ptr(pa, right_offset);
        if (right) {
            traverse_trie_node(pa, right, name_buffer, name_len, callback, cookie, count);
        }
    }
    
    // Traverse siblings (same level, left side of BST)
    uint32_t left_offset = atomic_load(&node->left);
    if (left_offset != 0) {
        struct prop_trie_node* left = (struct prop_trie_node*)prop_area_offset_to_ptr(pa, left_offset);
        if (left) {
            traverse_trie_node(pa, left, name_buffer, name_len, callback, cookie, count);
        }
    }
}