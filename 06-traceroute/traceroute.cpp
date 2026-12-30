/* Traceroute com ICMP
   Mostra os roteadores do caminho até uma máquina. Todo pacote IP leva um TTL,
   que cada roteador diminui em 1. Quando chega a 0, o roteador descarta o pacote
   e avisa quem enviou (ICMP tipo 11).

   O programa envia echo requests com TTL 1, 2, 3... O TTL 1 acaba no primeiro
   roteador, o 2 no segundo, e o aviso revela o IP de cada um. Quando o destino
   responde o echo (tipo 0), a rota está completa.

   O aviso pode trazer de volta só o começo do nosso pacote. Por isso a hora do
   envio fica guardada aqui, e não dentro do pacote como no lab 05.
*/
#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string>
#include <unistd.h>

#include "socket_icmp.hpp"

using namespace std;
using Clock = chrono::steady_clock; // nunca volta atrás, ao contrário da hora do sistema

constexpr int MAX_HOPS = 30;
constexpr int TRIES = 2;
constexpr chrono::seconds TIMEOUT{2};
constexpr size_t DATA_SIZE = 56; // o mesmo do ping do Linux

struct Answer{
  Address from;
  IcmpMessage message;
  double rtt; // em ms
};

bool is_error(const IcmpMessage& message){
  return message.type==ICMP_TTL_EXPIRED || message.type==ICMP_UNREACHABLE;
}

// Envia um pedido e espera a resposta. Retorna vazio se o prazo acabou
optional<Answer> probe(const Socket& socket, const Address& target, uint16_t id, uint16_t sequence){
  array<uint8_t, DATA_SIZE> data{};
  Clock::time_point start = Clock::now();
  send_packet(socket, target, make_echo_request(id, sequence, data));

  // Um pacote que não serve não recomeça a contagem: espera só o que falta
  while(true){
    auto remaining = chrono::duration_cast<chrono::microseconds>(start+TIMEOUT-Clock::now());
    if(remaining.count()<=0){
      return nullopt;
    }
    set_receive_timeout(socket, remaining);

    array<uint8_t, 2048> buffer;
    Address from;
    optional<size_t> size = receive_packet(socket, buffer, from);
    Clock::time_point end = Clock::now();
    if(!size){
      continue;
    }

    optional<IcmpMessage> message = read_icmp(span(buffer).first(*size));
    if(!message || message->id!=id || message->sequence!=sequence){
      continue;
    }
    // Um aviso pode vir de qualquer roteador; o echo reply, só do destino
    if(is_error(*message) || (message->type==ICMP_ECHO_REPLY && from.ip==target.ip)){
      return Answer{from, *message, chrono::duration<double, milli>(end-start).count()};
    }
  }
}

// Testa um salto e mostra a linha dele. Retorna true se a rota termina aqui
bool show_hop(const Socket& socket, const Address& target, uint16_t id, int hop){
  set_ttl(socket, hop);
  cout << setw(2) << hop << flush;

  bool finished = false;
  string last_ip;
  for(int attempt=0;attempt<TRIES;attempt++){
    // Cada tentativa tem a sua sequência: uma resposta atrasada não conta na próxima
    uint16_t sequence = static_cast<uint16_t>((hop-1)*TRIES+attempt+1);
    optional<Answer> answer = probe(socket, target, id, sequence);
    if(!answer){
      cout << "  *" << flush;
      continue;
    }

    // As duas tentativas podem passar por roteadores diferentes
    if(answer->from.ip!=last_ip){
      last_ip = answer->from.ip;
      optional<string> name = find_name(answer->from);
      cout << "  " << (name ? *name+" ("+last_ip+")" : last_ip);
    }
    cout << "  " << answer->rtt << " ms" << flush;

    if(answer->message.type==ICMP_UNREACHABLE){
      cout << " (" << describe_error(answer->message) << ")";
    }
    if(answer->message.type!=ICMP_TTL_EXPIRED){
      finished = true;
    }
  }
  cout << endl;
  return finished;
}

int main(int argc, char* argv[]){
  if(argc!=2){
    cerr << "Uso: " << argv[0] << " <host>" << endl;
    return 1;
  }

  try{
    string host = argv[1];
    Address target = resolve(host, 0); // o ICMP não usa porta
    Socket socket = open_icmp();
    uint16_t id = static_cast<uint16_t>(getpid());
    cout << "Rota para " << host << " (" << target.ip << "), no máximo " << MAX_HOPS << " saltos" << endl;
    cout << fixed << setprecision(3);

    for(int hop=1;hop<=MAX_HOPS;hop++){
      if(show_hop(socket, target, id, hop)){
        return 0;
      }
    }
    cout << "O destino não respondeu em " << MAX_HOPS << " saltos." << endl;
  }catch(const exception& error){
    cerr << "Erro: " << error.what() << endl;
    return 1;
  }
  return 0;
}
