# 系统集成指南

本文档介绍如何将嵌入式属性系统集成到现有的嵌入式项目中。

## 📋 目录

1. [集成概述](#集成概述)
2. [快速集成](#快速集成)
3. [架构集成](#架构集成)
4. [启动流程集成](#启动流程集成)
5. [应用程序集成](#应用程序集成)
6. [系统服务集成](#系统服务集成)
7. [配置管理](#配置管理)
8. [监控和维护](#监控和维护)
9. [最佳实践](#最佳实践)

## 🎯 集成概述

### 系统角色定义

```mermaid
graph TB
    subgraph "系统集成架构"
        subgraph "应用层"
            APP1["用户应用"]
            APP2["系统应用"]
            APP3["第三方应用"]
        end
        
        subgraph "中间件层"
            CONFIG["配置管理器"]
            MONITOR["监控服务"]
            LOG["日志服务"]
        end
        
        subgraph "属性系统层"
            PROPAPI["属性API"]
            PROPSERVICE["属性服务"]
            PROPSTORAGE["属性存储"]
        end
        
        subgraph "系统层"
            KERNEL["操作系统内核"]
            FS["文件系统"]
            IPC["进程间通信"]
        end
        
        APP1 --> CONFIG
        APP2 --> PROPAPI
        APP3 --> PROPAPI
        
        CONFIG --> PROPAPI
        MONITOR --> PROPAPI
        LOG --> PROPAPI
        
        PROPAPI --> PROPSERVICE
        PROPSERVICE --> PROPSTORAGE
        
        PROPSERVICE --> KERNEL
        PROPSTORAGE --> FS
        PROPAPI --> IPC
    end
```

### 集成层级

| 层级 | 组件 | 职责 | 集成复杂度 |
|------|------|------|------------|
| **应用层** | 用户程序 | 使用属性API读写配置 | 简单 |
| **服务层** | 系统守护进程 | 提供业务逻辑，使用属性存储状态 | 中等 |
| **中间件层** | 配置管理 | 封装属性操作，提供高级接口 | 中等 |
| **系统层** | 属性服务 | 核心属性管理，系统启动时初始化 | 复杂 |

## ⚡ 快速集成

### 方式1：作为静态库集成

```cmake
# CMakeLists.txt
cmake_minimum_required(VERSION 3.10)
project(MyEmbeddedProject)

# 添加属性系统子目录
add_subdirectory(system_properties)

# 创建您的应用程序
add_executable(my_app main.c)

# 链接属性系统库
target_link_libraries(my_app system_properties)
target_include_directories(my_app PRIVATE system_properties/include)
```

```c
// main.c - 最简集成示例
#include "system_properties.h"
#include <stdio.h>

int main(void) {
    // 初始化属性系统
    if (property_system_init(NULL) < 0) {
        fprintf(stderr, "Failed to initialize property system\n");
        return 1;
    }
    
    // 设置应用配置
    property_set("app.name", "MyEmbeddedApp");
    property_set("app.version", "1.0.0");
    property_set("app.debug_level", "2");
    
    // 读取配置
    char debug_level[32];
    property_get("app.debug_level", debug_level, sizeof(debug_level));
    printf("Debug level: %s\n", debug_level);
    
    // 应用主逻辑
    // ...
    
    return 0;
}
```

### 方式2：作为系统服务集成

```bash
# 作为独立服务运行
./property_service &

# 应用程序连接到服务
./my_app
```

## 🏗️ 架构集成

### 分层架构集成

#### 1. 配置抽象层

```c
// config_manager.h
#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include "system_properties.h"

typedef enum {
    CONFIG_TYPE_STRING,
    CONFIG_TYPE_INT,
    CONFIG_TYPE_BOOL,
    CONFIG_TYPE_FLOAT
} config_type_t;

typedef struct {
    const char* key;
    config_type_t type;
    const char* default_value;
    const char* description;
} config_item_t;

// 配置管理API
int config_manager_init(void);
int config_get_string(const char* key, char* value, size_t len);
int config_get_int(const char* key, int* value);
int config_get_bool(const char* key, bool* value);
int config_get_float(const char* key, float* value);

int config_set_string(const char* key, const char* value);
int config_set_int(const char* key, int value);
int config_set_bool(const char* key, bool value);
int config_set_float(const char* key, float value);

// 配置验证和加载
int config_load_defaults(const config_item_t* items, size_t count);
int config_validate_all(void);

#endif
```

```c
// config_manager.c
#include "config_manager.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int config_manager_init(void) {
    return property_system_init("/var/config/properties");
}

int config_get_int(const char* key, int* value) {
    char str_value[32];
    int len = property_get(key, str_value, sizeof(str_value));
    
    if (len > 0) {
        *value = atoi(str_value);
        return 0;
    }
    
    return -1;
}

int config_set_int(const char* key, int value) {
    char str_value[32];
    snprintf(str_value, sizeof(str_value), "%d", value);
    return property_set(key, str_value);
}

int config_get_bool(const char* key, bool* value) {
    char str_value[8];
    int len = property_get(key, str_value, sizeof(str_value));
    
    if (len > 0) {
        *value = (strcmp(str_value, "true") == 0 || 
                  strcmp(str_value, "1") == 0 ||
                  strcmp(str_value, "yes") == 0);
        return 0;
    }
    
    return -1;
}

// 配置项定义示例
static const config_item_t g_system_config[] = {
    {"system.hostname", CONFIG_TYPE_STRING, "embedded-device", "System hostname"},
    {"system.timezone", CONFIG_TYPE_STRING, "UTC", "System timezone"},
    {"network.enabled", CONFIG_TYPE_BOOL, "true", "Enable networking"},
    {"network.dhcp", CONFIG_TYPE_BOOL, "true", "Use DHCP"},
    {"network.ip", CONFIG_TYPE_STRING, "192.168.1.100", "Static IP address"},
    {"debug.level", CONFIG_TYPE_INT, "1", "Debug level (0-3)"},
    {"performance.cpu_limit", CONFIG_TYPE_FLOAT, "80.0", "CPU usage limit (%)"}
};

int config_load_defaults(const config_item_t* items, size_t count) {
    for (size_t i = 0; i < count; i++) {
        // 检查属性是否已存在
        char existing_value[PROP_VALUE_MAX];
        if (property_get(items[i].key, existing_value, sizeof(existing_value)) == 0) {
            // 属性不存在，设置默认值
            property_set(items[i].key, items[i].default_value);
            printf("设置默认配置: %s = %s\n", items[i].key, items[i].default_value);
        }
    }
    return 0;
}
```

#### 2. 应用程序框架集成

```c
// app_framework.h
#ifndef APP_FRAMEWORK_H
#define APP_FRAMEWORK_H

#include "config_manager.h"
#include <stdbool.h>

typedef struct {
    const char* name;
    const char* version;
    const config_item_t* config_items;
    size_t config_count;
    int (*init_func)(void);
    int (*main_func)(void);
    void (*cleanup_func)(void);
} app_descriptor_t;

// 应用框架API
int app_framework_init(const app_descriptor_t* app_desc);
int app_framework_run(void);
void app_framework_shutdown(void);

// 获取应用信息
const char* app_get_name(void);
const char* app_get_version(void);
const char* app_get_config(const char* key);

#endif
```

```c
// app_framework.c
#include "app_framework.h"
#include <stdio.h>
#include <signal.h>

static const app_descriptor_t* g_current_app = NULL;
static volatile bool g_app_running = false;

static void signal_handler(int sig) {
    printf("接收到信号 %d，正在关闭应用...\n", sig);
    g_app_running = false;
}

int app_framework_init(const app_descriptor_t* app_desc) {
    if (!app_desc) {
        return -1;
    }
    
    g_current_app = app_desc;
    
    // 初始化配置管理器
    if (config_manager_init() < 0) {
        fprintf(stderr, "配置管理器初始化失败\n");
        return -1;
    }
    
    // 加载应用配置默认值
    if (app_desc->config_items && app_desc->config_count > 0) {
        config_load_defaults(app_desc->config_items, app_desc->config_count);
    }
    
    // 设置应用信息
    property_set("app.name", app_desc->name);
    property_set("app.version", app_desc->version);
    property_set("app.status", "initializing");
    
    // 设置信号处理
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    // 调用应用初始化函数
    if (app_desc->init_func && app_desc->init_func() < 0) {
        fprintf(stderr, "应用初始化失败\n");
        return -1;
    }
    
    property_set("app.status", "initialized");
    printf("应用 %s v%s 初始化完成\n", app_desc->name, app_desc->version);
    
    return 0;
}

int app_framework_run(void) {
    if (!g_current_app || !g_current_app->main_func) {
        return -1;
    }
    
    property_set("app.status", "running");
    g_app_running = true;
    
    // 运行应用主函数
    int result = g_current_app->main_func();
    
    property_set("app.status", "stopped");
    return result;
}

void app_framework_shutdown(void) {
    if (g_current_app && g_current_app->cleanup_func) {
        g_current_app->cleanup_func();
    }
    
    property_set("app.status", "shutdown");
    printf("应用框架关闭完成\n");
}
```

## 🚀 启动流程集成

### 系统启动序列

```c
// system_startup.h
#ifndef SYSTEM_STARTUP_H
#define SYSTEM_STARTUP_H

typedef enum {
    STARTUP_PHASE_EARLY,      // 早期初始化
    STARTUP_PHASE_CORE,       // 核心服务
    STARTUP_PHASE_SERVICES,   // 系统服务
    STARTUP_PHASE_APPS,       // 应用程序
    STARTUP_PHASE_COMPLETE    // 启动完成
} startup_phase_t;

typedef struct {
    const char* name;
    startup_phase_t phase;
    int priority;  // 同阶段内的优先级
    int (*init_func)(void);
    int (*start_func)(void);
    void (*stop_func)(void);
} service_descriptor_t;

// 启动管理API
int startup_manager_init(void);
int startup_register_service(const service_descriptor_t* service);
int startup_run_phase(startup_phase_t phase);
int startup_run_all(void);
void startup_shutdown_all(void);

#endif
```

```c
// system_startup.c
#include "system_startup.h"
#include "system_properties.h"
#include <stdio.h>
#include <stdlib.h>

#define MAX_SERVICES 32

static service_descriptor_t* g_services[MAX_SERVICES];
static int g_service_count = 0;

// 属性服务描述符
static int property_service_init(void) {
    printf("初始化属性系统...\n");
    return property_system_init("/var/system/properties");
}

static int property_service_start(void) {
    printf("启动属性服务...\n");
    
    // 设置系统属性
    property_set("system.boot.phase", "property_service");
    property_set("system.uptime", "0");
    property_set("system.status", "booting");
    
    return 0;
}

static void property_service_stop(void) {
    property_set("system.status", "shutdown");
    printf("属性服务已停止\n");
}

static const service_descriptor_t property_service = {
    .name = "property_service",
    .phase = STARTUP_PHASE_EARLY,
    .priority = 1,  // 最高优先级
    .init_func = property_service_init,
    .start_func = property_service_start,
    .stop_func = property_service_stop
};

int startup_manager_init(void) {
    // 注册属性服务（必须首先注册）
    return startup_register_service(&property_service);
}

static int compare_services(const void* a, const void* b) {
    const service_descriptor_t* svc_a = *(const service_descriptor_t**)a;
    const service_descriptor_t* svc_b = *(const service_descriptor_t**)b;
    
    // 先按阶段排序
    if (svc_a->phase != svc_b->phase) {
        return svc_a->phase - svc_b->phase;
    }
    
    // 同阶段按优先级排序
    return svc_a->priority - svc_b->priority;
}

int startup_run_all(void) {
    // 对服务进行排序
    qsort(g_services, g_service_count, sizeof(service_descriptor_t*), compare_services);
    
    startup_phase_t current_phase = STARTUP_PHASE_EARLY;
    
    for (startup_phase_t phase = STARTUP_PHASE_EARLY; phase <= STARTUP_PHASE_COMPLETE; phase++) {
        printf("=== 启动阶段: %d ===\n", phase);
        
        char phase_str[32];
        snprintf(phase_str, sizeof(phase_str), "%d", phase);
        property_set("system.boot.phase", phase_str);
        
        if (startup_run_phase(phase) < 0) {
            fprintf(stderr, "启动阶段 %d 失败\n", phase);
            return -1;
        }
    }
    
    property_set("system.status", "running");
    property_set("system.boot.phase", "complete");
    printf("系统启动完成\n");
    
    return 0;
}
```

### 启动脚本集成

```bash
#!/bin/bash
# system_startup.sh - 系统启动脚本

set -e

echo "=== 嵌入式系统启动 ==="

# 1. 挂载必要的文件系统
echo "挂载文件系统..."
mount -t tmpfs tmpfs /tmp
mount -t tmpfs tmpfs /var/run
mkdir -p /var/config /var/log

# 2. 启动属性服务
echo "启动属性服务..."
./property_service &
PROP_SERVICE_PID=$!

# 等待属性服务就绪
sleep 1

# 3. 设置系统属性
echo "设置系统属性..."
./setprop system.hostname "$(hostname)"
./setprop system.kernel "$(uname -r)"
./setprop system.boot.time "$(date +%s)"

# 4. 启动核心服务
echo "启动核心服务..."
./network_manager &
./log_service &

# 5. 启动应用程序
echo "启动应用程序..."
./main_application &

# 6. 系统就绪
./setprop system.status "ready"
echo "系统启动完成"

# 等待属性服务
wait $PROP_SERVICE_PID
```

## 📱 应用程序集成

### 应用程序模板

```c
// my_application.c
#include "app_framework.h"
#include <stdio.h>
#include <unistd.h>

// 应用配置定义
static const config_item_t app_config[] = {
    {"myapp.update_interval", CONFIG_TYPE_INT, "10", "Update interval in seconds"},
    {"myapp.max_connections", CONFIG_TYPE_INT, "100", "Maximum connections"},
    {"myapp.debug_enabled", CONFIG_TYPE_BOOL, "false", "Enable debug output"},
    {"myapp.data_path", CONFIG_TYPE_STRING, "/var/data", "Data storage path"}
};

// 应用初始化
static int app_init(void) {
    printf("初始化我的应用程序...\n");
    
    // 读取配置
    bool debug_enabled;
    config_get_bool("myapp.debug_enabled", &debug_enabled);
    
    if (debug_enabled) {
        printf("调试模式已启用\n");
        property_set("myapp.debug.enabled", "true");
    }
    
    // 初始化应用资源
    // ...
    
    return 0;
}

// 应用主循环
static int app_main(void) {
    printf("运行我的应用程序...\n");
    
    int update_interval;
    config_get_int("myapp.update_interval", &update_interval);
    
    int iteration = 0;
    while (true) {
        // 更新迭代计数
        char iteration_str[32];
        snprintf(iteration_str, sizeof(iteration_str), "%d", ++iteration);
        property_set("myapp.iteration", iteration_str);
        
        // 执行应用逻辑
        printf("应用迭代 %d\n", iteration);
        
        // 检查应用状态
        char status[32];
        property_get("app.status", status, sizeof(status));
        if (strcmp(status, "running") != 0) {
            printf("应用状态改变: %s\n", status);
            break;
        }
        
        sleep(update_interval);
    }
    
    return 0;
}

// 应用清理
static void app_cleanup(void) {
    printf("清理我的应用程序...\n");
    property_set("myapp.status", "stopped");
}

// 应用描述符
static const app_descriptor_t my_app = {
    .name = "MyApplication",
    .version = "1.0.0",
    .config_items = app_config,
    .config_count = sizeof(app_config) / sizeof(app_config[0]),
    .init_func = app_init,
    .main_func = app_main,
    .cleanup_func = app_cleanup
};

int main(void) {
    // 初始化应用框架
    if (app_framework_init(&my_app) < 0) {
        return 1;
    }
    
    // 运行应用
    int result = app_framework_run();
    
    // 清理
    app_framework_shutdown();
    
    return result;
}
```

### 多应用程序管理

```c
// app_manager.h
#ifndef APP_MANAGER_H
#define APP_MANAGER_H

#include <stdbool.h>

typedef enum {
    APP_STATE_STOPPED,
    APP_STATE_STARTING,
    APP_STATE_RUNNING,
    APP_STATE_STOPPING,
    APP_STATE_ERROR
} app_state_t;

typedef struct {
    char name[32];
    char version[16];
    pid_t pid;
    app_state_t state;
    int restart_count;
    bool auto_restart;
} app_info_t;

// 应用管理API
int app_manager_init(void);
int app_manager_start_app(const char* app_name);
int app_manager_stop_app(const char* app_name);
int app_manager_restart_app(const char* app_name);
int app_manager_get_app_list(app_info_t* apps, int max_count);
app_state_t app_manager_get_app_state(const char* app_name);

#endif
```

## 🔧 系统服务集成

### 网络服务集成

```c
// network_service.c
#include "system_properties.h"
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

static void update_network_properties(void) {
    // 获取网络配置
    bool dhcp_enabled;
    config_get_bool("network.dhcp", &dhcp_enabled);
    
    if (dhcp_enabled) {
        property_set("network.mode", "dhcp");
        // 启动DHCP客户端
        system("dhcpcd eth0 &");
    } else {
        property_set("network.mode", "static");
        
        // 配置静态IP
        char ip[32], netmask[32], gateway[32];
        config_get_string("network.ip", ip, sizeof(ip));
        config_get_string("network.netmask", netmask, sizeof(netmask));
        config_get_string("network.gateway", gateway, sizeof(gateway));
        
        char cmd[256];
        snprintf(cmd, sizeof(cmd), "ifconfig eth0 %s netmask %s", ip, netmask);
        system(cmd);
        
        snprintf(cmd, sizeof(cmd), "route add default gw %s", gateway);
        system(cmd);
        
        property_set("network.ip", ip);
        property_set("network.netmask", netmask);
        property_set("network.gateway", gateway);
    }
}

int network_service_main(void) {
    printf("网络服务启动\n");
    
    // 初始化网络
    update_network_properties();
    
    // 监控网络状态
    while (true) {
        // 检查网络连接状态
        int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
        if (sockfd >= 0) {
            property_set("network.status", "connected");
            close(sockfd);
        } else {
            property_set("network.status", "disconnected");
        }
        
        sleep(30);  // 每30秒检查一次
    }
    
    return 0;
}
```

### 日志服务集成

```c
// log_service.c
#include "system_properties.h"
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <syslog.h>

typedef enum {
    LOG_LEVEL_ERROR = 0,
    LOG_LEVEL_WARN = 1,
    LOG_LEVEL_INFO = 2,
    LOG_LEVEL_DEBUG = 3
} log_level_t;

static void log_property_change(const struct prop_info* pi, const char* name, 
                               const char* value, uint32_t serial, void* cookie) {
    (void)pi;
    (void)cookie;
    
    time_t now = time(NULL);
    struct tm* tm_info = localtime(&now);
    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", tm_info);
    
    printf("[%s] PROP_CHANGE: %s = %s (serial: %u)\n", 
           timestamp, name, value, serial);
    
    // 记录到系统日志
    syslog(LOG_INFO, "Property changed: %s = %s", name, value);
}

int log_service_main(void) {
    printf("日志服务启动\n");
    
    // 打开系统日志
    openlog("embedded_system", LOG_PID, LOG_USER);
    
    // 监控关键属性变化
    const char* monitored_props[] = {
        "system.status",
        "network.status",
        "app.status"
    };
    
    for (int i = 0; i < 3; i++) {
        const struct prop_info* pi = property_find(monitored_props[i]);
        if (pi) {
            property_read_callback(pi, log_property_change, NULL);
        }
    }
    
    // 定期记录系统状态
    while (true) {
        char uptime[32];
        property_get("system.uptime", uptime, sizeof(uptime));
        
        char status[32];
        property_get("system.status", status, sizeof(status));
        
        syslog(LOG_INFO, "System status: %s, uptime: %s", status, uptime);
        
        sleep(300);  // 每5分钟记录一次
    }
    
    closelog();
    return 0;
}
```

## ⚙️ 配置管理

### 配置文件格式

```ini
# system.conf - 系统配置文件
[system]
hostname=embedded-device
timezone=UTC
log_level=info

[network]
enabled=true
dhcp=true
ip=192.168.1.100
netmask=255.255.255.0
gateway=192.168.1.1

[security]
ssh_enabled=false
firewall_enabled=true
default_password_change_required=true

[performance]
cpu_governor=ondemand
max_cpu_freq=1000000
io_scheduler=cfq
```

### 配置加载器

```c
// config_loader.c
#include "config_manager.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define MAX_LINE_LENGTH 256

static int parse_config_line(const char* line, char* section, char* key, char* value) {
    // 跳过空白行和注释
    const char* p = line;
    while (isspace(*p)) p++;
    
    if (*p == '\0' || *p == '#') {
        return 0;  // 空行或注释
    }
    
    // 解析段落 [section]
    if (*p == '[') {
        p++;
        char* end = strchr(p, ']');
        if (end) {
            size_t len = end - p;
            strncpy(section, p, len);
            section[len] = '\0';
            return 1;  // 段落行
        }
    }
    
    // 解析键值对 key=value
    char* eq = strchr(p, '=');
    if (eq) {
        // 提取键名
        size_t key_len = eq - p;
        strncpy(key, p, key_len);
        key[key_len] = '\0';
        
        // 去除键名尾部空白
        char* key_end = key + key_len - 1;
        while (key_end > key && isspace(*key_end)) {
            *key_end-- = '\0';
        }
        
        // 提取值
        const char* val_start = eq + 1;
        while (isspace(*val_start)) val_start++;
        
        strcpy(value, val_start);
        
        // 去除值尾部空白
        char* val_end = value + strlen(value) - 1;
        while (val_end > value && isspace(*val_end)) {
            *val_end-- = '\0';
        }
        
        return 2;  // 键值对行
    }
    
    return -1;  // 无效行
}

int config_load_from_file(const char* filename) {
    FILE* fp = fopen(filename, "r");
    if (!fp) {
        fprintf(stderr, "无法打开配置文件: %s\n", filename);
        return -1;
    }
    
    char line[MAX_LINE_LENGTH];
    char current_section[64] = "";
    char key[64], value[256];
    int line_num = 0;
    
    while (fgets(line, sizeof(line), fp)) {
        line_num++;
        
        // 去除换行符
        char* newline = strchr(line, '\n');
        if (newline) *newline = '\0';
        
        int result = parse_config_line(line, current_section, key, value);
        
        if (result == 1) {
            // 段落行
            printf("进入配置段落: [%s]\n", current_section);
        } else if (result == 2) {
            // 键值对行
            char prop_name[128];
            snprintf(prop_name, sizeof(prop_name), "%s.%s", current_section, key);
            
            if (property_set(prop_name, value) < 0) {
                fprintf(stderr, "设置属性失败: %s = %s (行 %d)\n", 
                       prop_name, value, line_num);
            } else {
                printf("设置配置: %s = %s\n", prop_name, value);
            }
        } else if (result < 0) {
            fprintf(stderr, "配置文件语法错误 (行 %d): %s\n", line_num, line);
        }
    }
    
    fclose(fp);
    return 0;
}

// 配置保存器
int config_save_to_file(const char* filename) {
    FILE* fp = fopen(filename, "w");
    if (!fp) {
        fprintf(stderr, "无法创建配置文件: %s\n", filename);
        return -1;
    }
    
    fprintf(fp, "# 系统配置文件\n");
    fprintf(fp, "# 由系统自动生成，请谨慎手动修改\n\n");
    
    // TODO: 实现属性遍历并按段落组织输出
    // 这需要对属性系统添加遍历功能
    
    fclose(fp);
    return 0;
}
```

## 📊 监控和维护

### 系统监控器

```c
// system_monitor.c
#include "system_properties.h"
#include <stdio.h>
#include <time.h>
#include <sys/sysinfo.h>
#include <unistd.h>

typedef struct {
    float cpu_usage;
    float memory_usage;
    float disk_usage;
    int process_count;
    int connection_count;
} system_stats_t;

static void update_system_stats(void) {
    system_stats_t stats;
    char value_str[32];
    
    // 获取系统信息
    struct sysinfo si;
    sysinfo(&si);
    
    // CPU使用率 (简化计算)
    FILE* fp = fopen("/proc/loadavg", "r");
    if (fp) {
        float load1;
        fscanf(fp, "%f", &load1);
        fclose(fp);
        
        stats.cpu_usage = load1 * 100.0 / sysconf(_SC_NPROCESSORS_ONLN);
        snprintf(value_str, sizeof(value_str), "%.1f", stats.cpu_usage);
        property_set("system.cpu.usage", value_str);
    }
    
    // 内存使用率
    stats.memory_usage = (1.0 - (float)si.freeram / si.totalram) * 100.0;
    snprintf(value_str, sizeof(value_str), "%.1f", stats.memory_usage);
    property_set("system.memory.usage", value_str);
    
    // 磁盘使用率
    system("df / | tail -1 | awk '{print $5}' | sed 's/%//' > /tmp/disk_usage");
    fp = fopen("/tmp/disk_usage", "r");
    if (fp) {
        fscanf(fp, "%f", &stats.disk_usage);
        fclose(fp);
        unlink("/tmp/disk_usage");
        
        snprintf(value_str, sizeof(value_str), "%.1f", stats.disk_usage);
        property_set("system.disk.usage", value_str);
    }
    
    // 进程数量
    system("ps aux | wc -l > /tmp/process_count");
    fp = fopen("/tmp/process_count", "r");
    if (fp) {
        fscanf(fp, "%d", &stats.process_count);
        fclose(fp);
        unlink("/tmp/process_count");
        
        snprintf(value_str, sizeof(value_str), "%d", stats.process_count);
        property_set("system.process.count", value_str);
    }
    
    // 更新时间戳
    time_t now = time(NULL);
    snprintf(value_str, sizeof(value_str), "%ld", now);
    property_set("system.monitor.last_update", value_str);
    
    // 更新运行时间
    snprintf(value_str, sizeof(value_str), "%ld", si.uptime);
    property_set("system.uptime", value_str);
}

int system_monitor_main(void) {
    printf("系统监控器启动\n");
    
    while (true) {
        update_system_stats();
        
        // 检查系统健康状况
        char cpu_usage_str[32];
        property_get("system.cpu.usage", cpu_usage_str, sizeof(cpu_usage_str));
        float cpu_usage = atof(cpu_usage_str);
        
        if (cpu_usage > 90.0) {
            property_set("system.alert.cpu", "high");
            printf("警告: CPU使用率过高 (%.1f%%)\n", cpu_usage);
        } else {
            property_set("system.alert.cpu", "normal");
        }
        
        char memory_usage_str[32];
        property_get("system.memory.usage", memory_usage_str, sizeof(memory_usage_str));
        float memory_usage = atof(memory_usage_str);
        
        if (memory_usage > 85.0) {
            property_set("system.alert.memory", "high");
            printf("警告: 内存使用率过高 (%.1f%%)\n", memory_usage);
        } else {
            property_set("system.alert.memory", "normal");
        }
        
        sleep(10);  // 每10秒更新一次
    }
    
    return 0;
}
```

### Web界面集成

```c
// web_interface.c
#include "system_properties.h"
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>

#define WEB_PORT 8080
#define MAX_REQUEST_SIZE 1024
#define MAX_RESPONSE_SIZE 4096

static void generate_status_page(char* response, size_t max_len) {
    char temp[256];
    
    strcpy(response, "HTTP/1.1 200 OK\r\n"
                    "Content-Type: text/html\r\n"
                    "Connection: close\r\n\r\n"
                    "<html><head><title>系统状态</title></head><body>");
    
    strcat(response, "<h1>嵌入式系统状态</h1>");
    
    // 系统信息
    strcat(response, "<h2>系统信息</h2><table border='1'>");
    
    property_get("system.hostname", temp, sizeof(temp));
    strcat(response, "<tr><td>主机名</td><td>");
    strcat(response, temp);
    strcat(response, "</td></tr>");
    
    property_get("system.uptime", temp, sizeof(temp));
    strcat(response, "<tr><td>运行时间</td><td>");
    strcat(response, temp);
    strcat(response, " 秒</td></tr>");
    
    property_get("system.status", temp, sizeof(temp));
    strcat(response, "<tr><td>系统状态</td><td>");
    strcat(response, temp);
    strcat(response, "</td></tr>");
    
    strcat(response, "</table>");
    
    // 性能信息
    strcat(response, "<h2>性能信息</h2><table border='1'>");
    
    property_get("system.cpu.usage", temp, sizeof(temp));
    strcat(response, "<tr><td>CPU使用率</td><td>");
    strcat(response, temp);
    strcat(response, "%</td></tr>");
    
    property_get("system.memory.usage", temp, sizeof(temp));
    strcat(response, "<tr><td>内存使用率</td><td>");
    strcat(response, temp);
    strcat(response, "%</td></tr>");
    
    property_get("system.disk.usage", temp, sizeof(temp));
    strcat(response, "<tr><td>磁盘使用率</td><td>");
    strcat(response, temp);
    strcat(response, "%</td></tr>");
    
    strcat(response, "</table>");
    
    // 应用信息
    strcat(response, "<h2>应用信息</h2><table border='1'>");
    
    property_get("app.name", temp, sizeof(temp));
    strcat(response, "<tr><td>应用名称</td><td>");
    strcat(response, temp);
    strcat(response, "</td></tr>");
    
    property_get("app.version", temp, sizeof(temp));
    strcat(response, "<tr><td>应用版本</td><td>");
    strcat(response, temp);
    strcat(response, "</td></tr>");
    
    property_get("app.status", temp, sizeof(temp));
    strcat(response, "<tr><td>应用状态</td><td>");
    strcat(response, temp);
    strcat(response, "</td></tr>");
    
    strcat(response, "</table>");
    
    strcat(response, "<p><a href='/'>刷新</a></p>");
    strcat(response, "</body></html>");
}

int web_interface_main(void) {
    int server_fd, client_fd;
    struct sockaddr_in address;
    char request[MAX_REQUEST_SIZE];
    char response[MAX_RESPONSE_SIZE];
    
    // 创建套接字
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket failed");
        return -1;
    }
    
    // 设置地址重用
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    // 绑定地址
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(WEB_PORT);
    
    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        perror("bind failed");
        close(server_fd);
        return -1;
    }
    
    // 监听连接
    if (listen(server_fd, 3) < 0) {
        perror("listen failed");
        close(server_fd);
        return -1;
    }
    
    property_set("web.interface.port", "8080");
    property_set("web.interface.status", "running");
    
    printf("Web界面启动，端口: %d\n", WEB_PORT);
    
    while (true) {
        socklen_t addr_len = sizeof(address);
        client_fd = accept(server_fd, (struct sockaddr*)&address, &addr_len);
        
        if (client_fd >= 0) {
            // 读取请求
            ssize_t bytes_read = recv(client_fd, request, sizeof(request) - 1, 0);
            if (bytes_read > 0) {
                request[bytes_read] = '\0';
                
                // 生成响应
                generate_status_page(response, sizeof(response));
                
                // 发送响应
                send(client_fd, response, strlen(response), 0);
            }
            
            close(client_fd);
        }
    }
    
    close(server_fd);
    return 0;
}
```

## 🎯 最佳实践

### 1. 属性命名规范

```c
// 推荐的属性命名模式
"system.hostname"           // 系统级属性
"network.interface.eth0.ip" // 分层级属性
"app.myapp.config.timeout"  // 应用特定属性
"service.logger.level"      // 服务配置
"hardware.cpu.temperature"  // 硬件状态
"user.preferences.theme"    // 用户设置

// 避免的命名模式
"SystemHostname"            // 大写字母
"network_eth0_ip"          // 下划线分隔
"app-config-timeout"       // 连字符分隔
"temp"                     // 过于简短
"very.long.and.complex.property.name.that.is.hard.to.read" // 过长
```

### 2. 错误处理策略

```c
// 良好的错误处理示例
int safe_property_get_int(const char* key, int* value, int default_value) {
    char str_value[32];
    
    if (!key || !value) {
        *value = default_value;
        return -1;
    }
    
    int len = property_get(key, str_value, sizeof(str_value));
    if (len <= 0) {
        // 属性不存在，使用默认值
        *value = default_value;
        
        // 记录日志但不视为错误
        printf("属性 %s 不存在，使用默认值 %d\n", key, default_value);
        return 0;
    }
    
    char* endptr;
    long parsed_value = strtol(str_value, &endptr, 10);
    
    if (*endptr != '\0' || parsed_value < INT_MIN || parsed_value > INT_MAX) {
        // 解析失败，使用默认值
        *value = default_value;
        fprintf(stderr, "属性 %s 值 '%s' 解析失败，使用默认值 %d\n", 
               key, str_value, default_value);
        return -1;
    }
    
    *value = (int)parsed_value;
    return 0;
}
```

### 3. 性能优化技巧

```c
// 缓存经常访问的属性
static struct {
    const struct prop_info* pi;
    uint32_t last_serial;
    int cached_value;
} g_debug_level_cache = {NULL, 0, 1};

int get_debug_level_cached(void) {
    if (!g_debug_level_cache.pi) {
        g_debug_level_cache.pi = property_find("system.debug.level");
        if (!g_debug_level_cache.pi) {
            return 1;  // 默认值
        }
    }
    
    uint32_t current_serial = property_serial(g_debug_level_cache.pi);
    if (current_serial != g_debug_level_cache.last_serial) {
        // 属性已更新，重新读取
        char value_str[16];
        property_get("system.debug.level", value_str, sizeof(value_str));
        g_debug_level_cache.cached_value = atoi(value_str);
        g_debug_level_cache.last_serial = current_serial;
    }
    
    return g_debug_level_cache.cached_value;
}

// 批量属性设置
int set_network_config(const char* ip, const char* netmask, const char* gateway) {
    // 一次性设置多个相关属性
    int result = 0;
    
    result |= property_set("network.ip", ip);
    result |= property_set("network.netmask", netmask);
    result |= property_set("network.gateway", gateway);
    
    if (result == 0) {
        property_set("network.config.updated", "true");
    }
    
    return result;
}
```

### 4. 安全考虑

```c
// 敏感属性保护
static bool is_sensitive_property(const char* name) {
    const char* sensitive_prefixes[] = {
        "security.password",
        "security.key",
        "security.token",
        "user.password",
        "wifi.password"
    };
    
    for (int i = 0; i < 5; i++) {
        if (strncmp(name, sensitive_prefixes[i], strlen(sensitive_prefixes[i])) == 0) {
            return true;
        }
    }
    
    return false;
}

int secure_property_set(const char* name, const char* value) {
    if (is_sensitive_property(name)) {
        // 对敏感属性进行额外处理
        printf("设置敏感属性: %s = [HIDDEN]\n", name);
        
        // 可以在这里添加加密逻辑
        // char encrypted_value[256];
        // encrypt_value(value, encrypted_value, sizeof(encrypted_value));
        // return property_set(name, encrypted_value);
    } else {
        printf("设置属性: %s = %s\n", name, value);
    }
    
    return property_set(name, value);
}
```

---

**集成完成检查清单**：

- [ ] 属性系统正确初始化
- [ ] 应用程序能够读写属性
- [ ] 配置文件正确加载
- [ ] 系统服务集成正常
- [ ] 监控功能运行正常
- [ ] 错误处理机制完善
- [ ] 性能满足要求
- [ ] 安全措施到位
- [ ] 文档和注释完整

集成完成后，您的嵌入式系统将拥有强大、灵活的配置和状态管理能力！