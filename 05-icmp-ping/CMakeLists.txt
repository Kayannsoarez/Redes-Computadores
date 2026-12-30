add_executable(icmp_ping ping.cpp)
target_link_libraries(icmp_ping PRIVATE net)
set_target_properties(icmp_ping PROPERTIES OUTPUT_NAME ping)
