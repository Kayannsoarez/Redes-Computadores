#pragma once

#include "protocol.hpp"

/* Bit alternado
   Envia um pacote e só passa para o próximo depois do ACK. Como há um pacote por
   vez, basta numerar com 1 e 0: o número só precisa dizer se o pacote é novo ou
   se é repetição do anterior.

   A repetição acontece quando o ACK se perde. O emissor reenvia sem saber que o
   pacote tinha chegado, e o receptor reconhece o número repetido, não entrega de
   novo e confirma outra vez.

   Só funciona em uma rede que não troca a ordem. Um ACK 0 antigo que chegasse
   muito depois pareceria o ACK do próximo pacote 0.
*/
class AlternatingBitSender : public SenderProtocol{
public:
  explicit AlternatingBitSender(Network& network);

  [[nodiscard]] bool send(PacketType type, const std::string& text) override;
  void receive(const Packet& packet) override;
  void timeout() override;
  [[nodiscard]] std::size_t pending() const override;

private:
  Network& network_;
  Packet current_{};
  std::uint32_t sequence_ = 1;
  bool waiting_ = false; // há um pacote sem confirmação
};

class AlternatingBitReceiver : public ReceiverProtocol{
public:
  [[nodiscard]] Reaction receive(const std::optional<Packet>& packet) override;

private:
  std::uint32_t expected_ = 1;
};
