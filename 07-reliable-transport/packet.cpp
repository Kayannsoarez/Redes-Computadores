#include "packet.hpp"

#include <algorithm>

#include "socket.hpp"

using namespace std;

constexpr size_t SEQUENCE = 1;
constexpr size_t ACK = 5;
constexpr size_t CHECKSUM = 9;
constexpr size_t TEXT = 11;

static uint32_t read_u32(span<const uint8_t> data, size_t position){
  return static_cast<uint32_t>(read_u16(data, position))<<16 | read_u16(data, position+2);
}

static void write_u32(span<uint8_t> data, size_t position, uint32_t value){
  write_u16(data, position, static_cast<uint16_t>(value>>16));
  write_u16(data, position+2, static_cast<uint16_t>(value));
}

/* O checksum da internet soma palavras de 2 bytes, e aqui o campo dele começa em
   uma posição ímpar. Para a conta fechar em zero ele precisaria estar alinhado,
   então quem recebe zera o campo, calcula de novo e compara.
*/
static uint16_t packet_checksum(span<const uint8_t> data){
  vector<uint8_t> copy(data.begin(), data.end());
  write_u16(copy, CHECKSUM, 0);
  return checksum(copy);
}

vector<uint8_t> write_packet(const Packet& packet){
  vector<uint8_t> data(PACKET_SIZE); // o que sobrar do texto fica com zeros
  data[0] = static_cast<uint8_t>(packet.type);
  write_u32(data, SEQUENCE, packet.sequence);
  write_u32(data, ACK, packet.ack);
  copy_n(packet.text.begin(), min(packet.text.size(), TEXT_SIZE), data.begin()+TEXT);

  write_u16(data, CHECKSUM, packet_checksum(data));
  return data;
}

optional<Packet> read_packet(span<const uint8_t> data){
  if(data.size()!=PACKET_SIZE || read_u16(data, CHECKSUM)!=packet_checksum(data)){
    return nullopt;
  }
  if(data[0]<static_cast<uint8_t>(PacketType::DATA) || data[0]>static_cast<uint8_t>(PacketType::END)){
    return nullopt;
  }

  span<const uint8_t> text = data.subspan(TEXT);
  return Packet{
    static_cast<PacketType>(data[0]),
    read_u32(data, SEQUENCE),
    read_u32(data, ACK),
    string(text.begin(), find(text.begin(), text.end(), 0))
  };
}

string to_text(const Packet& packet){
  switch(packet.type){
    case PacketType::DATA: return "DADOS " + to_string(packet.sequence) + " \"" + packet.text + "\"";
    case PacketType::END: return "FIM " + to_string(packet.sequence);
    case PacketType::ACK: return "ACK " + to_string(packet.ack);
    case PacketType::NAK: return "NAK " + to_string(packet.ack);
  }
  return "";
}
