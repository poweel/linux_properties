# Tools CMakeLists.txt

# getprop tool
add_executable(getprop getprop.c)
target_link_libraries(getprop system_properties)

# setprop tool  
add_executable(setprop setprop.c)
target_link_libraries(setprop system_properties)

# proplist tool
add_executable(proplist proplist.c)
target_link_libraries(proplist system_properties)

# Install tools
install(TARGETS getprop setprop proplist
        RUNTIME DESTINATION bin)