#include "socket_udp.hpp"

#include <sys/socket.h>

using namespace std;

Socket open_udp(){
  return open_socket(SOCK_DGRAM);
}

Socket open_udp(uint16_t port){
  Socket socket = open_socket(SOCK_DGRAM);
  bind_port(socket, port);
  return socket;
}
