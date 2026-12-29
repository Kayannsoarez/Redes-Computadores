#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "socket.hpp"

inline constexpr std::size_t MAX_NAME = 255;
inline constexpr int MIN_NUMBER = 1;
inline constexpr int MAX_NUMBER = 100;

/// O que o cliente e o servidor trocam: o nome e o número de quem envia.
struct Message{
  std::string name;
  std::int32_t number;
};

/// Diz se o número está na faixa aceita, de 1 a 100.
[[nodiscard]] bool is_valid(int number);

/// Converte o texto inteiro em número; devolve vazio se sobrar qualquer letra.
[[nodiscard]] std::optional<int> parse_int(std::string_view text);

/// Lê uma porta, que neste lab precisa ser maior que 5000.
[[nodiscard]] std::optional<int> parse_port(std::string_view text);

/**
 * @brief Envia a mensagem no formato do lab.
 *
 * O tamanho do nome vai na frente (2 bytes), depois o nome e o número (4 bytes).
 * É pelo tamanho que o receptor sabe onde a mensagem termina.
 */
void send_message(const Socket& socket, const Message& message);

/**
 * @brief Recebe uma mensagem inteira.
 *
 * @return vazio se o outro lado fechou a conexão antes de completar.
 */
[[nodiscard]] std::optional<Message> receive_message(const Socket& socket);
