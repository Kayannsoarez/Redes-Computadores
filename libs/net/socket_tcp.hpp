#pragma once

#include "socket.hpp"

// TCP: existe uma conexão, e os bytes chegam todos e na ordem.

/// Abre um socket que espera conexões na porta.
[[nodiscard]] Socket listen_tcp(std::uint16_t port);

/// Espera um cliente e guarda o endereço dele em address.
[[nodiscard]] Socket accept_tcp(const Socket& server, Address& address);

/// Conecta em um servidor.
[[nodiscard]] Socket connect_tcp(const Address& address);

/// Envia todos os bytes, mesmo que o sistema aceite só uma parte por vez.
void send_all(const Socket& socket, std::span<const std::uint8_t> data);

/**
 * @brief Lê até encher o buffer.
 *
 * O TCP é um fluxo de bytes: um recv pode trazer só uma parte do que foi enviado.
 *
 * @return false se o outro lado fechou a conexão antes de completar.
 */
[[nodiscard]] bool receive_all(const Socket& socket, std::span<std::uint8_t> buffer);
