/* Cliente do UDP Pinger
   Envia 10 mensagens "Ping <seq> <hora>" e espera até 1 s pela resposta de cada
   uma. O UDP não avisa quando um pacote se perde: quem percebe é o cliente, pelo
   tempo que passou.

   Uma resposta pode chegar depois do prazo, quando o cliente já está no ping
   seguinte. Por isso só vale a resposta igual à mensagem atual em maiúsculas.
*/
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <exception>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "socket_udp.hpp"

using namespace std;
using Clock = chrono::steady_clock; // nunca volta atrás, ao contrário da hora do sistema
using Milliseconds = chrono::duration<double, milli>;

constexpr int PINGS = 10;
constexpr chrono::seconds TIMEOUT{1};

// Hora atual como 14:02:10.123
string current_time(){
  auto now = chrono::system_clock::now();
  time_t seconds = chrono::system_clock::to_time_t(now);
  auto fraction = chrono::duration_cast<chrono::milliseconds>(now.time_since_epoch()).count()%1000;

  tm local{};
  localtime_r(&seconds, &local);
  char text[32];
  snprintf(text, sizeof(text), "%02d:%02d:%02d.%03d", local.tm_hour, local.tm_min, local.tm_sec, static_cast<int>(fraction));
  return text;
}

string to_upper(string text){
  for(char& letter : text){
    letter = static_cast<char>(toupper(static_cast<unsigned char>(letter)));
  }
  return text;
}

// Envia um ping e espera a resposta. Retorna o RTT, ou vazio se o prazo acabou
optional<Milliseconds> ping(const Socket& socket, const Address& server, int sequence){
  string message = "Ping " + to_string(sequence) + " " + current_time();
  string expected = to_upper(message);

  Clock::time_point start = Clock::now();
  send_packet(socket, server, vector<uint8_t>(message.begin(), message.end()));

  // Um pacote que não serve não recomeça a contagem: espera só o que falta
  while(true){
    auto remaining = chrono::duration_cast<chrono::microseconds>(start+TIMEOUT-Clock::now());
    if(remaining.count()<=0){
      return nullopt;
    }
    set_receive_timeout(socket, remaining);

    array<uint8_t, 1024> buffer;
    Address from;
    optional<size_t> size = receive_packet(socket, buffer, from);
    Clock::time_point end = Clock::now();
    if(!size){
      continue;
    }

    string answer(buffer.begin(), buffer.begin()+static_cast<ptrdiff_t>(*size));
    if(from==server && answer==expected){
      cout << answer;
      return end-start;
    }
    cout << "(ignorei um pacote que não é a resposta do ping " << sequence << ")" << endl;
  }
}

void show_statistics(const vector<double>& times){
  int received = static_cast<int>(times.size());
  cout << "\n" << PINGS << " enviados, " << received << " recebidos, " << (PINGS-received)*100/PINGS << "% de perda" << endl;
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
  string host = argc>1 ? argv[1] : "127.0.0.1";
  optional<uint16_t> port = argc>2 ? parse_port(argv[2]) : 12000;
  if(argc>3 || !port){
    cerr << "Uso: " << argv[0] << " [ip] [porta]" << endl;
    return 1;
  }

  try{
    Address server = resolve(host, *port);
    Socket socket = open_udp();
    cout << "Enviando " << PINGS << " pings para " << to_text(server) << endl;
    cout << fixed << setprecision(3);

    vector<double> times;
    for(int sequence=1;sequence<=PINGS;sequence++){
      optional<Milliseconds> rtt = ping(socket, server, sequence);
      if(rtt){
        cout << "  RTT " << rtt->count() << " ms" << endl;
        times.push_back(rtt->count());
      }else{
        cout << "Ping " << sequence << ": Request timed out" << endl;
      }
    }
    show_statistics(times);
  }catch(const exception& error){
    cerr << "Erro: " << error.what() << endl;
    return 1;
  }
  return 0;
}
