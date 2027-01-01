"""Liga os quatro roteadores, espera eles acharem as rotas e confere o resultado.

Cada roteador é um processo separado. Esta simulação manda comandos pela entrada
padrão deles e lê os eventos pela saída. A conferência usa o Dijkstra, que
conhece a rede inteira, ao contrário dos roteadores.
"""
import argparse
import heapq
import queue
import subprocess
import sys
import threading
import time
from pathlib import Path

NODES = 4
INFINITE = 999
TIMEOUT = 10  # segundos para a rede se acalmar
DEFAULT_ROUTER = Path(__file__).parent.parent / 'build' / '08-distance-vector' / 'router'

# Custo de cada ligação direta
Links = dict[tuple[int, int], int]
LINKS: Links = {(0, 1): 1, (0, 2): 3, (0, 3): 7, (1, 2): 1, (2, 3): 2}
NEW_COST = 20  # quanto a ligação 0-1 passa a custar no meio da simulação

# Rede em que o poisoned reverse faz muita diferença; o roteador 3 fica isolado
TRIANGLE: Links = {(0, 1): 4, (0, 2): 50, (1, 2): 1}
TRIANGLE_NEW_COST = 60


# Um processo roteador. Uma thread lê a saída dele: os eventos vão para a tela e
# as respostas dos comandos vão para a fila.
class Router:
    def __init__(self, command: list[str], node: int) -> None:
        self.node = node
        self.answers: queue.Queue[str] = queue.Queue()
        self.process = subprocess.Popen(
            command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding='utf-8'
        )
        self.thread = threading.Thread(target=self.read_output, daemon=True)
        self.thread.start()

    def read_output(self) -> None:
        for line in self.process.stdout:
            line = line.rstrip()
            if line == 'pronto' or line.startswith('status '):
                self.answers.put(line)
            else:
                print(f'[{self.node}] {line}\n', end='', flush=True)
        self.answers.put('')  # o processo terminou

    def send(self, command: str) -> None:
        self.process.stdin.write(command + '\n')
        self.process.stdin.flush()

    def wait_answer(self) -> str:
        try:
            answer = self.answers.get(timeout=TIMEOUT)
        except queue.Empty:
            answer = ''
        if not answer:
            raise RuntimeError(f'o roteador {self.node} parou de responder')
        return answer

    def status(self) -> list[int]:
        self.send('status')
        return [int(value) for value in self.wait_answer().split()[1:]]

    # Sem a entrada padrão, o roteador termina sozinho
    def close(self) -> None:
        try:
            self.process.stdin.close()
        except OSError:
            pass  # o processo já tinha terminado
        try:
            self.process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()
        self.thread.join()


def link_cost(links: Links, a: int, b: int) -> int:
    if a == b:
        return 0
    return links.get((min(a, b), max(a, b)), INFINITE)


# Menor custo de um nó até todos os outros
def dijkstra(links: Links, source: int) -> list[int]:
    costs = [INFINITE] * NODES
    costs[source] = 0
    waiting = [(0, source)]
    while waiting:
        cost, node = heapq.heappop(waiting)
        if cost > costs[node]:
            continue
        for other in range(NODES):
            total = cost + link_cost(links, node, other)
            if total < costs[other]:
                costs[other] = total
                heapq.heappush(waiting, (total, other))
    return costs


# Espera a rede se acalmar e devolve o estado de cada roteador. Perguntar uma vez
# não basta: uma mensagem pode mudar de mãos entre uma pergunta e outra. Se duas
# rodadas seguidas dão o mesmo resultado, com tudo que foi enviado já recebido,
# não há mensagem no caminho e ninguém tem mais nada a dizer.
def wait_calm(routers: list[Router]) -> list[list[int]]:
    deadline = time.monotonic() + TIMEOUT
    previous = None
    while time.monotonic() < deadline:
        states = [router.status() for router in routers]
        sent = sum(state[0] for state in states)
        received = sum(state[1] for state in states)
        if sent == received and states == previous:
            return states
        previous = states
        time.sleep(0.02)
    raise RuntimeError('os roteadores não pararam de trocar mensagens')


def show_table(costs: list[list[int]], hops: list[list[int]]) -> None:
    print('\n  de \\ para' + ''.join(f'{node:>12}' for node in range(NODES)))
    for node in range(NODES):
        cells = []
        for cost, hop in zip(costs[node], hops[node]):
            text = '-' if cost >= INFINITE else str(cost)
            cells.append(text if hop < 0 else f'{text} (via {hop})')
        print(f'{node:>11}' + ''.join(f'{cell:>12}' for cell in cells))


# Espera a rede se acalmar, mostra a tabela e compara com o Dijkstra. Devolve se
# está certa e quantas mensagens os roteadores já trocaram.
def check(routers: list[Router], links: Links, already_sent: int) -> tuple[bool, int]:
    states = wait_calm(routers)
    sent = sum(state[0] for state in states)
    costs = [state[2::2] for state in states]
    hops = [state[3::2] for state in states]

    show_table(costs, hops)
    right = costs == [dijkstra(links, node) for node in range(NODES)]
    print(f'\n  {sent - already_sent} mensagens, {"igual ao" if right else "DIFERENTE do"} Dijkstra')
    return right, sent


def change_link(routers: list[Router], links: Links, a: int, b: int, cost: int) -> None:
    links[(a, b)] = cost
    routers[a].send(f'cost {b} {cost}')
    routers[b].send(f'cost {a} {cost}')


def simulate(routers: list[Router], links: Links, new_cost: int) -> bool:
    old_cost = links[(0, 1)]

    # Todos precisam estar com a porta aberta antes do primeiro envio, senão uma
    # mensagem poderia chegar antes do roteador e se perder
    for router in routers:
        router.wait_answer()

    print('== Início: cada roteador só conhece os vizinhos', flush=True)
    for router in routers:
        router.send('start')
    first, sent = check(routers, links, 0)

    print(f'\n== A ligação 0-1 sobe de {old_cost} para {new_cost}', flush=True)
    change_link(routers, links, 0, 1, new_cost)
    second, sent = check(routers, links, sent)

    print(f'\n== A ligação 0-1 volta para {old_cost}', flush=True)
    change_link(routers, links, 0, 1, old_cost)
    third, _ = check(routers, links, sent)
    return first and second and third


def main() -> None:
    parser = argparse.ArgumentParser(description='Simula quatro roteadores com vetor de distâncias')
    parser.add_argument('--poisoned-reverse', action='store_true', help='liga o poisoned reverse')
    parser.add_argument('--triangle', action='store_true', help='usa a rede em triângulo')
    parser.add_argument('--router', type=Path, default=DEFAULT_ROUTER, help='caminho do programa router')
    parser.add_argument('--port', type=int, default=10000, help='porta do roteador 0; os outros usam as seguintes')
    options = parser.parse_args()
    if not options.router.is_file():
        sys.exit(f'Não achei o programa {options.router}. Compile antes ou use --router')

    links = dict(TRIANGLE if options.triangle else LINKS)
    routers: list[Router] = []
    right = False
    try:
        for node in range(NODES):
            costs = [str(link_cost(links, node, other)) for other in range(NODES)]
            command = [str(options.router.resolve()), str(node), str(options.port), *costs]
            if options.poisoned_reverse:
                command.append('poisoned')
            routers.append(Router(command, node))
        right = simulate(routers, links, TRIANGLE_NEW_COST if options.triangle else NEW_COST)
    except (RuntimeError, OSError) as error:
        print(f'Erro: {error}')
    except KeyboardInterrupt:
        print('Interrompido.')
    finally:
        for router in routers:
            router.close()
    sys.exit(0 if right else 1)


if __name__ == '__main__':
    main()
