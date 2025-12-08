# 嵌入式系统移植指南

本文档详细介绍如何将Android属性系统移植到各种嵌入式系统平台。

## 📋 目录

1. [系统要求](#系统要求)
2. [依赖分析](#依赖分析)
3. [平台适配](#平台适配)
4. [内存配置](#内存配置)
5. [文件系统适配](#文件系统适配)
6. [进程间通信适配](#进程间通信适配)
7. [特定平台移植](#特定平台移植)
8. [性能优化](#性能优化)
9. [故障排除](#故障排除)

## 🎯 系统要求

### 最低硬件要求

| 资源 | 最低要求 | 推荐配置 | 说明 |
|------|----------|----------|------|
| **RAM** | 256KB | 1MB+ | 包含属性存储区域 |
| **存储** | 64KB | 256KB+ | 属性持久化存储 |
| **CPU** | ARM Cortex-M3+ | ARM Cortex-A7+ | 支持原子操作 |
| **频率** | 48MHz | 100MHz+ | 影响IPC性能 |

### 软件依赖

```bash
# 必需的系统功能
- POSIX线程支持 (pthread)
- 内存映射 (mmap/munmap)
- Unix域套接字或替代IPC机制
- 原子操作支持 (C11 stdatomic.h)
- 文件系统支持

# 可选功能
- Futex系统调用 (用于高效同步)
- 信号处理 (用于优雅关闭)
- 系统日志 (用于调试)
```

## 🔍 依赖分析

### 核心依赖关系图

```mermaid
graph TB
    subgraph "应用层依赖"
        APP["嵌入式应用"] --> PROPAPI["属性API"]
    end
    
    subgraph "系统库依赖"
        PROPAPI --> LIBC["C标准库"]
        PROPAPI --> PTHREAD["POSIX线程"]
        PROPAPI --> MMAN["内存映射"]
        PROPAPI --> SOCKET["套接字/IPC"]
    end
    
    subgraph "内核依赖"
        LIBC --> KERNEL["操作系统内核"]
        PTHREAD --> KERNEL
        MMAN --> KERNEL
        SOCKET --> KERNEL
    end
    
    subgraph "硬件依赖"
        KERNEL --> ATOMIC["原子操作指令"]
        KERNEL --> MMU["内存管理单元"]
        KERNEL --> TIMER["定时器"]
    end
```

### 关键系统调用

```c
// 必需的系统调用
mmap()          // 共享内存映射
munmap()        // 内存解映射
open()          // 文件操作
close()         // 文件关闭
socket()        // IPC通信
bind()          // 套接字绑定
listen()        // 监听连接
accept()        // 接受连接
send()/recv()   // 数据传输

// 可选的系统调用
futex()         // 高效同步原语
ftruncate()     // 文件大小调整
select()/poll() // I/O多路复用
```

## 🔧 平台适配

### 1. Linux平台移植 (标准)

```bash
# 直接编译，无需修改
cd system_properties
./build.sh --type Release --tests
```

**适配要点**：
- 使用标准的Unix域套接字
- 使用`/tmp`目录存储属性文件
- 完整的mmap和futex支持

### 2. FreeRTOS平台移植

**修改文件**：`src/system_properties.c`, `src/property_service.c`

```c
// 替换Unix域套接字为FreeRTOS消息队列
#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"

// 全局消息队列
static QueueHandle_t g_property_queue = NULL;
static SemaphoreHandle_t g_property_mutex = NULL;

// 初始化IPC机制
int property_service_init(const char* socket_path) {
    (void)socket_path;  // 忽略套接字路径
    
    // 创建消息队列
    g_property_queue = xQueueCreate(10, sizeof(struct prop_msg));
    if (!g_property_queue) {
        return -1;
    }
    
    // 创建互斥锁
    g_property_mutex = xSemaphoreCreateMutex();
    if (!g_property_mutex) {
        vQueueDelete(g_property_queue);
        return -1;
    }
    
    return 0;
}

// 发送属性设置请求
int property_set(const char* name, const char* value) {
    struct prop_msg msg;
    msg.cmd = PROP_MSG_SETPROP2;
    strncpy(msg.name, name, PROP_NAME_MAX - 1);
    strncpy(msg.value, value, PROP_VALUE_MAX - 1);
    
    if (xQueueSend(g_property_queue, &msg, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return -1;
    }
    
    return 0;
}
```

**内存映射替代**：
```c
// 使用静态内存分配替代mmap
static uint8_t g_property_memory[PA_SIZE_DEFAULT];

struct prop_area* prop_area_create(const char* filename, size_t size) {
    (void)filename;  // 忽略文件名
    
    if (size > sizeof(g_property_memory)) {
        size = sizeof(g_property_memory);
    }
    
    struct prop_area* pa = (struct prop_area*)g_property_memory;
    memset(pa, 0, sizeof(struct prop_area));
    
    pa->magic_ = PROP_AREA_MAGIC;
    pa->version_ = PROP_AREA_VERSION;
    atomic_init(&pa->serial_, 1);
    pa->bytes_used_ = sizeof(struct prop_area);
    
    return pa;
}
```

### 3. Zephyr RTOS平台移植

**内核配置**：
```kconfig
# prj.conf
CONFIG_POSIX_API=y
CONFIG_POSIX_MQUEUE=y
CONFIG_PTHREAD_IPC=y
CONFIG_HEAP_MEM_POOL_SIZE=524288
CONFIG_MAIN_STACK_SIZE=8192
```

**适配代码**：
```c
#include <zephyr.h>
#include <sys/mman.h>
#include <posix/pthread.h>

// 使用Zephyr的消息队列
#include <zephyr/kernel.h>

K_MSGQ_DEFINE(property_msgq, sizeof(struct prop_msg), 10, 4);

int property_set(const char* name, const char* value) {
    struct prop_msg msg;
    // ... 填充消息
    
    return k_msgq_put(&property_msgq, &msg, K_MSEC(1000));
}
```

### 4. QNX Neutrino平台移植

**编译设置**：
```makefile
# Makefile.qnx
CC = qcc
CFLAGS = -Vgcc_nto$(CPU) -Wall -O2
LDFLAGS = -Vgcc_nto$(CPU)
LIBS = -lpthread

# 特殊适配
CFLAGS += -DQNX_PLATFORM
```

**QNX特定代码**：
```c
#ifdef QNX_PLATFORM
#include <sys/neutrino.h>
#include <sys/iomsg.h>

// 使用QNX消息传递
int property_set_qnx(const char* name, const char* value) {
    int coid = ConnectAttach(0, 0, property_service_chid, _NTO_SIDE_CHANNEL, 0);
    if (coid == -1) {
        return -1;
    }
    
    struct prop_msg msg;
    // ... 设置消息内容
    
    int ret = MsgSend(coid, &msg, sizeof(msg), NULL, 0);
    ConnectDetach(coid);
    
    return (ret == EOK) ? 0 : -1;
}
#endif
```

## 📝 内存配置

### 内存布局优化

```c
// 针对不同内存大小的配置预设

// 微控制器配置 (256KB RAM)
#define PA_SIZE_MICRO    (32 * 1024)   // 32KB
#define PROP_MAX_COUNT   100
#define PROP_VALUE_MAX   32             // 减少值大小

// 嵌入式配置 (1MB RAM)
#define PA_SIZE_EMBEDDED (128 * 1024)  // 128KB
#define PROP_MAX_COUNT   500
#define PROP_VALUE_MAX   92             // 标准大小

// 完整配置 (4MB+ RAM)
#define PA_SIZE_FULL     (1024 * 1024) // 1MB
#define PROP_MAX_COUNT   2000
#define PROP_VALUE_MAX   92
```

### 内存使用估算

```c
// 内存使用计算器
size_t calculate_memory_usage(int property_count, int avg_name_len, int avg_value_len) {
    size_t header_size = sizeof(struct prop_area);
    size_t trie_overhead = property_count * sizeof(struct prop_trie_node);
    size_t prop_info_size = property_count * (sizeof(struct prop_info) + avg_name_len);
    size_t value_storage = property_count * avg_value_len;
    
    // 添加20%的碎片化开销
    size_t total = header_size + trie_overhead + prop_info_size + value_storage;
    return total * 1.2;
}

// 示例使用
size_t needed = calculate_memory_usage(200, 20, 40);  // 200个属性，平均20字符名称，40字符值
printf("需要内存: %zu bytes (%.1f KB)\n", needed, needed / 1024.0);
```

## 🗃️ 文件系统适配

### 1. 有文件系统的平台

```c
// 标准文件系统实现
#define PROPERTY_FILE_PATH "/etc/properties"
#define PROPERTY_SOCKET_PATH "/var/run/property_service"

// 确保目录存在
int ensure_directories(void) {
    struct stat st;
    
    // 创建配置目录
    if (stat("/etc", &st) != 0) {
        mkdir("/etc", 0755);
    }
    
    // 创建运行时目录
    if (stat("/var/run", &st) != 0) {
        mkdir("/var/run", 0755);
    }
    
    return 0;
}
```

### 2. 无文件系统的平台

```c
// 使用EEPROM或NVRAM存储
#include "nvram_driver.h"

#define NVRAM_PROPERTY_BASE 0x1000
#define NVRAM_PROPERTY_SIZE (64 * 1024)

struct prop_area* prop_area_create_nvram(size_t size) {
    if (size > NVRAM_PROPERTY_SIZE) {
        size = NVRAM_PROPERTY_SIZE;
    }
    
    // 直接映射NVRAM地址
    struct prop_area* pa = (struct prop_area*)NVRAM_PROPERTY_BASE;
    
    // 检查是否已初始化
    if (pa->magic_ != PROP_AREA_MAGIC) {
        // 初始化新的属性区域
        memset(pa, 0, sizeof(struct prop_area));
        pa->magic_ = PROP_AREA_MAGIC;
        pa->version_ = PROP_AREA_VERSION;
        atomic_init(&pa->serial_, 1);
        pa->bytes_used_ = sizeof(struct prop_area);
    }
    
    return pa;
}

// 持久化保存
int property_sync_nvram(void) {
    // NVRAM通常是非易失性的，不需要特殊操作
    return 0;
}
```

### 3. 混合存储策略

```c
// 内存 + 定期同步到存储
static struct prop_area* g_ram_area = NULL;
static timer_t g_sync_timer;

void sync_to_storage(union sigval sv) {
    (void)sv;
    
    // 将内存中的属性写入存储
    FILE* fp = fopen("/data/properties.backup", "wb");
    if (fp) {
        fwrite(g_ram_area, 1, g_ram_area->bytes_used_, fp);
        fclose(fp);
    }
}

int setup_periodic_sync(void) {
    struct sigevent sev;
    struct itimerspec its;
    
    sev.sigev_notify = SIGEV_THREAD;
    sev.sigev_notify_function = sync_to_storage;
    sev.sigev_notify_attributes = NULL;
    
    timer_create(CLOCK_REALTIME, &sev, &g_sync_timer);
    
    // 每30秒同步一次
    its.it_interval.tv_sec = 30;
    its.it_interval.tv_nsec = 0;
    its.it_value.tv_sec = 30;
    its.it_value.tv_nsec = 0;
    
    return timer_settime(g_sync_timer, 0, &its, NULL);
}
```

## 🔗 进程间通信适配

### IPC机制选择矩阵

| 平台 | 推荐IPC | 替代方案 | 性能 | 复杂度 |
|------|---------|----------|------|--------|
| **Linux** | Unix Socket | Message Queue | 高 | 低 |
| **FreeRTOS** | Queue | Direct Call | 中 | 中 |
| **Zephyr** | Message Queue | Mailbox | 中 | 低 |
| **QNX** | MsgSend/MsgReceive | Pulses | 高 | 高 |
| **VxWorks** | Message Queue | Shared Memory | 中 | 中 |

### 通用IPC抽象层

```c
// ipc_abstraction.h
typedef struct {
    int (*init)(const char* name);
    int (*send)(const void* data, size_t len);
    int (*recv)(void* data, size_t len, int timeout_ms);
    void (*cleanup)(void);
} ipc_interface_t;

// 平台特定实现
#ifdef PLATFORM_LINUX
static const ipc_interface_t g_ipc = {
    .init = unix_socket_init,
    .send = unix_socket_send,
    .recv = unix_socket_recv,
    .cleanup = unix_socket_cleanup
};
#elif PLATFORM_FREERTOS
static const ipc_interface_t g_ipc = {
    .init = freertos_queue_init,
    .send = freertos_queue_send,
    .recv = freertos_queue_recv,
    .cleanup = freertos_queue_cleanup
};
#endif

// 统一的属性设置接口
int property_set(const char* name, const char* value) {
    struct prop_msg msg;
    // ... 填充消息
    
    return g_ipc.send(&msg, sizeof(msg));
}
```

## 🎯 特定平台移植

### ARM Cortex-M系列

**特殊考虑**：
- 有限的RAM (通常 < 1MB)
- 无MMU (部分型号)
- 有限的原子操作支持

```c
// cortex_m_port.h
#ifndef CORTEX_M_PORT_H
#define CORTEX_M_PORT_H

// Cortex-M特定的原子操作
#if defined(__ARM_ARCH_6M__)
// Cortex-M0/M0+: 使用中断禁用
#define ATOMIC_LOAD(ptr) ({ \
    uint32_t primask = __get_PRIMASK(); \
    __disable_irq(); \
    uint32_t val = *(ptr); \
    __set_PRIMASK(primask); \
    val; \
})

#define ATOMIC_STORE(ptr, val) do { \
    uint32_t primask = __get_PRIMASK(); \
    __disable_irq(); \
    *(ptr) = (val); \
    __set_PRIMASK(primask); \
} while(0)

#else
// Cortex-M3/M4/M7: 使用LDREX/STREX
#define ATOMIC_LOAD(ptr) __LDREXW((volatile uint32_t*)(ptr))
#define ATOMIC_STORE(ptr, val) __STREXW((val), (volatile uint32_t*)(ptr))
#endif

// 内存配置
#define PA_SIZE_CORTEX_M (16 * 1024)  // 16KB
#define PROP_VALUE_MAX 32             // 减少到32字节

#endif
```

### RISC-V平台

```c
// riscv_port.h
#ifndef RISCV_PORT_H
#define RISCV_PORT_H

// RISC-V原子操作支持
#ifdef __riscv_atomic
#define ATOMIC_LOAD(ptr) __atomic_load_n(ptr, __ATOMIC_ACQUIRE)
#define ATOMIC_STORE(ptr, val) __atomic_store_n(ptr, val, __ATOMIC_RELEASE)
#else
// 软件原子操作实现
static inline uint32_t riscv_atomic_load(volatile uint32_t* ptr) {
    uint32_t val;
    __asm__ volatile("lw %0, 0(%1)" : "=r"(val) : "r"(ptr) : "memory");
    return val;
}

static inline void riscv_atomic_store(volatile uint32_t* ptr, uint32_t val) {
    __asm__ volatile("sw %0, 0(%1)" : : "r"(val), "r"(ptr) : "memory");
}

#define ATOMIC_LOAD(ptr) riscv_atomic_load(ptr)
#define ATOMIC_STORE(ptr, val) riscv_atomic_store(ptr, val)
#endif

#endif
```

## ⚡ 性能优化

### 1. 内存访问优化

```c
// 缓存行对齐优化
#define CACHE_LINE_SIZE 64
#define CACHE_ALIGNED __attribute__((aligned(CACHE_LINE_SIZE)))

struct CACHE_ALIGNED prop_info_fast {
    atomic_uint_least32_t serial;
    char value[PROP_VALUE_MAX];
    char name[0];
} CACHE_ALIGNED;

// 预取优化
static inline void prefetch_property(const struct prop_info* pi) {
#ifdef __GNUC__
    __builtin_prefetch(pi, 0, 3);  // 读取，高时间局部性
    __builtin_prefetch(pi->value, 0, 3);
#endif
}
```

### 2. 查找算法优化

```c
// 针对嵌入式系统的简化查找
struct prop_hash_entry {
    uint32_t hash;
    struct prop_info* info;
};

// 简单哈希表实现
#define HASH_TABLE_SIZE 64
static struct prop_hash_entry g_hash_table[HASH_TABLE_SIZE];

static uint32_t simple_hash(const char* name) {
    uint32_t hash = 5381;
    while (*name) {
        hash = ((hash << 5) + hash) + *name++;
    }
    return hash % HASH_TABLE_SIZE;
}

const struct prop_info* fast_property_find(const char* name) {
    uint32_t hash = simple_hash(name);
    
    for (int i = 0; i < 8; i++) {  // 最多8次线性探测
        int idx = (hash + i) % HASH_TABLE_SIZE;
        if (g_hash_table[idx].info == NULL) {
            break;  // 未找到
        }
        
        if (g_hash_table[idx].hash == hash && 
            strcmp(g_hash_table[idx].info->name, name) == 0) {
            return g_hash_table[idx].info;
        }
    }
    
    return NULL;
}
```

### 3. 编译优化

```makefile
# 嵌入式优化编译选项
CFLAGS += -Os                    # 优化代码大小
CFLAGS += -ffunction-sections    # 分离函数段
CFLAGS += -fdata-sections        # 分离数据段
CFLAGS += -flto                  # 链接时优化

LDFLAGS += -Wl,--gc-sections     # 垃圾回收未使用段
LDFLAGS += -Wl,--strip-all       # 删除符号表

# ARM特定优化
ifeq ($(ARCH),arm)
CFLAGS += -mthumb                # 使用Thumb指令集
CFLAGS += -mcpu=cortex-m4        # 目标CPU
CFLAGS += -mfloat-abi=hard       # 硬件浮点
endif
```

## 🔧 故障排除

### 常见问题及解决方案

#### 1. 内存不足错误

**症状**：
```
ERROR: Failed to allocate property memory
ERROR: prop_area allocation failed
```

**解决方案**：
```c
// 减少内存配置
#define PA_SIZE_SMALL (32 * 1024)      // 32KB instead of 128KB
#define PROP_VALUE_MAX 32               // 32 bytes instead of 92

// 或者使用动态分配
struct prop_area* prop_area_create_dynamic(size_t size) {
    // 尝试分配请求的大小
    void* ptr = malloc(size);
    if (!ptr && size > PA_SIZE_SMALL) {
        // 失败时降级到小尺寸
        ptr = malloc(PA_SIZE_SMALL);
        size = PA_SIZE_SMALL;
    }
    
    if (!ptr) {
        return NULL;
    }
    
    // 初始化
    struct prop_area* pa = (struct prop_area*)ptr;
    memset(pa, 0, sizeof(struct prop_area));
    // ... 其他初始化
    
    return pa;
}
```

#### 2. 原子操作不支持

**症状**：
```
ERROR: Undefined reference to '__atomic_load_4'
ERROR: Undefined reference to '__atomic_store_4'
```

**解决方案**：
```c
// 提供软件原子操作实现
#ifndef __ATOMIC_RELAXED
// 定义内存序常量
#define __ATOMIC_RELAXED 0
#define __ATOMIC_ACQUIRE 2
#define __ATOMIC_RELEASE 3
#define __ATOMIC_SEQ_CST 5

// 软件实现
static volatile int g_atomic_lock = 0;

static inline void lock_atomic(void) {
    while (__sync_lock_test_and_set(&g_atomic_lock, 1)) {
        // 自旋等待
    }
}

static inline void unlock_atomic(void) {
    __sync_lock_release(&g_atomic_lock);
}

uint32_t __atomic_load_4(volatile void* ptr, int memorder) {
    (void)memorder;
    lock_atomic();
    uint32_t val = *(volatile uint32_t*)ptr;
    unlock_atomic();
    return val;
}

void __atomic_store_4(volatile void* ptr, uint32_t val, int memorder) {
    (void)memorder;
    lock_atomic();
    *(volatile uint32_t*)ptr = val;
    unlock_atomic();
}
#endif
```

#### 3. IPC通信失败

**症状**：
```
ERROR: Failed to connect to property service
ERROR: Socket bind failed: Address already in use
```

**诊断工具**：
```c
void diagnose_ipc_issue(void) {
    printf("=== IPC诊断信息 ===\n");
    
    // 检查套接字文件
    struct stat st;
    if (stat("/tmp/property_service", &st) == 0) {
        printf("套接字文件存在，大小: %ld\n", st.st_size);
        printf("权限: %o\n", st.st_mode & 0777);
    } else {
        printf("套接字文件不存在: %s\n", strerror(errno));
    }
    
    // 检查进程
    system("ps aux | grep property_service");
    
    // 检查端口占用
    system("netstat -an | grep property");
    
    // 检查权限
    printf("当前用户ID: %d\n", getuid());
    printf("当前组ID: %d\n", getgid());
}
```

### 调试工具

```c
// debug_utils.h
#ifdef DEBUG

#define PROP_DEBUG(fmt, ...) \
    printf("[PROP_DEBUG:%s:%d] " fmt "\n", __func__, __LINE__, ##__VA_ARGS__)

// 内存使用统计
void print_memory_stats(struct prop_area* pa) {
    printf("=== 属性系统内存统计 ===\n");
    printf("总大小: %u bytes\n", PA_SIZE_DEFAULT);
    printf("已使用: %u bytes (%.1f%%)\n", 
           pa->bytes_used_, 
           (pa->bytes_used_ * 100.0) / PA_SIZE_DEFAULT);
    printf("可用: %u bytes\n", PA_SIZE_DEFAULT - pa->bytes_used_);
    printf("全局序列号: %u\n", atomic_load(&pa->serial_));
}

// 属性转储
void dump_all_properties(struct prop_area* pa) {
    printf("=== 所有属性 ===\n");
    // 遍历Trie树并打印所有属性
    // TODO: 实现Trie遍历
}

#else
#define PROP_DEBUG(fmt, ...)
#define print_memory_stats(pa)
#define dump_all_properties(pa)
#endif
```

## 📚 参考资源

### 文档链接

- [原始Android属性系统文档](../Android属性系统设计分析.md)
- [CMake交叉编译指南](https://cmake.org/cmake/help/latest/manual/cmake-toolchains.7.html)
- [ARM嵌入式编程最佳实践](https://developer.arm.com/documentation)

### 测试命令

```bash
# 编译测试
./build.sh --type Debug --tests

# 内存泄漏检查
valgrind --leak-check=full ./test_basic

# 性能分析
perf record ./test_concurrency
perf report

# 静态分析
cppcheck --enable=all src/

# 代码覆盖率
gcov src/*.c
lcov --capture --directory . --output-file coverage.info
genhtml coverage.info --output-directory coverage_html
```

---

**移植完成检查清单**：

- [ ] 编译无错误无警告
- [ ] 基本功能测试通过
- [ ] 内存使用在预期范围内
- [ ] IPC通信正常工作
- [ ] 并发访问安全
- [ ] 性能满足要求
- [ ] 集成到目标系统成功
- [ ] 长时间运行稳定

如有问题，请参考故障排除部分或联系技术支持。