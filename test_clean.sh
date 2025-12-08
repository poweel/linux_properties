#!/bin/bash

# Clean test script - no debug output

echo "=== 清理和重新编译 ==="
killall property_service 2>/dev/null || true
rm -f /tmp/properties /tmp/property_service /tmp/*demo* 2>/dev/null
make -C build clean > /dev/null && make -C build

if [ $? -ne 0 ]; then
    echo "编译失败！"
    exit 1
fi

echo "=== 启动属性服务 ==="
./build/property_service &
PROP_PID=$!
sleep 1

echo "=== 测试属性操作 ==="
./build/tools/setprop test.device.name "embedded-system"
./build/tools/setprop test.app.version "2.0.0"  
./build/tools/setprop network.status "connected"
./build/tools/setprop system.ready "true"

echo ""
echo "=== 获取属性 ==="
./build/tools/getprop test.device.name
./build/tools/getprop test.app.version
./build/tools/getprop network.status
./build/tools/getprop system.ready

echo ""
echo "=== 所有属性列表 ==="
./build/tools/proplist

echo ""
echo "=== 测试完成 ==="
echo "属性服务运行中，PID: $PROP_PID"
echo "要停止服务: kill $PROP_PID"
