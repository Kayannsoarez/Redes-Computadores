"""Rede ruim entre o emissor e o receptor.

Repassa os pacotes UDP dos dois lados, mas perde, estraga e atrasa parte deles de
propósito. A ordem nunca muda: um pacote não sai antes de outro que entrou
primeiro.
"""
import argparse
import random
import socket
import struct
import time
from collections import deque

Address = tuple[str, int]

HOST = '127.0.0.1'
PACKET = struct.Struct('!BIIH20s')  # tipo, sequência, ack, checksum e texto
DATA, ACK, NAK, END = 1, 2, 3, 4


# Descreve o pacote para mostrar na tela, como "DADOS 3"
def describe(data: bytes) -> str:
    if len(data) != PACKET.size:
        return 'pacote desconhecido'
    kind, sequence, ack, _, _ = PACKET.unpack(data)
    names = {DATA: f'DADOS {sequence}', ACK: f'ACK {ack}', NAK: f'NAK {ack}', END: f'FIM {sequence}'}
    return names.get(kind, 'pacote desconhecido')


# Troca um byte qualquer por outro valor
def corrupt(data: bytes, generator: random.Random) -> bytes:
    changed = bytearray(data)
    changed[generator.randrange(len(changed))] ^= generator.randint(1, 255)
    return bytes(changed)


def run(server: socket.socket, options: argparse.Namespace, totals: dict[str, int]) -> None:
    generator = random.Random(options.seed)
    receiver = (HOST, options.receiver_port)
    sender: Address | None = None
    waiting: deque[tuple[float, bytes, Address]] = deque()  # hora da entrega, pacote e destino

    while True:
        # Entrega o que já está na hora
        now = time.monotonic()
        while waiting and waiting[0][0] <= now:
            _, data, target = waiting.popleft()
            server.sendto(data, target)

        # Espera um pacote novo, no máximo até a próxima entrega
        server.settimeout(max(waiting[0][0] - now, 0.0001) if waiting else 1)
        try:
            data, origin = server.recvfrom(2048)
        except TimeoutError:
            continue

        # O que não veio do receptor é do emissor
        if origin != receiver:
            sender = origin
        target = receiver if origin != receiver else sender
        if not data or target is None:
            continue

        # Os sorteios são sempre os três, para a mesma semente repetir a sequência
        lost = generator.random() < options.loss
        corrupted = generator.random() < options.corruption
        delay = options.delay / 1000 * generator.uniform(0.5, 1.5)

        text = f'{"->" if target == receiver else "<-"} {describe(data)}'
        totals['pacotes'] += 1
        if lost:
            totals['perdidos'] += 1
            print(f'{text}  PERDIDO')
            continue
        if corrupted:
            totals['estragados'] += 1
            data = corrupt(data, generator)
            text += '  ESTRAGADO'
        print(text)

        # Nunca antes do último da fila, para não trocar a ordem
        moment = time.monotonic() + delay
        if waiting:
            moment = max(moment, waiting[-1][0])
        waiting.append((moment, data, target))


def probability(text: str) -> float:
    value = float(text)
    if not 0 <= value <= 1:
        raise ValueError
    return value


def milliseconds(text: str) -> float:
    value = float(text)
    if not 0 <= value <= 10000:
        raise ValueError
    return value


def port(text: str) -> int:
    value = int(text)
    if not 1 <= value <= 65535:
        raise ValueError
    return value


def main() -> None:
    parser = argparse.ArgumentParser(description='Rede que perde, estraga e atrasa pacotes UDP')
    parser.add_argument('--loss', type=probability, default=0, help='chance de perder um pacote, de 0 a 1')
    parser.add_argument('--corruption', type=probability, default=0, help='chance de estragar um pacote, de 0 a 1')
    parser.add_argument('--delay', type=milliseconds, default=20, help='atraso médio em milissegundos')
    parser.add_argument('--seed', type=int, help='semente do sorteio')
    parser.add_argument('--port', type=port, default=9000, help='porta desta rede')
    parser.add_argument('--receiver-port', type=port, default=9001, help='porta do receptor')
    options = parser.parse_args()

    totals = {'pacotes': 0, 'perdidos': 0, 'estragados': 0}
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as server:
        try:
            server.bind((HOST, options.port))
        except OSError as error:
            raise SystemExit(f'Não consegui usar a porta {options.port}: {error.strerror}')
        print(f'Rede na porta {options.port}: perda {options.loss}, corrupção {options.corruption}, atraso {options.delay} ms')
        try:
            run(server, options, totals)
        except KeyboardInterrupt:
            print('\n' + ', '.join(f'{value} {name}' for name, value in totals.items()))


if __name__ == '__main__':
    main()
