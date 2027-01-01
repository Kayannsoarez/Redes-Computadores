#include "go_back_n.hpp"

using namespace std;

GoBackNSender::GoBackNSender(Network& network) : network_(network){}

bool GoBackNSender::send(PacketType type, const string& text){
  if(buffer_.size()==BUFFER_SIZE){
    return false;
  }
  buffer_.push_back(Packet{type, next_sequence_, 0, text});
  next_sequence_++;
  fill_window();
  return true;
}

void GoBackNSender::fill_window(){
  while(in_flight_<WINDOW_SIZE && in_flight_<buffer_.size()){
    network_.send(buffer_[in_flight_]);
    in_flight_++;
    if(in_flight_==1){
      network_.start_timer();
    }
  }
}

void GoBackNSender::confirm(size_t count){
  if(count==0){
    return;
  }
  buffer_.erase(buffer_.begin(), buffer_.begin()+static_cast<ptrdiff_t>(count));
  in_flight_ -= count;
  if(in_flight_==0){
    network_.stop_timer();
  }else{
    network_.start_timer(); // passa a contar para o novo mais antigo
  }
}

void GoBackNSender::receive(const Packet& packet){
  if(buffer_.empty()){
    return;
  }
  // Distância até o mais antigo sem confirmação. Uma resposta antiga daria um
  // valor negativo, que sem sinal vira um número enorme e também é ignorado
  uint32_t distance = packet.ack-buffer_.front().sequence;
  if(distance>=in_flight_){
    return;
  }

  if(packet.type==PacketType::ACK){
    confirm(distance+1);
    fill_window();
  }else if(packet.type==PacketType::NAK){
    confirm(distance); // quem espera o 5 já recebeu até o 4
    timeout();         // reenvia já, sem esperar o relógio
  }
}

void GoBackNSender::timeout(){
  for(size_t i=0;i<in_flight_;i++){
    network_.send(buffer_[i]);
  }
  network_.start_timer();
  fill_window();
}

size_t GoBackNSender::pending() const{
  return buffer_.size();
}

Reaction GoBackNReceiver::receive(const optional<Packet>& packet){
  Packet last_ack{PacketType::ACK, 0, expected_-1, ""};
  if(!packet){
    // Um NAK só por pacote esperado. Cada um faz o emissor reenviar a janela
    // inteira, e vários seguidos encheriam a rede de cópias
    if(nak_sent_){
      return {last_ack, nullopt};
    }
    nak_sent_ = true;
    return {Packet{PacketType::NAK, 0, expected_, ""}, nullopt};
  }
  if(packet->sequence!=expected_){
    return {last_ack, nullopt}; // repetido, ou fora de ordem porque faltou um antes
  }
  Packet ack{PacketType::ACK, 0, expected_, ""};
  expected_++;
  nak_sent_ = false;
  return {ack, packet};
}
