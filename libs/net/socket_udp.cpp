#include "socket_udp.hpp"

#include <cerrno>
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

void send_packet(const Socket& socket, const Address& to, span<const uint8_t> data){
  sockaddr_in address = to_system(to);
  ssize_t sent;
  do{
    sent = ::sendto(socket.fd(), data.data(), data.size(), 0, reinterpret_cast<sockaddr*>(&address), sizeof(address));
  }while(sent==-1 && errno==EINTR);

  if(sent==-1){
    throw_error("sendto");
  }
}

optional<size_t> receive_packet(const Socket& socket, span<uint8_t> buffer, Address& from){
  sockaddr_in address{};
  ssize_t received;
  do{
    socklen_t size = sizeof(address);
    received = ::recvfrom(socket.fd(), buffer.data(), buffer.size(), 0, reinterpret_cast<sockaddr*>(&address), &size);
  }while(received==-1 && errno==EINTR);

  if(received==-1){
    // Com prazo de espera, o fim dele chega como EAGAIN
    if(errno==EAGAIN || errno==EWOULDBLOCK){
      return nullopt;
    }
    throw_error("recvfrom");
  }
  from = from_system(address);
  return static_cast<size_t>(received);
}
