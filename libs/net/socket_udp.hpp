#pragma once

#include "socket.hpp"

// UDP: cada envio é um pacote solto, sem conexão e sem garantia de entrega.

/// Abre um socket em uma porta livre qualquer, para quem começa a conversa.
[[nodiscard]] Socket open_udp();

/// Abre um socket em uma porta conhecida, para quem espera pacotes.
[[nodiscard]] Socket open_udp(std::uint16_t port);
