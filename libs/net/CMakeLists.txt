add_library(net STATIC socket.cpp socket_tcp.cpp socket_udp.cpp)

# Os labs escrevem só #include "socket_tcp.hpp" ou "socket_udp.hpp"
target_include_directories(net PUBLIC .)
