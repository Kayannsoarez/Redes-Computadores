/* Cliente do Simple Socket
   Lê o nome e um número do teclado, envia ao servidor e mostra a resposta e a
   soma dos dois números.

   Um número fora de 1 a 100 desliga o servidor. O cliente avisa, mas envia assim
   mesmo, porque é a única forma de desligar.
*/
#include <cstdint>
#include <exception>
#include <iostream>
#include <optional>
#include <string>

#include "message.hpp"
#include "socket_tcp.hpp"

using namespace std;

// Lê uma linha sem os espaços do fim e sem o \r que vem de um terminal do
// Windows. Retorna false se a entrada acabar
bool read_line(string& line){
  if(!getline(cin, line)){
    return false;
  }
  line.erase(line.find_last_not_of(" \t\r")+1);
  return true;
}

// Pergunta até receber um nome que caiba na mensagem. Retorna vazio se a entrada acabar
optional<string> read_name(){
  string line;
  cout << "Digite o seu nome: " << flush;
  while(read_line(line)){
    if(!line.empty() && line.size()<=MAX_NAME){
      return line;
    }
    cout << "O nome está vazio ou é grande demais. Digite de novo: " << flush;
  }
  return nullopt;
}

// Pergunta até receber um número inteiro. Retorna vazio se a entrada acabar
optional<int> read_number(){
  string line;
  cout << "Digite um número de 1 a 100: " << flush;
  while(read_line(line)){
    optional<int> number = parse_int(line);
    if(number){
      return number;
    }
    cout << "Isso não é um número inteiro. Digite de novo: " << flush;
  }
  return nullopt;
}

int main(int argc, char* argv[]){
  string host = argc>1 ? argv[1] : "127.0.0.1";
  optional<uint16_t> port = argc>2 ? parse_port(argv[2], MIN_PORT) : 5050;

  if(argc>4 || !port || (argc>3 && string(argv[3]).size()>MAX_NAME)){
    cerr << "Uso: " << argv[0] << " [ip] [porta acima de 5000] [nome]" << endl;
    return 1;
  }

  // O nome só é perguntado se não veio na linha de comando
  optional<string> name = argc>3 ? string(argv[3]) : read_name();
  if(!name){
    cout << "\nNenhum nome digitado." << endl;
    return 1;
  }
  optional<int> number = read_number();
  if(!number){
    cout << "\nNenhum número digitado." << endl;
    return 1;
  }
  if(!is_valid(*number)){
    cout << "Aviso: " << *number << " está fora de 1 a 100 e vai desligar o servidor" << endl;
  }

  try{
    Socket server = connect_tcp(resolve(host, *port));
    cout << "Conectei em " << host << ":" << *port << endl;

    send_message(server, Message{*name, *number});
    cout << "Enviei o meu nome e o número " << *number << endl;

    optional<Message> answer = receive_message(server);
    if(answer){
      cout << "Recebi a resposta" << endl;
      cout << "  Cliente:  " << *name << " (" << *number << ")" << endl;
      cout << "  Servidor: " << answer->name << " (" << answer->number << ")" << endl;
      cout << "  Soma:     " << *number+answer->number << endl;
    }else{
      cout << "O servidor fechou a conexão sem responder" << endl;
    }

    server.close();
    cout << "Fechei o socket. Fim." << endl;
  }catch(const exception& error){
    cerr << "Erro: " << error.what() << endl;
    return 1;
  }
  return 0;
}
