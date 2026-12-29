#include "socket_tcp.hpp"

#include <cerrno>
#include <sys/socket.h>

using namespace std;

Socket listen_tcp(uint16_t port){
  Socket server = open_socket(SOCK_STREAM);

  // Depois de fechar, a porta fica um tempo presa em TIME_WAIT. Sem esta opção,
  // reiniciar o servidor logo em seguida daria "Address already in use"
  int enable = 1;
  if(setsockopt(server.fd(), SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable))==-1){
    throw_error("setsockopt");
  }

  bind_port(server, port);
  if(::listen(server.fd(), SOMAXCONN)==-1){
    throw_error("listen");
  }
  return server;
}

Socket accept_tcp(const Socket& server, Address& address){
  sockaddr_in peer{};
  int fd;

  // Um sinal pode interromper a espera (EINTR), e o cliente pode desistir antes
  // de ser atendido (ECONNABORTED). Nenhum dos dois é motivo para o servidor parar
  do{
    socklen_t size = sizeof(peer);
    fd = ::accept(server.fd(), reinterpret_cast<sockaddr*>(&peer), &size);
  }while(fd==-1 && (errno==EINTR || errno==ECONNABORTED));

  if(fd==-1){
    throw_error("accept");
  }
  address = from_system(peer);
  return Socket(fd);
}

Socket connect_tcp(const Address& address){
  Socket client = open_socket(SOCK_STREAM);
  sockaddr_in server = to_system(address);
  if(::connect(client.fd(), reinterpret_cast<sockaddr*>(&server), sizeof(server))==-1){
    throw_error("connect");
  }
  return client;
}

void send_all(const Socket& socket, span<const uint8_t> data){
  while(!data.empty()){
    // MSG_NOSIGNAL: se o outro lado caiu, devolve erro em vez de matar o programa
    ssize_t sent = ::send(socket.fd(), data.data(), data.size(), MSG_NOSIGNAL);
    if(sent==-1){
      if(errno==EINTR){
        continue;
      }
      throw_error("send");
    }
    data = data.subspan(static_cast<size_t>(sent));
  }
}

bool receive_all(const Socket& socket, span<uint8_t> buffer){
  while(!buffer.empty()){
    ssize_t received = ::recv(socket.fd(), buffer.data(), buffer.size(), 0);
    if(received==0){
      return false;
    }
    if(received==-1){
      if(errno==EINTR){
        continue;
      }
      // Com prazo de espera, o fim dele chega como EAGAIN
      if(errno==EAGAIN || errno==EWOULDBLOCK){
        errno = ETIMEDOUT;
      }
      throw_error("recv");
    }
    buffer = buffer.subspan(static_cast<size_t>(received));
  }
  return true;
}
