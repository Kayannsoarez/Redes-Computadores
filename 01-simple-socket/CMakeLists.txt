add_library(simple_socket STATIC message.cpp)
target_link_libraries(simple_socket PUBLIC net)

# Os outros labs também têm server e client, então o nome do alvo leva o do lab
add_executable(simple_socket_server server.cpp)
target_link_libraries(simple_socket_server PRIVATE simple_socket)
set_target_properties(simple_socket_server PROPERTIES OUTPUT_NAME server)

add_executable(simple_socket_client client.cpp)
target_link_libraries(simple_socket_client PRIVATE simple_socket)
set_target_properties(simple_socket_client PROPERTIES OUTPUT_NAME client)
