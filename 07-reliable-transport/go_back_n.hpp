#pragma once

#include <deque>

#include "protocol.hpp"

constexpr std::size_t WINDOW_SIZE = 8;  // pacotes no caminho ao mesmo tempo
constexpr std::size_t BUFFER_SIZE = 50; // mensagens guardadas até a confirmação

/* Go-Back-N
   Envia até 8 pacotes sem esperar resposta. O ACK é cumulativo: o ACK 5 confirma
   o 5 e todos os anteriores, então um ACK perdido é coberto pelo próximo.

   O receptor é simples e só aceita o pacote que vem na ordem. Se o 3 se perde,
   ele descarta o 4, o 5 e os seguintes, mesmo inteiros. Por isso o emissor volta
   e reenvia tudo a partir do 3, o que dá nome ao protocolo.

   Um relógio só basta: ele conta o tempo do pacote mais antigo sem confirmação.
*/
class GoBackNSender : public SenderProtocol{
public:
  explicit GoBackNSender(Network& network);

  [[nodiscard]] bool send(PacketType type, const std::string& text) override;
  void receive(const Packet& packet) override;
  void timeout() override;
  [[nodiscard]] std::size_t pending() const override;

private:
  // Envia o que está guardado e já cabe na janela
  void fill_window();
  // Tira da memória os primeiros pacotes, que já chegaram
  void confirm(std::size_t count);

  Network& network_;
  std::deque<Packet> buffer_; // do mais antigo sem confirmação ao mais novo
  std::size_t in_flight_ = 0; // quantos do começo do buffer já foram enviados
  std::uint32_t next_sequence_ = 1;
};

class GoBackNReceiver : public ReceiverProtocol{
public:
  [[nodiscard]] Reaction receive(const std::optional<Packet>& packet) override;

private:
  std::uint32_t expected_ = 1; // assim o ACK 0 quer dizer que nada chegou ainda
  bool nak_sent_ = false; // já pediu o reenvio do pacote esperado
};
