cmake_minimum_required(VERSION 3.22)
project(RedesComputadores LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wpedantic)

add_subdirectory(libs/net)
add_subdirectory(01-simple-socket)
add_subdirectory(03-udp-pinger)
add_subdirectory(05-icmp-ping)
add_subdirectory(06-traceroute)
add_subdirectory(07-reliable-transport)
