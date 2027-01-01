#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "packet.hpp"

// O que separa o protocolo da rede. Os protocolos só decidem o que enviar e
// quando; não sabem que existe um socket UDP por baixo.

/// O que um emissor pode usar da rede.
class Network{
public:
  virtual ~Network() = default;

  virtual void send(const Packet& packet) = 0;

  /// Liga o relógio, ou recomeça a contagem se ele já estava ligado.
  virtual void start_timer() = 0;
  virtual void stop_timer() = 0;
};

/// Lado que envia.
class SenderProtocol{
public:
  virtual ~SenderProtocol() = default;

  /// Aceita uma mensagem nova; devolve false se não cabe mais nenhuma agora.
  [[nodiscard]] virtual bool send(PacketType type, const std::string& text) = 0;

  /// Chegou um ACK ou NAK sem erro.
  virtual void receive(const Packet& packet) = 0;

  /// O relógio chegou ao fim.
  virtual void timeout() = 0;

  /// Mensagens aceitas que o receptor ainda não confirmou.
  [[nodiscard]] virtual std::size_t pending() const = 0;
};

/// O que o receptor faz com um pacote: sempre responde, e às vezes entrega.
struct Reaction{
  Packet reply;
  std::optional<Packet> delivered;
};

/// Lado que recebe.
class ReceiverProtocol{
public:
  virtual ~ReceiverProtocol() = default;

  /// Chegou um pacote; vazio quer dizer que ele veio estragado.
  [[nodiscard]] virtual Reaction receive(const std::optional<Packet>& packet) = 0;
};
