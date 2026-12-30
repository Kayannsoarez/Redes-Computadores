/* Ping com ICMP
   Envia um echo request por segundo e espera até 1 s por cada echo reply. Quem
   responde é o sistema operacional da outra máquina, sem nenhum programa nosso
   do outro lado.

   O socket raw recebe todo o ICMP que chega na máquina, inclusive as respostas
   de outros pings abertos. Por isso cada pedido leva o identificador deste
   processo e um número de sequência, e só vale a resposta que traz os dois.

   A hora do envio vai dentro do pacote e volta na resposta. O RTT é a hora atual
   menos a hora que voltou.
*/
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#include "socket_icmp.hpp"

using namespace std;
using Clock = chrono::steady_clock; // nunca volta atrás, ao contrário da hora do sistema

constexpr int DEFAULT_COUNT = 4;
constexpr int MAX_COUNT = 65535; // a sequência tem 16 bits
constexpr chrono::seconds TIMEOUT{1};
constexpr chrono::seconds INTERVAL{1};
constexpr size_t TIME_SIZE = 8;
constexpr size_t DATA_SIZE = 56; // o mesmo do ping do Linux; há firewalls que descartam pings com só 8 bytes

// Conteúdo do ping: a hora em 8 bytes, com o mais significativo primeiro, e zeros
array<uint8_t, DATA_SIZE> make_data(Clock::time_point time){
  uint64_t value = static_cast<uint64_t>(chrono::nanoseconds(time.time_since_epoch()).count());
  array<uint8_t, DATA_SIZE> data{};
  for(size_t i=0;i<TIME_SIZE;i++){
    data[i] = static_cast<uint8_t>(value>>(8*(TIME_SIZE-1-i)));
  }
  return data;
}

Clock::time_point read_time(const vector<uint8_t>& data){
  uint64_t value = 0;
  for(size_t i=0;i<TIME_SIZE;i++){
    value = value<<8 | data[i];
  }
  return Clock::time_point(chrono::nanoseconds(static_cast<int64_t>(value)));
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

// Envia um ping e espera a resposta. Retorna o RTT em ms, ou vazio se não houve
optional<double> ping(const Socket& socket, const Address& target, uint16_t id, uint16_t sequence){
  Clock::time_point start = Clock::now();
  send_packet(socket, target, make_echo_request(id, sequence, make_data(start)));

  // Um pacote que não serve não recomeça a contagem: espera só o que falta
  while(true){
    auto remaining = chrono::duration_cast<chrono::microseconds>(start+TIMEOUT-Clock::now());
    if(remaining.count()<=0){
      cout << "Seq " << sequence << ": Request timed out" << endl;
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

    if(message->type==ICMP_UNREACHABLE || message->type==ICMP_TTL_EXPIRED){
      cout << "Seq " << sequence << ": " << describe_error(*message) << ", avisou " << from.ip << endl;
      return nullopt;
    }
    // Em 127.0.0.1 o nosso próprio pedido também chega aqui, com o tipo 8
    if(message->type==ICMP_ECHO_REPLY && from.ip==target.ip && message->data.size()==DATA_SIZE){
      double rtt = chrono::duration<double, milli>(end-read_time(message->data)).count();
      cout << "Resposta de " << from.ip << ": seq=" << sequence << " ttl=" << static_cast<int>(message->ttl) << " RTT " << rtt << " ms" << endl;
      return rtt;
    }
  }
}

void show_statistics(const vector<double>& times, int sent){
  int received = static_cast<int>(times.size());
  cout << "\n" << sent << " enviados, " << received << " recebidos, " << (sent-received)*100/sent << "% de perda" << endl;
  if(times.empty()){
    return;
  }

  double sum = 0;
  for(double time : times){
    sum += time;
  }
  auto [smallest, largest] = minmax_element(times.begin(), times.end());
  cout << "RTT mínimo " << *smallest << " ms, médio " << sum/received << " ms, máximo " << *largest << " ms" << endl;
}

int main(int argc, char* argv[]){
  optional<int> count = argc>2 ? parse_int(argv[2]) : DEFAULT_COUNT;
  if(argc<2 || argc>3 || !count || *count<1 || *count>MAX_COUNT){
    cerr << "Uso: " << argv[0] << " <host> [quantidade]" << endl;
    return 1;
  }

  try{
    string host = argv[1];
    Address target = resolve(host, 0); // o ICMP não usa porta
    Socket socket = open_icmp();
    uint16_t id = static_cast<uint16_t>(getpid());
    cout << "Ping para " << host << " (" << target.ip << ")" << endl;
    cout << fixed << setprecision(3);

    vector<double> times;
    Clock::time_point next = Clock::now();
    for(int sequence=1;sequence<=*count;sequence++){
      this_thread::sleep_until(next);
      next = Clock::now()+INTERVAL;
      optional<double> rtt = ping(socket, target, id, static_cast<uint16_t>(sequence));
      if(rtt){
        times.push_back(*rtt);
      }
    }
    show_statistics(times, *count);
  }catch(const exception& error){
    cerr << "Erro: " << error.what() << endl;
    return 1;
  }
  return 0;
}
