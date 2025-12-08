#!/bin/bash

# Clean and test script for property system

echo "=== 清理旧文件 ==="
# 杀死旧的属性服务进程
killall property_service 2>/dev/null || true
sleep 1

# 删除旧的属性文件
rm -f /tmp/properties /tmp/property_service /tmp/demo_property_service /tmp/property_service_demo

# 确保清理完毕
ls -la /tmp/ | grep prop || echo "清理完成"

echo "=== 重新编译 ==="
cd "$(dirname "$0")"
make -C build clean
make -C build

if [ $? -ne 0 ]; then
    echo "编译失败！"
    exit 1
fi

echo "=== 启动属性服务 ==="
./build/property_service &
PROP_PID=$!

# 等待服务启动
sleep 2

echo "=== 测试基本属性操作 ==="
echo "1. 设置第一个属性..."
./build/tools/setprop tr104.first "hello"

echo "2. 设置第二个属性..."  
./build/tools/setprop tr181.second "world"

echo "3. 设置ro属性..."
./build/tools/setprop ro.device.name "embedded-device"

echo "4. 获取属性..."
./build/tools/getprop test.first
./build/tools/getprop test.second
./build/tools/getprop ro.device.name

echo "5. 列出所有属性..."
./build/tools/proplist

echo "=== 测试完成 ==="
echo "属性服务PID: $PROP_PID"
echo "要停止服务，运行: kill $PROP_PID"
