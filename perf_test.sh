#!/bin/sh

killall property_service
rm /tmp/properties
rm /tmp/property_service

rm property_service
rm test_perf_1000
rm getprop
rm setprop
rm proplist

curl http://192.168.10.128/install-cross/property_service -o property_service
curl http://192.168.10.128/install-cross/test_perf_1000 -o test_perf_1000
curl http://192.168.10.128/install-cross/getprop -o getprop
curl http://192.168.10.128/install-cross/setprop -o setprop
curl http://192.168.10.128/install-cross/proplist -o proplist

chmod +x *

./property_service &

./test_perf_1000


