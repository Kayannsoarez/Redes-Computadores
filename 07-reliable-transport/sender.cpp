/* Emissor
   Entrega as mensagens ao protocolo escolhido e faz a ponte dele com o UDP. Um
   laço só cuida de tudo: espera uma resposta até o relógio do protocolo acabar.

   Depois da última mensagem vai um pacote FIM, confirmado como os outros, para o
   receptor saber que pode terminar.
*/
#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>
#include <optional>
#include <string>

#include "alternating_bit.hpp"
#include "go_back_n.hpp"
#include "socket_udp.hpp"

using namespace std;
using Clock = chrono::steady_clock; // nunca volta atrás, ao contrário da hora do sistema

constexpr uint16_t DEFAULT_PORT = 9000; // a porta do network.py
constexpr int DEFAULT_COUNT = 20;
constexpr int MAX_COUNT = 10000;
constexpr chrono::milliseconds TIMEOUT{200};
constexpr int MAX_TIMEOUTS = 50; // seguidos e sem nenhuma confirmação nova

// Liga o protocolo ao socket UDP e ao relógio
class UdpNetwork : public Network{
public:
  UdpNetwork(const Socket& socket, const Address& target) : socket_(socket), target_(target){}

  void send(const Packet& packet) override{
    cout << "-> " << to_text(packet) << endl;
    send_packet(socket_, target_, write_packet(packet));
    sent_++;
  }

  void start_timer() override{
    deadline_ = Clock::now()+TIMEOUT;
  }

  void stop_timer() override{
    deadline_ = Clock::time_point::max();
  }

  Clock::duration remaining() const{
    return deadline_-Clock::now();
  }

  int sent() const{
    return sent_;
  }

private:
  const Socket& socket_;
  Address target_;
  Clock::time_point deadline_ = Clock::time_point::max();
  int sent_ = 0;
};

unique_ptr<SenderProtocol> make_protocol(const string& name, Network& network){
  if(name=="abp"){
    return make_unique<AlternatingBitSender>(network);
  }
  if(name=="gbn"){
    return make_unique<GoBackNSender>(network);
  }
  return nullptr;
}

// Espera uma resposta até o relógio acabar. Retorna false se ele acabou
bool wait_answer(const Socket& socket, const Address& target, const UdpNetwork& network, SenderProtocol& protocol){
  auto remaining = chrono::duration_cast<chrono::microseconds>(network.remaining());
  if(remaining.count()<=0){
    return false;
  }
  set_receive_timeout(socket, remaining);

  array<uint8_t, 64> buffer;
  Address from;
  optional<size_t> size = receive_packet(socket, buffer, from);
  if(!size || from!=target){
    return true; // quem decide se o tempo acabou é a próxima chamada
  }

  optional<Packet> packet = read_packet(span(buffer).first(*size));
  if(!packet){
    cout << "<- resposta estragada, ignoro" << endl;
    return true;
  }
  cout << "<- " << to_text(*packet) << endl;
  protocol.receive(*packet);
  return true;
}

// Envia count mensagens e o FIM. Retorna quantos foram confirmados, que só é
// menos que count+1 se o receptor parou de responder
int send_all_messages(const Socket& socket, const Address& target, UdpNetwork& network, SenderProtocol& protocol, int count){
  int accepted = 0;
  int confirmed = 0;
  int timeouts = 0;

  while(confirmed<=count){ // as mensagens e mais o FIM
    while(accepted<=count){
      bool last = accepted==count;
      if(!protocol.send(last ? PacketType::END : PacketType::DATA, last ? "" : "Mensagem "+to_string(accepted+1))){
        break;
      }
      accepted++;
    }

    if(!wait_answer(socket, target, network, protocol)){
      timeouts++;
      if(timeouts==MAX_TIMEOUTS){
        return confirmed;
      }
      cout << "Tempo esgotado, reenvio" << endl;
      protocol.timeout();
    }

    int now_confirmed = accepted-static_cast<int>(protocol.pending());
    if(now_confirmed>confirmed){
      confirmed = now_confirmed;
      timeouts = 0;
    }
  }
  return confirmed;
}

int main(int argc, char* argv[]){
  optional<int> count = argc>2 ? parse_int(argv[2]) : DEFAULT_COUNT;
  optional<uint16_t> port = argc>3 ? parse_port(argv[3]) : DEFAULT_PORT;
  string name = argc>1 ? argv[1] : "";
  if(argc>4 || (name!="abp" && name!="gbn") || !count || *count<1 || *count>MAX_COUNT || !port){
    cerr << "Uso: " << argv[0] << " <abp|gbn> [mensagens] [porta da rede]" << endl;
    return 1;
  }

  try{
    Address target{"127.0.0.1", *port};
    Socket socket = open_udp();
    UdpNetwork network(socket, target);
    unique_ptr<SenderProtocol> protocol = make_protocol(name, network);

    Clock::time_point start = Clock::now();
    int confirmed = send_all_messages(socket, target, network, *protocol, *count);
    if(confirmed<*count){
      cerr << "Desisti: sem confirmação. A rede e o receptor estão ligados, com o mesmo protocolo?" << endl;
      return 1;
    }
    auto elapsed = chrono::duration_cast<chrono::milliseconds>(Clock::now()-start);

    int needed = *count+1;
    if(confirmed<needed){
      // Alguém sempre fica sem saber se a última resposta chegou. As mensagens já
      // estão garantidas, então isso não é uma falha
      cout << "O FIM ficou sem resposta: o receptor já deve ter encerrado" << endl;
    }
    cout << "\n" << *count << " mensagens confirmadas em " << elapsed.count() << " ms" << endl;
    cout << network.sent() << " pacotes enviados: " << needed << " necessários e " << network.sent()-needed << " reenvios" << endl;
  }catch(const exception& error){
    cerr << "Erro: " << error.what() << endl;
    return 1;
  }
  return 0;
}
