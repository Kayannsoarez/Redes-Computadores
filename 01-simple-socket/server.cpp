/* Servidor do Simple Socket
   Atende um cliente por vez: recebe o nome e o número dele, mostra a soma com o
   seu próprio número e responde com o seu nome e o seu número.

   Um número fora de 1 a 100 é o pedido para desligar: o servidor fecha os
   sockets e termina.
*/
#include <chrono>
#include <cstdint>
#include <exception>
#include <iostream>
#include <optional>
#include <string>

#include "message.hpp"
#include "socket_tcp.hpp"

using namespace std;

// Um cliente que conecta e não envia nada não pode prender os próximos
constexpr chrono::seconds CLIENT_TIMEOUT{5};

// Atende um cliente. Retorna false se ele pediu para desligar o servidor
bool serve(const Socket& client, const Message& own){
  optional<Message> received = receive_message(client);
  if(!received){
    cout << "O cliente fechou a conexão antes de enviar tudo" << endl;
    return true;
  }
  cout << "Recebi a mensagem de \"" << received->name << "\"" << endl;

  if(!is_valid(received->number)){
    cout << "Número " << received->number << " fora de 1 a 100: pedido para desligar" << endl;
    return false;
  }

  cout << "  Cliente:  " << received->name << " (" << received->number << ")" << endl;
  cout << "  Servidor: " << own.name << " (" << own.number << ")" << endl;
  cout << "  Soma:     " << received->number+own.number << endl;

  send_message(client, own);
  cout << "Enviei a resposta" << endl;
  return true;
}

int main(int argc, char* argv[]){
  optional<uint16_t> port = argc>1 ? parse_port(argv[1], MIN_PORT) : 5050;
  string name = argc>2 ? argv[2] : "Server of Kayann";
  optional<int> number = argc>3 ? parse_int(argv[3]) : 50;

  if(argc>4 || !port || !number || !is_valid(*number) || name.size()>MAX_NAME){
    cerr << "Uso: " << argv[0] << " [porta acima de 5000] [nome] [número de 1 a 100]" << endl;
    return 1;
  }

  try{
    Socket server = listen_tcp(*port);
    cout << "Esperando clientes na porta " << *port << endl;

    bool running = true;
    while(running){
      Address address;
      Socket client = accept_tcp(server, address);
      cout << "\nConectou: " << to_text(address) << endl;

      // Um problema com um cliente não derruba o servidor
      try{
        set_receive_timeout(client, CLIENT_TIMEOUT);
        running = serve(client, Message{name, *number});
      }catch(const exception& error){
        cout << "Erro com este cliente: " << error.what() << endl;
      }
      client.close();
      cout << "Fechei a conexão com " << to_text(address) << endl;
    }

    server.close();
    cout << "\nFechei o socket do servidor. Fim." << endl;
  }catch(const exception& error){
    cerr << "Erro: " << error.what() << endl;
    return 1;
  }
  return 0;
}
