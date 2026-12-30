add_library(net STATIC socket.cpp socket_tcp.cpp socket_udp.cpp socket_icmp.cpp)

# Os labs escrevem só #include "socket_tcp.hpp", sem o caminho
target_include_directories(net PUBLIC .)
