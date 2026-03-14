cmake_minimum_required(VERSION 3.1)
project(embedded_property_system VERSION 1.0.0 LANGUAGES C)

# Set C standard (compatible with CMake 3.1+)
if(CMAKE_VERSION VERSION_GREATER "3.0.99")
    set(CMAKE_C_STANDARD 11)
    set(CMAKE_C_STANDARD_REQUIRED ON)
else()
    # For older CMake versions, manually add C11 flag
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=c11")
endif()

# Compiler flags
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra -O2")
set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} -g -DDEBUG")
set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -DNDEBUG")

# Suppress some common warnings for embedded systems
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-unused-parameter")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-unused-function")

# Include directories
include_directories(include)
include_directories(src)

# Source files
set(CORE_SOURCES
    src/prop_area.c
    src/system_properties.c
    src/channel.c
)

set(SERVICE_SOURCES
    src/property_service.c
)

# Core library
add_library(system_properties STATIC ${CORE_SOURCES})
target_include_directories(system_properties PUBLIC include)
target_link_libraries(system_properties pthread)

# Property service daemon
add_executable(property_service ${SERVICE_SOURCES})
target_link_libraries(property_service system_properties pthread)

# Tools
add_subdirectory(tools)

# Examples
add_subdirectory(examples)

# Tests
if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

# Install targets
install(TARGETS system_properties property_service
        LIBRARY DESTINATION lib
        ARCHIVE DESTINATION lib
        RUNTIME DESTINATION bin)

install(FILES include/system_properties.h
        DESTINATION include)

# Package configuration
include(CMakePackageConfigHelpers)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Config.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/SystemPropertiesConfig.cmake"
    INSTALL_DESTINATION lib/cmake/SystemProperties
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/SystemPropertiesConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/SystemPropertiesConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/SystemPropertiesConfigVersion.cmake"
    DESTINATION lib/cmake/SystemProperties
)

# CPack configuration
set(CPACK_PACKAGE_NAME "embedded-property-system")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Lightweight property system for embedded systems")
set(CPACK_PACKAGE_VENDOR "Embedded Systems")
set(CPACK_PACKAGE_DESCRIPTION_FILE "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")

include(CPack)