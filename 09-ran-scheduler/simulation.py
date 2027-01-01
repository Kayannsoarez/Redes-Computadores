"""Compara os escalonadores RR, MT, BET e PF com os mesmos dados.

Gera o sinal (CQI) e a chegada de bits de 10 celulares em 1000 instantes, roda os
quatro algoritmos, mostra as médias e desenha os gráficos.

BET e PF olham a vazão média de cada celular, e rodam com duas memórias: a curta, do
enunciado, que esquece o passado em poucos instantes, e uma longa.
"""
import argparse
import re
from dataclasses import dataclass
from pathlib import Path

import matplotlib
import numpy as np

matplotlib.use('Agg')  # só grava as imagens, sem abrir janela
import matplotlib.pyplot as plt

import schedulers

UES = 10
INSTANTS = 1000
INITIAL_QUEUE = 500  # bits na fila de cada celular no começo
SHORT = 0.125        # peso do passado na média de vazão, o do enunciado
LONG = 0.99          # com este, a média lembra uns 100 instantes
DEFAULT_SEED = 7

ALGORITHMS = ('RR', 'MT', 'BET', 'PF')

# O que é comparado: algoritmo e peso do passado, que RR e MT não usam
VARIANTS = {
    'RR': ('RR', SHORT),
    'BET curta': ('BET', SHORT),
    'BET longa': ('BET', LONG),
    'MT': ('MT', SHORT),
    'PF curta': ('PF', SHORT),
    'PF longa': ('PF', LONG),
}

FOLDER = Path(__file__).parent
AUTHORS = FOLDER.parent / 'third_party' / 'ran_5g'

# CQI médio de cada celular: o 0 está ao lado da antena e o 9 na borda da área
TYPICAL_CQI = np.array([14, 13, 12, 11, 10, 8, 7, 6, 4, 3])


# O que aconteceu em uma simulação, com uma linha por instante e uma coluna por
# celular. A fila é a que sobrou depois do envio.
@dataclass
class Result:
    blocks: np.ndarray
    sent: np.ndarray
    queues: np.ndarray


# Cria o sinal e a chegada de bits. O sinal varia devagar em volta do valor médio
# de cada celular, como alguém que anda um pouco ou passa atrás de um prédio.
def generate_data(seed: int) -> tuple[np.ndarray, np.ndarray]:
    generator = np.random.default_rng(seed)
    variation = np.zeros(UES)
    cqis = np.zeros((INSTANTS, UES), dtype=int)
    for instant in range(INSTANTS):
        variation = 0.95 * variation + generator.normal(0, 0.5, UES)
        cqis[instant] = np.clip(np.rint(TYPICAL_CQI + variation), 1, 15)
    arriving = generator.integers(600, 1801, (INSTANTS, UES))  # mais do que a antena dá conta
    return cqis, arriving


def simulate(name: str, cqis: np.ndarray, arriving: np.ndarray, weight: float = SHORT) -> Result:
    shape = cqis.shape
    result = Result(np.zeros(shape, int), np.zeros(shape, int), np.zeros(shape, int))
    queues = np.full(shape[1], INITIAL_QUEUE)
    averages = np.ones(shape[1])  # R(0) = 1
    turn = 0                      # de quem é a vez no RR

    for instant in range(shape[0]):
        queues = queues + arriving[instant]
        # Listas comuns do Python são mais rápidas que o numpy para 10 valores
        waiting, signal, past = queues.tolist(), cqis[instant].tolist(), averages.tolist()
        if name == 'RR':
            (blocks, sent), turn = schedulers.round_robin(waiting, signal, turn)
        elif name == 'MT':
            blocks, sent = schedulers.maximum_throughput(waiting, signal)
        elif name == 'BET':
            blocks, sent = schedulers.blind_equal_throughput(waiting, signal, past)
        else:
            blocks, sent = schedulers.proportional_fair(waiting, signal, past)

        queues = queues - sent
        averages = weight * averages + (1 - weight) * np.array(sent)
        result.blocks[instant], result.sent[instant], result.queues[instant] = blocks, sent, queues
    return result


# Índice de justiça de Jain: 1 quando todos recebem igual e 1/n quando um só
# recebe tudo
def fairness(values: np.ndarray) -> float:
    return values.sum() ** 2 / (len(values) * (values ** 2).sum())


def show_table(title: str, results: dict[str, np.ndarray]) -> None:
    print(f'\n{title}')
    print('  celular' + ''.join(f'{name:>11}' for name in results))
    for ue in range(UES):
        print(f'{ue:>9}' + ''.join(f'{values[ue]:>11.0f}' for values in results.values()))


# Mostra também quanto dos blocos foi ocupado de verdade: um bloco com poucos
# símbolos gasta o mesmo espaço que um cheio
def show_summary(results: dict[str, Result], cqis: np.ndarray, offered: float) -> None:
    bits = np.array(schedulers.BITS_PER_SYMBOL)[cqis] * schedulers.SYMBOLS  # bits de um bloco cheio
    print('\nResumo')
    print('  algoritmo   total (bits/instante)   justiça   ocupação dos blocos')
    for name, result in results.items():
        throughput = result.sent.mean(axis=0)
        used = result.sent.sum() / (result.blocks * bits).sum()
        print(f'  {name:<10}{throughput.sum():>23.0f}{fairness(throughput):>10.3f}{used:>21.0%}')
    print(f'  Chegam em média {offered:.0f} bits por instante, mais do que a antena consegue enviar.')


# Um quadro por variante, todos na mesma escala. A linha é a média dos 10
# celulares: quanto mais as barras acompanham a linha, mais justa a divisão.
def draw_chart(results: dict[str, np.ndarray], title: str, label: str, path: Path) -> None:
    ink, muted, grid = '#0b0b0b', '#52514e', '#e1e0d9'
    figure, axes = plt.subplots(2, 3, figsize=(11, 6), sharex=True, sharey=True, facecolor='#fcfcfb')
    for axis, (name, values) in zip(axes.flat, results.items()):
        axis.set_facecolor('#fcfcfb')
        axis.bar(range(UES), values, width=0.7, color='#2a78d6', zorder=2)
        axis.axhline(values.mean(), color=muted, linewidth=1.2, linestyle=(0, (4, 3)), zorder=3)
        axis.set_title(name.replace(' ', ', memória '), loc='left', fontsize=10, color=ink)
        axis.set_title(f'média {format_number(values.mean())}', loc='right', fontsize=9, color=muted)
        axis.set_xticks(range(UES))
        axis.yaxis.set_major_formatter(lambda value, _: format_number(value))
        axis.grid(axis='y', color=grid, linewidth=0.8, zorder=0)
        axis.tick_params(colors=muted, length=0, labelsize=9)
        for side in ('top', 'right', 'left'):
            axis.spines[side].set_visible(False)
        axis.spines['bottom'].set_color('#c3c2b7')
    figure.suptitle(title, x=0.01, ha='left', fontsize=13, color=ink)
    figure.supxlabel('celular (0 é o mais perto da antena, 9 o mais longe)', fontsize=9, color=muted)
    figure.supylabel(label, fontsize=9, color=muted)
    figure.tight_layout()
    path.parent.mkdir(exist_ok=True)
    figure.savefig(path, dpi=130)
    plt.close(figure)


# 1234567 vira 1.234.567
def format_number(value: float) -> str:
    return f'{value:,.0f}'.replace(',', '.')


# Lê as linhas de um campo nos arquivos de resposta dos autores, uma por instante
def read_answer(text: str, field: str) -> np.ndarray:
    lines = re.findall(re.escape(field) + r'\s*:((?:\s+\d+)+)[ \t]*$', text, re.MULTILINE)
    return np.array([[int(value) for value in line.split()] for line in lines])


# Roda os algoritmos com os dados dos autores e compara com as respostas deles:
# os primeiros instantes dos quatro e as médias finais do RR. Os arquivos não
# fazem parte do repositório, então sem eles esta parte é pulada.
def check_authors() -> bool:
    names = ['PA1_CQI.dat', 'PA1_arriving_bits.dat', *(f'{name.lower()}_output.txt' for name in ALGORITHMS)]
    missing = [name for name in names if not (AUTHORS / name).is_file()]
    if missing:
        print(f'Conferência pulada: faltam arquivos em third_party/ran_5g ({", ".join(missing)})')
        return True

    # A primeira coluna é o número do instante
    cqis = np.loadtxt(AUTHORS / names[0], delimiter=',', dtype=int)[:, 1:]
    arriving = np.loadtxt(AUTHORS / names[1], delimiter=',', dtype=int)[:, 1:]
    right = True
    print('Conferência com as respostas dos autores')
    for name in ALGORITHMS:
        result = simulate(name, cqis, arriving)
        text = (AUTHORS / f'{name.lower()}_output.txt').read_text()
        before_sending = (result.queues + result.sent).mean(axis=0)  # a fila média deles é a de antes do envio
        pairs = [
            (read_answer(text, "# RB's assigned to each UE"), result.blocks),
            (read_answer(text, '#bits sent by each UE this time'), result.sent),
            (read_answer(text, '#bits in UE q (after send)'), result.queues),
        ]
        instants = len(pairs[0][0])
        equal = instants > 0 and all(np.array_equal(answer, ours[:instants]) for answer, ours in pairs)
        message = f'{instants} primeiros instantes {"iguais" if equal else "DIFERENTES"}'

        averages = [
            ('vazão', read_answer(text, 'Average throughput per UE'), result.sent.mean(axis=0)),
            ('fila', read_answer(text, 'Average UE queue length in bits'), before_sending),
        ]
        for label, answer, ours in averages:
            if len(answer):  # só o arquivo do RR traz as médias
                same = np.array_equal(answer[0], ours.astype(int))
                message += f', {label} média final {"igual" if same else "DIFERENTE"}'
                equal = equal and same
        print(f'  {name:<4} {message}')
        right = right and equal
    return right


def main() -> None:
    parser = argparse.ArgumentParser(description='Compara escalonadores de uma antena 5G')
    parser.add_argument('--seed', type=int, default=DEFAULT_SEED, help='semente dos dados gerados')
    options = parser.parse_args()
    if options.seed < 0:
        parser.error('a semente não pode ser negativa')

    right = check_authors()

    cqis, arriving = generate_data(options.seed)
    results = {title: simulate(name, cqis, arriving, weight) for title, (name, weight) in VARIANTS.items()}
    throughputs = {name: result.sent.mean(axis=0) for name, result in results.items()}
    queues = {name: result.queues.mean(axis=0) for name, result in results.items()}

    print(f'\nDados gerados com a semente {options.seed}')
    show_table('Vazão média (bits por instante)', throughputs)
    show_table('Fila média (bits)', queues)
    show_summary(results, cqis, arriving.sum(axis=1).mean())

    draw_chart(throughputs, 'Vazão média de cada celular', 'bits por instante', FOLDER / 'charts' / 'throughput.png')
    draw_chart(queues, 'Fila média de cada celular', 'bits', FOLDER / 'charts' / 'queue.png')
    print('\nGráficos gravados em charts/')
    if not right:
        raise SystemExit('O resultado não bate com o dos autores')


if __name__ == '__main__':
    main()
