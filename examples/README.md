# 属性系统使用示例

本目录包含了嵌入式属性系统的各种使用示例。

## 📁 示例列表

| 示例文件 | 描述 | 用途 |
|----------|------|------|
| `basic_example.c` | 基础API使用 | 学习基本的属性读写操作 |
| `service_example_simple.c` | 简单客户端示例 | 连接到运行中的属性服务 |
| `watcher_example.c` | 属性监控示例 | 监控属性变化和通知 |
| `service_example.c` | 复杂服务示例 | 完整的客户端-服务器演示 (可能有链接问题) |

## 🚀 编译示例

```bash
# 编译所有示例
cd build
make

# 编译后的示例位于：
ls examples/
# basic_example  service_example_simple  watcher_example
```

## 📖 使用说明

### 1. 基础示例 (basic_example)

最简单的使用方式，演示基本的属性操作：

```bash
# 直接运行
./examples/basic_example
```

这个示例会：
- 初始化属性系统
- 设置多个属性
- 读取属性值
- 演示属性查找和回调

### 2. 简单服务客户端 (service_example_simple)

演示如何连接到运行中的属性服务：

```bash
# 第一步：启动属性服务
./property_service &

# 第二步：运行客户端示例
./examples/service_example_simple
```

这个示例会：
- 连接到属性服务
- 通过服务设置属性
- 读取属性值
- 定期更新属性

### 3. 属性监控示例 (watcher_example)

演示如何监控属性变化：

```bash
# 在一个终端启动服务
./property_service &

# 在另一个终端运行监控器
./examples/watcher_example
```

这个示例会：
- 监控特定属性的变化
- 显示属性变化通知
- 演示异步属性监控

## 🔧 故障排除

### 连接失败

如果示例报告无法连接到属性服务：

```bash
# 检查服务是否运行
ps aux | grep property_service

# 手动启动服务
./property_service &

# 检查套接字文件
ls -la /tmp/property_service
```

### 权限问题

如果遇到权限错误：

```bash
# 确保有写入临时目录的权限
ls -la /tmp/

# 或者指定其他路径
./property_service /home/user/my_properties &
```

### 编译错误

如果示例编译失败：

```bash
# 确保核心库已正确编译
make system_properties

# 检查链接库
ldd examples/basic_example
```

## 📝 自定义示例

您可以基于这些示例创建自己的应用程序：

```c
#include "system_properties.h"

int main() {
    // 初始化
    if (property_system_init(NULL) < 0) {
        return 1;
    }
    
    // 设置应用配置
    property_set("myapp.config.debug", "true");
    property_set("myapp.version", "1.0");
    
    // 读取配置
    char debug[32];
    property_get("myapp.config.debug", debug, sizeof(debug));
    
    // 使用配置
    if (strcmp(debug, "true") == 0) {
        printf("Debug mode enabled\n");
    }
    
    return 0;
}
```

## 🎯 实际部署建议

在实际的嵌入式系统中：

1. **系统启动时启动属性服务**：
   ```bash
   # 在init脚本或systemd中
   /usr/bin/property_service /var/system/properties &
   ```

2. **应用程序连接到服务**：
   ```c
   // 应用程序中
   property_system_init(NULL);  // 使用默认路径
   ```

3. **使用配置文件初始化属性**：
   ```bash
   # 从配置文件加载初始属性
   ./load_config /etc/system.conf
   ```

4. **监控和调试**：
   ```bash
   # 查看所有属性
   ./proplist
   
   # 设置属性
   ./setprop system.debug_level 2
   
   # 获取属性
   ./getprop system.hostname
   ```

有关更多集成信息，请参考 [INTEGRATION_GUIDE.md](../docs/INTEGRATION_GUIDE.md)。
