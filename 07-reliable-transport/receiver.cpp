/* Receptor
   Responde a cada pacote o que o protocolo mandar e mostra as mensagens
   entregues. Elas precisam sair completas, na ordem e sem repetição.

   Depois do FIM ele ainda espera um pouco. Se o último ACK se perdeu, o emissor
   vai repetir o FIM e precisa de alguém para responder.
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
using Clock = chrono::steady_clock;

constexpr uint16_t DEFAULT_PORT = 9001;
constexpr chrono::seconds FINAL_WAIT{3};

unique_ptr<ReceiverProtocol> make_protocol(const string& name){
  if(name=="abp"){
    return make_unique<AlternatingBitReceiver>();
  }
  if(name=="gbn"){
    return make_unique<GoBackNReceiver>();
  }
  return nullptr;
}

// Recebe até o FIM. Retorna quantas mensagens foram entregues
int receive_messages(const Socket& socket, ReceiverProtocol& protocol){
  int delivered = 0;
  while(true){
    array<uint8_t, 64> buffer;
    Address from;
    optional<size_t> size = receive_packet(socket, buffer, from);
    if(!size){
      continue;
    }

    optional<Packet> packet = read_packet(span(buffer).first(*size));
    Reaction reaction = protocol.receive(packet);
    send_packet(socket, from, write_packet(reaction.reply));
    cout << "<- " << (packet ? to_text(*packet) : "pacote estragado") << "  -> " << to_text(reaction.reply);

    if(!reaction.delivered){
      cout << endl;
    }else if(reaction.delivered->type==PacketType::END){
      cout << endl;
      return delivered;
    }else{
      delivered++;
      cout << "  entregue: " << reaction.delivered->text << endl;
    }
  }
}

// Confirma de novo só o FIM. Dados aqui seriam de outro emissor, que precisa de
// um receptor novo
void answer_repeated_end(const Socket& socket, ReceiverProtocol& protocol){
  Clock::time_point deadline = Clock::now()+FINAL_WAIT;
  while(Clock::now()<deadline){
    set_receive_timeout(socket, chrono::duration_cast<chrono::microseconds>(deadline-Clock::now()));
    array<uint8_t, 64> buffer;
    Address from;
    optional<size_t> size = receive_packet(socket, buffer, from);
    if(!size){
      continue;
    }
    optional<Packet> packet = read_packet(span(buffer).first(*size));
    if(packet && packet->type==PacketType::END){
      send_packet(socket, from, write_packet(protocol.receive(packet).reply));
    }
  }
}

int main(int argc, char* argv[]){
  string name = argc>1 ? argv[1] : "";
  unique_ptr<ReceiverProtocol> protocol = make_protocol(name);
  optional<uint16_t> port = argc>2 ? parse_port(argv[2]) : DEFAULT_PORT;
  if(argc>3 || !protocol || !port){
    cerr << "Uso: " << argv[0] << " <abp|gbn> [porta]" << endl;
    return 1;
  }

  try{
    Socket socket = open_udp(*port);
    cout << "Esperando mensagens na porta " << *port << endl;
    int delivered = receive_messages(socket, *protocol);
    cout << "\n" << delivered << " mensagens entregues. Fim em " << FINAL_WAIT.count() << " segundos." << endl;
    answer_repeated_end(socket, *protocol);
  }catch(const exception& error){
    cerr << "Erro: " << error.what() << endl;
    return 1;
  }
  return 0;
}
