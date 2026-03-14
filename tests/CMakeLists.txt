# Tests CMakeLists.txt

# Basic functionality tests
add_executable(test_basic test_basic.c)
target_link_libraries(test_basic system_properties)
add_test(NAME BasicPropertyOperations COMMAND test_basic)

# Property area tests
add_executable(test_prop_area test_prop_area.c)
target_link_libraries(test_prop_area system_properties)
add_test(NAME PropertyAreaManagement COMMAND test_prop_area)

# Concurrency tests
add_executable(test_concurrency test_concurrency.c)
target_link_libraries(test_concurrency system_properties pthread)
add_test(NAME ConcurrencyAndSafety COMMAND test_concurrency)

# Service tests
add_executable(test_service test_service.c)
target_link_libraries(test_service system_properties)
add_test(NAME PropertyService COMMAND test_service)

# Performance 1000 tests
add_executable(test_perf_1000 test_perf_1000.c)
target_link_libraries(test_perf_1000 system_properties)
add_test(NAME Performance1000 COMMAND test_perf_1000)

# Channel tests
add_executable(test_channel test_channel.c)
target_link_libraries(test_channel system_properties pthread)
add_test(NAME ChannelCommunication COMMAND test_channel)