"""Os quatro escalonadores de uma antena 5G.

A cada instante a antena tem 12 blocos de recursos (RBs) para dividir entre os
celulares. Um bloco leva 84 símbolos, todos do mesmo celular, e cada símbolo leva
mais bits quanto melhor o sinal (CQI).

MT, BET e PF fazem a mesma divisão e só mudam a ordem de prioridade: o primeiro da
ordem leva todos os blocos que a fila dele consegue usar, o segundo leva o que
sobrou, e assim por diante.
"""
from collections.abc import Sequence

BLOCKS = 12   # RBs por instante
SYMBOLS = 84  # símbolos por RB

# Bits por símbolo para cada CQI de 0 a 15; com CQI 0 não dá para transmitir
BITS_PER_SYMBOL = (0, 2, 2, 2, 2, 4, 4, 4, 4, 6, 6, 6, 6, 8, 8, 8)

# Blocos e bits que cada celular recebeu no instante
Allocation = tuple[list[int], list[int]]


# Quantos símbolos completos a fila consegue encher. Os bits que não completam um
# símbolo ficam para o próximo instante.
def symbols_waiting(queue: int, cqi: int) -> int:
    bits = BITS_PER_SYMBOL[cqi]
    return queue // bits if bits else 0


# RR: um bloco para cada um, em círculo, pulando quem não tem o que enviar.
# Devolve também de quem é a vez, para o próximo instante continuar dali.
def round_robin(queues: Sequence[int], cqis: Sequence[int], turn: int) -> tuple[Allocation, int]:
    count = len(queues)
    blocks = [0] * count
    sent = [0] * count
    for _ in range(BLOCKS):
        for step in range(count):
            ue = (turn + step) % count
            symbols = symbols_waiting(queues[ue] - sent[ue], cqis[ue])
            if symbols > 0:
                break
        else:
            break  # ninguém tem mais nada para enviar
        blocks[ue] += 1
        sent[ue] += min(symbols, SYMBOLS) * BITS_PER_SYMBOL[cqis[ue]]
        turn = (ue + 1) % count
    return (blocks, sent), turn


# Divide os blocos seguindo a prioridade, da maior para a menor. O sorted mantém a
# ordem original nos empates, então o celular de menor número fica na frente.
def by_priority(queues: Sequence[int], cqis: Sequence[int], priorities: Sequence[float]) -> Allocation:
    blocks = [0] * len(queues)
    sent = [0] * len(queues)
    free = BLOCKS
    for ue in sorted(range(len(queues)), key=lambda ue: -priorities[ue]):
        symbols = symbols_waiting(queues[ue], cqis[ue])
        blocks[ue] = min((symbols + SYMBOLS - 1) // SYMBOLS, free)  # divisão arredondada para cima
        sent[ue] = min(symbols, blocks[ue] * SYMBOLS) * BITS_PER_SYMBOL[cqis[ue]]
        free -= blocks[ue]
    return blocks, sent


# MT: primeiro quem tem o melhor sinal
def maximum_throughput(queues: Sequence[int], cqis: Sequence[int]) -> Allocation:
    return by_priority(queues, cqis, cqis)


# BET: primeiro quem recebeu menos até agora, sem olhar o sinal
def blind_equal_throughput(queues: Sequence[int], cqis: Sequence[int], averages: Sequence[float]) -> Allocation:
    return by_priority(queues, cqis, [-average for average in averages])


# PF: o sinal dividido pelo que já recebeu. Quem tem sinal bom vai na frente, mas
# perde a vez conforme recebe.
def proportional_fair(queues: Sequence[int], cqis: Sequence[int], averages: Sequence[float]) -> Allocation:
    # Sem receber nada por muito tempo, a média chega a zero no computador
    return by_priority(queues, cqis, [cqi / max(average, 1e-300) for cqi, average in zip(cqis, averages)])
