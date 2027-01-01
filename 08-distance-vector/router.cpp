/* Roteador com vetor de distâncias
   Cada roteador começa sabendo só o custo até os vizinhos. Os vizinhos contam
   quanto custa para eles chegar em cada destino, e a melhor rota sai da conta de
   Bellman-Ford:

     custo até o destino = menor valor de (custo até o vizinho + custo dele até lá)

   Quando a conta muda, o roteador avisa os vizinhos, que refazem a deles. Quando
   ninguém tem novidade, todos já têm a melhor rota, sem que nenhum conheça a
   rede inteira.

   O simulation.py liga os roteadores e manda os comandos pela entrada padrão:
   start, cost <vizinho> <custo> e status.
*/
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <exception>
#include <iostream>
#include <optional>
#include <poll.h>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "socket_udp.hpp"

using namespace std;

constexpr int NODES = 4;
constexpr int INFINITE = 999; // sem caminho conhecido, ou sem ligação direta
constexpr int NO_HOP = -1;
constexpr size_t MESSAGE_SIZE = 4+2*NODES; // origem, destino e um custo por nó

using Costs = array<int, NODES>;

struct Router{
  int id;
  uint16_t base_port;
  bool poisoned_reverse;
  Costs links;                          // custo da ligação direta com cada vizinho
  array<Costs, NODES> heard;            // o último vetor que cada vizinho contou
  array<optional<Costs>, NODES> told;   // o último vetor que contei a cada vizinho
  Costs costs;                          // menor custo até cada destino
  array<int, NODES> next_hop;           // por qual vizinho passa essa rota
  int sent = 0;
  int received = 0;
};

Address address_of(const Router& router, int id){
  return Address{"127.0.0.1", static_cast<uint16_t>(router.base_port+id)};
}

bool is_neighbor(const Router& router, int id){
  return id>=0 && id<NODES && id!=router.id && router.links[id]<INFINITE;
}

string to_text(const Costs& costs){
  string text;
  for(int cost : costs){
    text += " " + (cost>=INFINITE ? "-" : to_string(cost));
  }
  return text;
}

// Refaz a conta de Bellman-Ford para todos os destinos
void update_costs(Router& router){
  Costs before = router.costs;
  for(int destination=0;destination<NODES;destination++){
    if(destination==router.id){
      router.costs[destination] = 0;
      router.next_hop[destination] = NO_HOP;
      continue;
    }

    int best = INFINITE;
    int hop = NO_HOP;
    for(int neighbor=0;neighbor<NODES;neighbor++){
      if(!is_neighbor(router, neighbor)){
        continue;
      }
      // O custo do vizinho até ele mesmo é zero, mesmo antes de ele avisar
      int from_neighbor = neighbor==destination ? 0 : router.heard[neighbor][destination];
      int cost = router.links[neighbor]+from_neighbor;
      if(cost<best){
        best = cost;
        hop = neighbor;
      }
    }
    router.costs[destination] = best;
    router.next_hop[destination] = hop;
  }

  if(router.costs!=before){
    cout << "custos agora:" << to_text(router.costs) << endl;
  }
}

/* O vetor que um vizinho deve ouvir. Com poisoned reverse, se a minha rota até um
   destino passa por esse vizinho, digo a ele que não chego lá. Sem isso, quando a
   rota dele piora, ele pode tentar ir por mim, e eu iria por ele: os dois ficam
   se enganando e o custo sobe aos poucos.
*/
Costs costs_for(const Router& router, int neighbor){
  Costs costs = router.costs;
  if(router.poisoned_reverse){
    for(int destination=0;destination<NODES;destination++){
      if(router.next_hop[destination]==neighbor){
        costs[destination] = INFINITE;
      }
    }
  }
  return costs;
}

vector<uint8_t> write_message(int source, int destination, const Costs& costs){
  vector<uint8_t> data(MESSAGE_SIZE);
  write_u16(data, 0, static_cast<uint16_t>(source));
  write_u16(data, 2, static_cast<uint16_t>(destination));
  for(size_t i=0;i<costs.size();i++){
    write_u16(data, 4+2*i, static_cast<uint16_t>(costs[i]));
  }
  return data;
}

// Avisa só os vizinhos que ouviriam algo diferente da última vez
void notify_neighbors(Router& router, const Socket& socket){
  for(int neighbor=0;neighbor<NODES;neighbor++){
    if(!is_neighbor(router, neighbor)){
      continue;
    }
    Costs costs = costs_for(router, neighbor);
    if(router.told[neighbor]==costs){
      continue;
    }
    router.told[neighbor] = costs;
    send_packet(socket, address_of(router, neighbor), write_message(router.id, neighbor, costs));
    router.sent++;
    cout << "enviei para " << neighbor << ":" << to_text(costs) << endl;
  }
}

void receive_message(Router& router, const Socket& socket){
  array<uint8_t, 64> buffer;
  Address from;
  optional<size_t> size = receive_packet(socket, buffer, from);
  if(!size || *size!=MESSAGE_SIZE){
    return;
  }
  int source = read_u16(buffer, 0);
  if(!is_neighbor(router, source) || read_u16(buffer, 2)!=router.id || from!=address_of(router, source)){
    return;
  }

  for(size_t i=0;i<NODES;i++){
    router.heard[source][i] = min<int>(read_u16(buffer, 4+2*i), INFINITE);
  }
  router.received++;
  cout << "recebi de " << source << ":" << to_text(router.heard[source]) << endl;
  update_costs(router);
  notify_neighbors(router, socket);
}

void run_command(Router& router, const Socket& socket, const string& line){
  istringstream input(line);
  string command;
  int neighbor;
  int cost;
  input >> command;

  if(command=="start"){
    update_costs(router);
    notify_neighbors(router, socket);
  }else if(command=="cost" && input >> neighbor >> cost && is_neighbor(router, neighbor) && cost>0 && cost<INFINITE){
    router.links[neighbor] = cost;
    cout << "ligação com " << neighbor << " agora custa " << cost << endl;
    update_costs(router);
    notify_neighbors(router, socket);
  }else if(command=="status"){
    // Uma linha para o simulation.py: enviadas, recebidas, custos e rotas
    cout << "status " << router.sent << " " << router.received;
    for(int i=0;i<NODES;i++){
      cout << " " << router.costs[i] << " " << router.next_hop[i];
    }
    cout << endl;
  }
}

// Espera ao mesmo tempo por mensagens e comandos, até a entrada padrão fechar.
// Assim, se a simulação cair, os roteadores não ficam abertos
void run(Router& router, const Socket& socket){
  string pending; // começo de um comando que ainda não chegou inteiro
  array<pollfd, 2> events{pollfd{socket.fd(), POLLIN, 0}, pollfd{STDIN_FILENO, POLLIN, 0}};

  while(true){
    if(poll(events.data(), events.size(), -1)==-1){
      if(errno==EINTR){
        continue;
      }
      throw_error("poll");
    }
    if(events[0].revents){
      receive_message(router, socket);
    }
    if(events[1].revents){
      array<char, 256> buffer;
      ssize_t size = read(STDIN_FILENO, buffer.data(), buffer.size());
      if(size<=0){
        return;
      }
      pending.append(buffer.data(), static_cast<size_t>(size));
      for(size_t end=pending.find('\n');end!=string::npos;end=pending.find('\n')){
        run_command(router, socket, pending.substr(0, end));
        pending.erase(0, end+1);
      }
    }
  }
}

// Lê os argumentos: id, porta base, um custo por nó e, se houver, poisoned
optional<Router> read_arguments(int argc, char* argv[]){
  bool poisoned = argc==4+NODES && string(argv[3+NODES])=="poisoned";
  if(argc!=3+NODES && !poisoned){
    return nullopt;
  }
  optional<int> id = parse_int(argv[1]);
  optional<uint16_t> port = parse_port(argv[2]);
  if(!id || *id<0 || *id>=NODES || !port || *port>65535-NODES){
    return nullopt;
  }

  Router router{};
  router.id = *id;
  router.base_port = *port;
  router.poisoned_reverse = poisoned;
  router.costs.fill(INFINITE);
  router.next_hop.fill(NO_HOP);
  for(int i=0;i<NODES;i++){
    optional<int> cost = parse_int(argv[3+i]);
    if(!cost || *cost<0 || *cost>INFINITE || (*cost==0)!=(i==router.id)){
      return nullopt;
    }
    router.links[i] = *cost;
    router.heard[i].fill(INFINITE);
  }
  return router;
}

int main(int argc, char* argv[]){
  optional<Router> router = read_arguments(argc, argv);
  if(!router){
    cerr << "Uso: " << argv[0] << " <id> <porta base> <custo até 0> <até 1> <até 2> <até 3> [poisoned]" << endl;
    return 1;
  }

  try{
    Socket socket = open_udp(static_cast<uint16_t>(router->base_port+router->id));
    cout << "pronto" << endl;
    run(*router, socket);
  }catch(const exception& error){
    cerr << "Erro: " << error.what() << endl;
    return 1;
  }
  return 0;
}
