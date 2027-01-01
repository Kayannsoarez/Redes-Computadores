#include "alternating_bit.hpp"

using namespace std;

AlternatingBitSender::AlternatingBitSender(Network& network) : network_(network){}

bool AlternatingBitSender::send(PacketType type, const string& text){
  if(waiting_){
    return false;
  }
  current_ = Packet{type, sequence_, 0, text};
  waiting_ = true;
  network_.send(current_);
  network_.start_timer();
  return true;
}

void AlternatingBitSender::receive(const Packet& packet){
  if(!waiting_ || packet.ack!=sequence_){
    return; // resposta atrasada, de um pacote que já foi resolvido
  }
  if(packet.type==PacketType::ACK){
    network_.stop_timer();
    waiting_ = false;
    sequence_ = 1-sequence_;
  }else if(packet.type==PacketType::NAK){
    timeout(); // chegou estragado: reenvia já, sem esperar o relógio
  }
}

void AlternatingBitSender::timeout(){
  network_.send(current_);
  network_.start_timer();
}

size_t AlternatingBitSender::pending() const{
  return waiting_ ? 1 : 0;
}

Reaction AlternatingBitReceiver::receive(const optional<Packet>& packet){
  if(!packet){
    return {Packet{PacketType::NAK, 0, expected_, ""}, nullopt};
  }
  if(packet->sequence!=expected_){
    return {Packet{PacketType::ACK, 0, 1-expected_, ""}, nullopt}; // repetido: o ACK se perdeu
  }
  Packet ack{PacketType::ACK, 0, expected_, ""};
  expected_ = 1-expected_;
  return {ack, packet};
}
