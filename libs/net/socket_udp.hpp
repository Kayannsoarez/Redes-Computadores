#pragma once

#include <cstddef>

#include "socket.hpp"

// UDP: cada envio é um pacote solto, sem conexão e sem garantia de entrega.

/// Abre um socket em uma porta livre qualquer, para quem começa a conversa.
[[nodiscard]] Socket open_udp();

/// Abre um socket em uma porta conhecida, para quem espera pacotes.
[[nodiscard]] Socket open_udp(std::uint16_t port);

/// Envia um pacote.
void send_packet(const Socket& socket, const Address& to, std::span<const std::uint8_t> data);

/**
 * @brief Espera um pacote e guarda em from o endereço de quem enviou.
 *
 * Um pacote maior que o buffer chega cortado.
 *
 * @return o tamanho do pacote, ou vazio se o prazo do socket acabou.
 */
[[nodiscard]] std::optional<std::size_t> receive_packet(const Socket& socket, std::span<std::uint8_t> buffer, Address& from);
