#include "socket.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <netdb.h>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <sys/time.h>
#include <system_error>
#include <unistd.h>
#include <utility>

using namespace std;

namespace{

// Transforma o errno da última chamada em exceção
[[noreturn]] void throw_error(const char* action){
  throw system_error(errno, generic_category(), action);
}

}

Socket::Socket(int fd) : fd_(fd){}

Socket::~Socket(){
  close();
}

Socket::Socket(Socket&& other) noexcept : fd_(exchange(other.fd_, -1)){}

Socket& Socket::operator=(Socket&& other) noexcept{
  if(this!=&other){
    close();
    fd_ = exchange(other.fd_, -1);
  }
  return *this;
}

int Socket::fd() const{
  return fd_;
}

void Socket::close(){
  if(fd_!=-1){
    ::close(fd_);
    fd_ = -1;
  }
}

Socket listen_on(uint16_t port){
  int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  if(fd==-1){
    throw_error("socket");
  }
  Socket server(fd);

  // Depois de fechar, a porta fica um tempo presa em TIME_WAIT. Sem esta opção,
  // reiniciar o servidor logo em seguida daria "Address already in use"
  int enable = 1;
  if(setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable))==-1){
    throw_error("setsockopt");
  }

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  address.sin_port = htons(port);

  if(::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address))==-1){
    throw_error("bind");
  }
  if(::listen(fd, SOMAXCONN)==-1){
    throw_error("listen");
  }
  return server;
}

Socket accept_client(const Socket& server, string& address){
  sockaddr_in peer{};
  socklen_t size = sizeof(peer);
  int fd;

  // Um sinal pode interromper a espera (EINTR), e o cliente pode desistir antes
  // de ser atendido (ECONNABORTED). Nenhum dos dois é motivo para o servidor parar
  do{
    size = sizeof(peer);
    fd = ::accept(server.fd(), reinterpret_cast<sockaddr*>(&peer), &size);
  }while(fd==-1 && (errno==EINTR || errno==ECONNABORTED));

  if(fd==-1){
    throw_error("accept");
  }
  Socket client(fd);

  char ip[INET_ADDRSTRLEN];
  inet_ntop(AF_INET, &peer.sin_addr, ip, sizeof(ip));
  address = string(ip) + ":" + to_string(ntohs(peer.sin_port));
  return client;
}

Socket connect_to(const string& host, uint16_t port){
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;

  // Aceita tanto "127.0.0.1" quanto "localhost"
  addrinfo* result = nullptr;
  int status = getaddrinfo(host.c_str(), to_string(port).c_str(), &hints, &result);
  if(status!=0){
    throw runtime_error(host + ": " + gai_strerror(status));
  }

  // Um nome pode ter vários endereços: fica com o primeiro que responder
  Socket client(-1);
  int error = 0;
  for(addrinfo* item=result;item!=nullptr;item=item->ai_next){
    Socket candidate(::socket(item->ai_family, item->ai_socktype, item->ai_protocol));
    if(candidate.fd()!=-1 && ::connect(candidate.fd(), item->ai_addr, item->ai_addrlen)==0){
      client = move(candidate);
      break;
    }
    error = errno;
  }
  freeaddrinfo(result);

  if(client.fd()==-1){
    errno = error;
    throw_error("connect");
  }
  return client;
}

void set_receive_timeout(const Socket& socket, chrono::milliseconds timeout){
  timeval value{};
  value.tv_sec = timeout.count()/1000;
  value.tv_usec = timeout.count()%1000*1000;
  if(setsockopt(socket.fd(), SOL_SOCKET, SO_RCVTIMEO, &value, sizeof(value))==-1){
    throw_error("setsockopt");
  }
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
    data = data.subspan(sent);
  }
}

bool receive_exactly(const Socket& socket, span<uint8_t> buffer){
  while(!buffer.empty()){
    ssize_t received = ::recv(socket.fd(), buffer.data(), buffer.size(), 0);
    if(received==0){
      return false;
    }
    if(received==-1){
      if(errno==EINTR){
        continue;
      }
      // Com SO_RCVTIMEO, o fim do prazo chega como EAGAIN
      if(errno==EAGAIN || errno==EWOULDBLOCK){
        errno = ETIMEDOUT;
      }
      throw_error("recv");
    }
    buffer = buffer.subspan(received);
  }
  return true;
}
