#pragma once

#include <vector>

#include "socket.hpp"

// ICMP: as mensagens de controle da rede. Não tem porta: o identificador e a
// sequência dizem de qual programa e de qual pedido é cada resposta.

constexpr std::uint8_t ICMP_ECHO_REPLY = 0;
constexpr std::uint8_t ICMP_UNREACHABLE = 3;
constexpr std::uint8_t ICMP_ECHO_REQUEST = 8;
constexpr std::uint8_t ICMP_TTL_EXPIRED = 11;

/// Mensagem ICMP que chegou, já separada em campos.
struct IcmpMessage{
  std::uint8_t type;
  std::uint8_t code;
  std::uint16_t id;
  std::uint16_t sequence;
  std::uint8_t ttl;               ///< quanto sobrou do TTL quando o pacote chegou
  std::vector<std::uint8_t> data; ///< conteúdo do echo; vazio nas mensagens de erro
};

/// Abre um socket raw, que recebe todo o ICMP da máquina. Precisa de sudo.
[[nodiscard]] Socket open_icmp();

/// Define por quantos roteadores os próximos pacotes podem passar, de 1 a 255.
void set_ttl(const Socket& socket, int ttl);

/// Calcula o checksum da internet. Em um pacote que já tem o checksum, dá 0.
[[nodiscard]] std::uint16_t checksum(std::span<const std::uint8_t> data);

/// Monta um echo request, a pergunta do ping.
[[nodiscard]] std::vector<std::uint8_t> make_echo_request(std::uint16_t id, std::uint16_t sequence, std::span<const std::uint8_t> data);

/**
 * @brief Lê um pacote recebido pelo socket raw, que vem com o cabeçalho IP.
 *
 * Uma mensagem de erro (tipos 3 e 11) traz dentro dela o começo do pacote que
 * causou o erro. Nesse caso, id e sequence são os do echo request original.
 *
 * @return a mensagem, ou vazio se o pacote está cortado, corrompido ou não
 *         serve para um ping.
 */
[[nodiscard]] std::optional<IcmpMessage> read_icmp(std::span<const std::uint8_t> packet);

/// Explica uma mensagem de erro, como "host inalcançável".
[[nodiscard]] std::string describe_error(const IcmpMessage& message);
