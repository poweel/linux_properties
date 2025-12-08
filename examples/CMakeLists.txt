# Examples CMakeLists.txt

# Basic usage example
add_executable(basic_example basic_example.c)
target_link_libraries(basic_example system_properties)

# Property service example (complex - may have linking issues)
# add_executable(service_example service_example.c)
# target_link_libraries(service_example system_properties)

# Simple property service client example
add_executable(service_example_simple service_example_simple.c)
target_link_libraries(service_example_simple system_properties)

# Property watcher example
add_executable(watcher_example watcher_example.c)
target_link_libraries(watcher_example system_properties)

# Install examples (optional)
if(INSTALL_EXAMPLES)
    install(TARGETS basic_example service_example_simple watcher_example
            RUNTIME DESTINATION share/system_properties/examples)
endif()