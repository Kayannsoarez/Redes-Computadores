#include "socket_icmp.hpp"

#include <stdexcept>
#include <sys/socket.h>
#include <system_error>

using namespace std;

// Cabeçalho do echo: tipo (1), código (1), checksum (2), id (2), sequência (2)
constexpr size_t ICMP_HEADER = 8;
constexpr size_t IP_HEADER = 20; // o menor possível; com opções, chega a 60

static uint16_t read_u16(span<const uint8_t> data, size_t position){
  return static_cast<uint16_t>(data[position]<<8 | data[position+1]);
}

static void write_u16(span<uint8_t> data, size_t position, uint16_t value){
  data[position] = static_cast<uint8_t>(value>>8);
  data[position+1] = static_cast<uint8_t>(value);
}

// Tira o cabeçalho IP. Devolve vazio se não for um pacote IPv4 com ICMP dentro
static span<const uint8_t> skip_ip(span<const uint8_t> packet){
  if(packet.size()<IP_HEADER || packet[0]>>4!=4 || packet[9]!=IPPROTO_ICMP){
    return {};
  }
  // O tamanho do cabeçalho IP vem em palavras de 4 bytes
  size_t size = static_cast<size_t>(packet[0]&0x0F)*4;
  if(size<IP_HEADER || packet.size()<size+ICMP_HEADER){
    return {};
  }
  return packet.subspan(size);
}

Socket open_icmp(){
  try{
    return open_socket(SOCK_RAW, IPPROTO_ICMP);
  }catch(const system_error& error){
    if(error.code()==errc::operation_not_permitted){
      throw runtime_error("o socket raw precisa de permissão, rode com sudo");
    }
    throw;
  }
}

void set_ttl(const Socket& socket, int ttl){
  if(setsockopt(socket.fd(), IPPROTO_IP, IP_TTL, &ttl, sizeof(ttl))==-1){
    throw_error("setsockopt");
  }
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

vector<uint8_t> make_echo_request(uint16_t id, uint16_t sequence, span<const uint8_t> data){
  vector<uint8_t> packet(ICMP_HEADER); // código e checksum começam em zero
  packet[0] = ICMP_ECHO_REQUEST;
  write_u16(packet, 4, id);
  write_u16(packet, 6, sequence);
  packet.insert(packet.end(), data.begin(), data.end());

  write_u16(packet, 2, checksum(packet));
  return packet;
}

optional<IcmpMessage> read_icmp(span<const uint8_t> packet){
  span<const uint8_t> icmp = skip_ip(packet);
  if(icmp.empty() || checksum(icmp)!=0){
    return nullopt;
  }
  IcmpMessage message{icmp[0], icmp[1], 0, 0, packet[8], {}};
  span<const uint8_t> content = icmp.subspan(ICMP_HEADER);

  if(message.type==ICMP_UNREACHABLE || message.type==ICMP_TTL_EXPIRED){
    span<const uint8_t> original = skip_ip(content);
    if(original.empty() || original[0]!=ICMP_ECHO_REQUEST){
      return nullopt; // erro de um pacote que não é de ping
    }
    message.id = read_u16(original, 4);
    message.sequence = read_u16(original, 6);
    return message;
  }

  message.id = read_u16(icmp, 4);
  message.sequence = read_u16(icmp, 6);
  message.data.assign(content.begin(), content.end());
  return message;
}

string describe_error(const IcmpMessage& message){
  if(message.type==ICMP_TTL_EXPIRED){
    return "o TTL acabou no caminho";
  }
  switch(message.code){
    case 0: return "rede inalcançável";
    case 1: return "host inalcançável";
    case 2: return "protocolo inalcançável";
    case 3: return "porta inalcançável";
    case 9: case 10: case 13: return "bloqueado por um firewall";
    default: return "destino inalcançável, código " + to_string(message.code);
  }
}
