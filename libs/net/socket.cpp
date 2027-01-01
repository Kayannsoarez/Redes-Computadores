#include "socket.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <charconv>
#include <netdb.h>
#include <stdexcept>
#include <sys/socket.h>
#include <sys/time.h>
#include <system_error>
#include <unistd.h>
#include <utility>

using namespace std;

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

void throw_error(const char* action){
  throw system_error(errno, generic_category(), action);
}

Address resolve(const string& host, uint16_t port){
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM; // evita o mesmo endereço repetido por tipo

  addrinfo* result = nullptr;
  int status = getaddrinfo(host.c_str(), nullptr, &hints, &result);
  if(status!=0){
    throw runtime_error(host + ": " + gai_strerror(status));
  }
  Address address = from_system(*reinterpret_cast<sockaddr_in*>(result->ai_addr));
  freeaddrinfo(result);

  address.port = port;
  return address;
}

optional<string> find_name(const Address& address){
  sockaddr_in system = to_system(address);
  char name[NI_MAXHOST];
  int status = getnameinfo(reinterpret_cast<sockaddr*>(&system), sizeof(system), name, sizeof(name), nullptr, 0, NI_NAMEREQD);
  // Alguns servidores de DNS respondem com o próprio IP no lugar do nome
  if(status!=0 || address.ip==name){
    return nullopt;
  }
  return name;
}

string to_text(const Address& address){
  return address.ip + ":" + to_string(address.port);
}

sockaddr_in to_system(const Address& address){
  sockaddr_in system{};
  system.sin_family = AF_INET;
  system.sin_port = htons(address.port);
  if(inet_pton(AF_INET, address.ip.c_str(), &system.sin_addr)!=1){
    throw runtime_error("IP inválido: " + address.ip);
  }
  return system;
}

Address from_system(const sockaddr_in& address){
  char ip[INET_ADDRSTRLEN];
  inet_ntop(AF_INET, &address.sin_addr, ip, sizeof(ip));
  return Address{ip, ntohs(address.sin_port)};
}

Socket open_socket(int type, int protocol){
  Socket socket(::socket(AF_INET, type, protocol));
  if(socket.fd()==-1){
    throw_error("socket");
  }
  return socket;
}

void bind_port(const Socket& socket, uint16_t port){
  sockaddr_in address = to_system(Address{"0.0.0.0", port});
  if(::bind(socket.fd(), reinterpret_cast<sockaddr*>(&address), sizeof(address))==-1){
    throw_error("bind");
  }
}

void set_receive_timeout(const Socket& socket, chrono::microseconds timeout){
  // Para o sistema, zero quer dizer esperar para sempre
  timeout = max(timeout, chrono::microseconds(1));

  timeval value{};
  value.tv_sec = timeout.count()/1000000;
  value.tv_usec = timeout.count()%1000000;
  if(setsockopt(socket.fd(), SOL_SOCKET, SO_RCVTIMEO, &value, sizeof(value))==-1){
    throw_error("setsockopt");
  }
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

uint16_t read_u16(span<const uint8_t> data, size_t position){
  return static_cast<uint16_t>(data[position]<<8 | data[position+1]);
}

void write_u16(span<uint8_t> data, size_t position, uint16_t value){
  data[position] = static_cast<uint8_t>(value>>8);
  data[position+1] = static_cast<uint8_t>(value);
}

/* Soma os dados em pedaços de 16 bits, traz de volta para o começo o que passou
   de 16 bits e inverte o resultado. Quem recebe soma tudo de novo, agora com o
   checksum junto: se nada mudou no caminho, a soma dá só bits 1, e invertida, 0.
*/
uint16_t checksum(span<const uint8_t> data){
  uint32_t sum = 0;
  for(size_t i=0;i+1<data.size();i+=2){
    sum += read_u16(data, i);
  }
  if(data.size()%2==1){
    sum += static_cast<uint32_t>(data.back()<<8); // completa o último par com zero
  }
  while(sum>>16){
    sum = (sum&0xFFFF)+(sum>>16);
  }
  return static_cast<uint16_t>(~sum);
}

optional<int> parse_int(string_view text){
  int value = 0;
  const char* last = text.data()+text.size();
  auto [end, error] = from_chars(text.data(), last, value);
  if(error!=errc() || end!=last){
    return nullopt;
  }
  return value;
}

optional<uint16_t> parse_port(string_view text, int minimum){
  optional<int> port = parse_int(text);
  if(!port || *port<minimum || *port>65535){
    return nullopt;
  }
  return static_cast<uint16_t>(*port);
}
