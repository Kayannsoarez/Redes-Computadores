#include "message.hpp"

#include <array>
#include <charconv>
#include <stdexcept>
#include <system_error>
#include <vector>

using namespace std;

bool is_valid(int number){
  return number>=MIN_NUMBER && number<=MAX_NUMBER;
}

optional<int> parse_int(string_view text){
  int value = 0;
  const char* last = text.data()+text.size();
  auto [end, error] = from_chars(text.data(), last, value);
  if(error!=errc() || end!=last){
    return nullopt;
  }
  return value;
}

optional<int> parse_port(string_view text){
  optional<int> port = parse_int(text);
  if(!port || *port<=5000 || *port>65535){
    return nullopt;
  }
  return port;
}

void send_message(const Socket& socket, const Message& message){
  if(message.name.size()>MAX_NAME){
    throw length_error("nome com mais de 255 bytes");
  }

  // Cada campo é escrito byte a byte, do mais para o menos significativo (ordem
  // de rede). Enviar a struct direto dependeria do processador e do compilador
  uint16_t size = static_cast<uint16_t>(message.name.size());
  uint32_t number = static_cast<uint32_t>(message.number);

  vector<uint8_t> data;
  data.push_back(static_cast<uint8_t>(size>>8));
  data.push_back(static_cast<uint8_t>(size));
  data.insert(data.end(), message.name.begin(), message.name.end());
  for(int shift=24;shift>=0;shift-=8){
    data.push_back(static_cast<uint8_t>(number>>shift));
  }
  send_all(socket, data);
}

optional<Message> receive_message(const Socket& socket){
  array<uint8_t, 2> header;
  if(!receive_exactly(socket, header)){
    return nullopt;
  }
  size_t size = static_cast<size_t>(header[0]<<8 | header[1]);
  if(size>MAX_NAME){
    throw runtime_error("mensagem inválida: nome grande demais");
  }

  // Agora dá para saber quantos bytes faltam: o nome e os 4 do número
  vector<uint8_t> body(size+4);
  if(!receive_exactly(socket, body)){
    return nullopt;
  }

  uint32_t number = 0;
  for(size_t i=size;i<body.size();i++){
    number = number<<8 | body[i];
  }
  return Message{string(body.begin(), body.begin()+static_cast<ptrdiff_t>(size)), static_cast<int32_t>(number)};
}
