# Embedded Property System

A lightweight, high-performance property system designed for embedded systems, based on Android's property system architecture.

## Features

- **High Performance**: Lock-free reads with microsecond latency
- **Memory Efficient**: Compact data structures with 4-byte alignment
- **Concurrent Safe**: Atomic operations with dirty backup mechanism
- **Hierarchical Names**: Support for dot-separated property namespaces
- **Cross-Process**: Shared memory for zero-copy property access
- **Lightweight Service**: Centralized property management daemon
- **Embedded Friendly**: Minimal dependencies, configurable memory usage

> 📊 **详细对比分析**: 参见 [PROJECT_OVERVIEW.md](/docs/PROJECT_OVERVIEW.md) 了解本系统与Android原版的详细技术对比，包括兼容性保证、架构差异、移植策略等完整分析。

## Architecture

The system consists of several key components:

- **Property Storage**: Shared memory region with Trie-based indexing
- **Property Service**: Lightweight daemon for write operations
- **Client Library**: Lock-free read APIs and IPC-based write APIs
- **Command-Line Tools**: `getprop`, `setprop`, `proplist` utilities

### Memory Layout

```
Property Area (128KB - 1MB)
├── Header (magic, version, serial)
├── Root Trie Node
├── Dirty Backup Area (96 bytes)
└── Dynamic Allocation Region
    ├── Trie Nodes (indexed by property name segments)
    ├── Property Info Blocks (metadata + values)
    └── Long Property Storage (for values > 92 bytes)
```

### Data Structures

- **Trie Nodes**: Hierarchical indexing by dot-separated names
- **Property Info**: Atomic serial numbers with value storage
- **Offset Addressing**: 32-bit offsets for cross-process compatibility

## Quick Start

### Building

```bash
mkdir build && cd build
cmake ..
make
```

### Basic Usage

```c
#include "system_properties.h"

// Initialize the system
property_system_init(NULL);

// Set a property
property_set("device.name", "my_device");

// Get a property
char value[PROP_VALUE_MAX];
property_get("device.name", value, sizeof(value));
printf("Device name: %s\n", value);
```

### Running the Property Service

```bash
# Start the property service daemon
./property_service

# Use command-line tools
./getprop device.name
./setprop device.version "1.0.0"
./proplist
```

## API Reference

### Core Functions

```c
// System initialization
int property_system_init(const char* property_filename);

// Property operations
int property_get(const char* name, char* value, int value_len);
int property_set(const char* name, const char* value);
const struct prop_info* property_find(const char* name);

// Advanced operations
void property_read_callback(const struct prop_info* pi, 
                           prop_callback_fn callback, void* cookie);
int property_wait(const struct prop_info* pi, uint32_t old_serial, 
                  uint32_t* new_serial_ptr, int timeout_ms);
int property_foreach(prop_callback_fn callback, void* cookie);

// Service functions
int property_service_init(const char* socket_path);
int property_service_run(void);
void property_service_stop(void);
```

### Constants

- `PROP_NAME_MAX`: Maximum property name length (32 bytes)
- `PROP_VALUE_MAX`: Maximum property value length (92 bytes)

## Examples

### Basic Property Operations

```c
// Set hierarchical properties
property_set("net.interface.eth0.ip", "192.168.1.100");
property_set("net.interface.eth0.mask", "255.255.255.0");

// Read properties
char ip[PROP_VALUE_MAX];
property_get("net.interface.eth0.ip", ip, sizeof(ip));
```

### Property Change Monitoring

```c
const struct prop_info* pi = property_find("system.status");
if (pi) {
    uint32_t old_serial = property_serial(pi);
    uint32_t new_serial;
    
    // Wait for change (with 5 second timeout)
    if (property_wait(pi, old_serial, &new_serial, 5000) == 0) {
        printf("Property changed!\n");
    }
}
```

### Using Callbacks for Efficient Reading

```c
void my_callback(const struct prop_info* pi, const char* name, 
                 const char* value, uint32_t serial, void* cookie) {
    printf("%s = %s (serial: %u)\n", name, value, serial);
}

const struct prop_info* pi = property_find("debug.level");
property_read_callback(pi, my_callback, NULL);
```

## Design Principles

### Performance Optimizations

1. **Lock-Free Reads**: Direct shared memory access with atomic operations
2. **Dirty Backup Mechanism**: Concurrent read safety without locks
3. **Memory Alignment**: 4-byte alignment for optimal CPU access
4. **Offset Addressing**: Efficient cross-process pointer sharing
5. **Trie Indexing**: O(log n) property lookup performance

### Concurrency Control

1. **Atomic Serial Numbers**: Version tracking with embedded length
2. **Memory Ordering**: Acquire-release semantics for consistency
3. **Double-Check Reading**: Ensures data consistency during updates
4. **Centralized Writes**: Single property service prevents conflicts

### Memory Management

1. **Linear Allocator**: O(1) allocation with no fragmentation
2. **Compact Structures**: Minimal memory overhead per property
3. **Shared Memory**: Zero-copy access across processes
4. **Long Property Support**: Efficient handling of values > 92 bytes

## Limitations

- **No Memory Reclamation**: Linear allocator cannot free memory
- **Update Length Restriction**: Existing properties cannot grow beyond 92 bytes
- **Single Writer**: Only property service can perform write operations
- **Fixed Memory Pool**: Property area size determined at creation

## Embedded System Considerations

### Memory Usage

- Default property area: 128KB
- Maximum property area: 1MB
- Per-property overhead: ~100 bytes (depends on name length)
- Long properties: Additional storage for values > 92 bytes

### Dependencies

- Standard C library (libc)
- POSIX threads (pthread)
- Unix domain sockets
- Memory mapping (mmap)
- Atomic operations (C11 stdatomic.h)

### Porting Notes

- Replace Android-specific logging with standard printf/syslog
- Adapt file paths for target filesystem layout
- Configure memory pool size based on available RAM
- Consider using alternative IPC mechanisms if Unix sockets unavailable

## Testing

```bash
# Build with tests
cmake -DBUILD_TESTING=ON ..
make
ctest
```

## License

Licensed under the Apache License, Version 2.0. See LICENSE file for details.

This implementation is based on the Android Open Source Project's property system, adapted for embedded systems use.

## Contributing

1. Fork the repository
2. Create a feature branch
3. Add tests for new functionality
4. Ensure all tests pass
5. Submit a pull request

## Support

For questions and support:
- Check the examples directory for usage patterns
- Review the API documentation in include/system_properties.h
- File issues for bugs or feature requests