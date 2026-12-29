/* Servidor do UDP Pinger
   Devolve cada mensagem em maiúsculas, mas ignora parte delas de propósito. Na
   mesma máquina o UDP quase não perde pacotes, então a perda é simulada.

   Para cada pacote sorteia um número de 0 a 10. Se for menor que o descarte, não
   responde. Com descarte 4 são 4 números em 11, cerca de 36% de perda.
*/
#include <array>
#include <cctype>
#include <cstdint>
#include <exception>
#include <iostream>
#include <optional>
#include <random>
#include <span>
#include <string>

#include "socket_udp.hpp"

using namespace std;

constexpr int MAX_DRAW = 10;

int main(int argc, char* argv[]){
  optional<uint16_t> port = argc>1 ? parse_port(argv[1]) : 12000;
  optional<int> discard = argc>2 ? parse_int(argv[2]) : 4;
  optional<int> seed = argc>3 ? parse_int(argv[3]) : static_cast<int>(random_device{}()>>1);

  if(argc>4 || !port || !discard || !seed || *discard<0 || *discard>MAX_DRAW+1){
    cerr << "Uso: " << argv[0] << " [porta] [descarte de 0 a 11] [semente]" << endl;
    return 1;
  }

  mt19937 generator(static_cast<unsigned>(*seed));
  uniform_int_distribution<int> draw(0, MAX_DRAW);

  try{
    Socket socket = open_udp(*port);
    cout << "Esperando pings na porta " << *port << ", descarte " << *discard << " em 11" << endl;

    array<uint8_t, 1024> buffer;
    while(true){
      Address client;
      optional<size_t> size = receive_packet(socket, buffer, client);
      if(!size){
        continue;
      }
      span<uint8_t> data = span(buffer).first(*size);
      cout << to_text(client) << "  " << string(data.begin(), data.end());

      if(draw(generator)<*discard){
        cout << "  -> ignorado" << endl;
        continue;
      }

      for(uint8_t& letter : data){
        letter = static_cast<uint8_t>(toupper(letter));
      }
      send_packet(socket, client, data);
      cout << "  -> respondido" << endl;
    }
  }catch(const exception& error){
    cerr << "Erro: " << error.what() << endl;
    return 1;
  }
}
