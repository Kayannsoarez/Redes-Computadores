#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Pacote dos dois protocolos: tipo (1 byte), sequência (4), ack (4),
// checksum (2) e texto (20).

constexpr std::size_t TEXT_SIZE = 20;
constexpr std::size_t PACKET_SIZE = 31;

enum class PacketType : std::uint8_t{
  DATA = 1, ///< leva uma mensagem
  ACK = 2,  ///< ack é o último pacote que chegou certo
  NAK = 3,  ///< chegou um pacote estragado; ack é o que o receptor espera
  END = 4   ///< não há mais mensagens; é numerado e confirmado como os dados
};

struct Packet{
  PacketType type;
  std::uint32_t sequence;
  std::uint32_t ack;
  std::string text;
};

/// Monta os bytes do pacote, com o checksum calculado sobre todos os campos.
[[nodiscard]] std::vector<std::uint8_t> write_packet(const Packet& packet);

/// Lê um pacote; devolve vazio se ele chegou estragado.
[[nodiscard]] std::optional<Packet> read_packet(std::span<const std::uint8_t> data);

/// Descreve o pacote para mostrar na tela, como "ACK 3".
[[nodiscard]] std::string to_text(const Packet& packet);
