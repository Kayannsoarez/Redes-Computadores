#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <netinet/in.h>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// Parte comum a todos os tipos de socket. As funções lançam std::system_error
// quando o sistema devolve erro.

/**
 * @brief Dono de um socket (RAII).
 *
 * O socket fecha sozinho quando a variável sai de escopo, mesmo que uma exceção
 * interrompa a função no meio. Não pode ser copiado, só movido, para que dois
 * objetos nunca fechem o mesmo socket.
 */
class Socket{
public:
  explicit Socket(int fd);
  ~Socket();

  Socket(Socket&& other) noexcept;
  Socket& operator=(Socket&& other) noexcept;
  Socket(const Socket&) = delete;
  Socket& operator=(const Socket&) = delete;

  /// Número do socket no sistema operacional.
  [[nodiscard]] int fd() const;

  /// Fecha antes da hora; chamar de novo não faz nada.
  void close();

private:
  int fd_;
};

/// Endereço de um programa na rede: o IP da máquina e a porta.
struct Address{
  std::string ip;
  std::uint16_t port;

  bool operator==(const Address&) const = default;
};

/// Descobre o endereço a partir de um IP ou de um nome, como "localhost".
[[nodiscard]] Address resolve(const std::string& host, std::uint16_t port);

/// Descobre o nome de um IP (DNS reverso); devolve vazio se ele não tem nome.
[[nodiscard]] std::optional<std::string> find_name(const Address& address);

/// Escreve o endereço como "ip:porta".
[[nodiscard]] std::string to_text(const Address& address);

/// Converte para o formato que o sistema usa.
[[nodiscard]] sockaddr_in to_system(const Address& address);

/// Converte do formato que o sistema usa.
[[nodiscard]] Address from_system(const sockaddr_in& address);

/// Cria um socket IPv4 do tipo pedido, como SOCK_STREAM ou SOCK_DGRAM.
[[nodiscard]] Socket open_socket(int type, int protocol = 0);

/// Reserva a porta para este programa, em todas as placas de rede.
void bind_port(const Socket& socket, std::uint16_t port);

/// Limita o tempo de espera de cada recebimento.
void set_receive_timeout(const Socket& socket, std::chrono::microseconds timeout);

/// Envia um pacote solto (UDP ou ICMP).
void send_packet(const Socket& socket, const Address& to, std::span<const std::uint8_t> data);

/**
 * @brief Espera um pacote e guarda em from o endereço de quem enviou.
 *
 * Um pacote maior que o buffer chega cortado.
 *
 * @return o tamanho do pacote, ou vazio se o prazo do socket acabou.
 */
[[nodiscard]] std::optional<std::size_t> receive_packet(const Socket& socket, std::span<std::uint8_t> buffer, Address& from);

/// Lê um número de 2 bytes em ordem de rede, com o mais significativo primeiro.
[[nodiscard]] std::uint16_t read_u16(std::span<const std::uint8_t> data, std::size_t position);

/// Escreve um número de 2 bytes em ordem de rede.
void write_u16(std::span<std::uint8_t> data, std::size_t position, std::uint16_t value);

/// Calcula o checksum da internet. Em um pacote que já tem o checksum, dá 0.
[[nodiscard]] std::uint16_t checksum(std::span<const std::uint8_t> data);

/// Transforma o errno da última chamada em exceção.
[[noreturn]] void throw_error(const char* action);

/// Converte o texto inteiro em número; devolve vazio se sobrar qualquer letra.
[[nodiscard]] std::optional<int> parse_int(std::string_view text);

/// Lê uma porta de minimum até 65535.
[[nodiscard]] std::optional<std::uint16_t> parse_port(std::string_view text, int minimum = 1);
