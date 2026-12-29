#pragma once

#include <chrono>
#include <cstdint>
#include <span>
#include <string>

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

// As funções abaixo lançam std::system_error quando o sistema devolve erro.

/// Abre um socket TCP que espera conexões na porta.
[[nodiscard]] Socket listen_on(std::uint16_t port);

/// Espera um cliente e guarda o endereço dele em address, como "ip:porta".
[[nodiscard]] Socket accept_client(const Socket& server, std::string& address);

/// Conecta em um servidor pelo IP ou pelo nome.
[[nodiscard]] Socket connect_to(const std::string& host, std::uint16_t port);

/// Limita o tempo de espera de cada recebimento.
void set_receive_timeout(const Socket& socket, std::chrono::milliseconds timeout);

/// Envia todos os bytes, mesmo que o sistema aceite só uma parte por vez.
void send_all(const Socket& socket, std::span<const std::uint8_t> data);

/**
 * @brief Lê até encher o buffer.
 *
 * O TCP é um fluxo de bytes: um recv pode trazer só uma parte do que foi enviado.
 *
 * @return false se o outro lado fechou a conexão antes de completar.
 */
[[nodiscard]] bool receive_exactly(const Socket& socket, std::span<std::uint8_t> buffer);
