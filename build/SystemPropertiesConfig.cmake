# SystemPropertiesConfig.cmake.in
# CMake configuration file for the Embedded Property System


####### Expanded from @PACKAGE_INIT@ by configure_package_config_file() #######
####### Any changes to this file will be overwritten by the next CMake run ####
####### The input file was Config.cmake.in                            ########

get_filename_component(PACKAGE_PREFIX_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../" ABSOLUTE)

macro(set_and_check _var _file)
  set(${_var} "${_file}")
  if(NOT EXISTS "${_file}")
    message(FATAL_ERROR "File or directory ${_file} referenced by variable ${_var} does not exist !")
  endif()
endmacro()

macro(check_required_components _NAME)
  foreach(comp ${${_NAME}_FIND_COMPONENTS})
    if(NOT ${_NAME}_${comp}_FOUND)
      if(${_NAME}_FIND_REQUIRED_${comp})
        set(${_NAME}_FOUND FALSE)
      endif()
    endif()
  endforeach()
endmacro()

####################################################################################

# Set the version
set(SystemProperties_VERSION 1.0.0)

# Find package dependencies
include(CMakeFindDependencyMacro)
find_dependency(Threads)

# Include the targets file
include("${CMAKE_CURRENT_LIST_DIR}/SystemPropertiesTargets.cmake")

# Set the include directories
set(SystemProperties_INCLUDE_DIRS "/include")

# Set the library
set(SystemProperties_LIBRARIES SystemProperties::system_properties)

# Provide legacy variables for backwards compatibility
set(SYSTEM_PROPERTIES_FOUND TRUE)
set(SYSTEM_PROPERTIES_INCLUDE_DIRS ${SystemProperties_INCLUDE_DIRS})
set(SYSTEM_PROPERTIES_LIBRARIES ${SystemProperties_LIBRARIES})

# Create imported targets if they don't exist
if(NOT TARGET SystemProperties::system_properties)
    add_library(SystemProperties::system_properties UNKNOWN IMPORTED)
    set_target_properties(SystemProperties::system_properties PROPERTIES
        IMPORTED_LOCATION "/lib/libsystem_properties.a"
        INTERFACE_INCLUDE_DIRECTORIES "${SystemProperties_INCLUDE_DIRS}"
        INTERFACE_LINK_LIBRARIES "Threads::Threads"
    )
endif()

check_required_components(SystemProperties)
