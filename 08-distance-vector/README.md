# 08 - Distance-Vector

Quatro roteadores que descobrem sozinhos o melhor caminho para cada destino. Nenhum deles conhece a rede inteira: cada um só conversa com os vizinhos. É a ideia do protocolo RIP.

```
      1
  0 ----- 1
  | \     |
 7|  \3   |1
  |   \   |
  3 ----- 2
      2
```

## Como funciona

1. No começo, cada roteador só sabe o custo até os vizinhos. O que ele não conhece vale 999, o "infinito".
2. Ele conta aos vizinhos quanto custa chegar em cada destino por ele.
3. Quem recebe refaz a conta, chamada de Bellman-Ford:

   > custo até o destino = menor valor de (custo até o vizinho + custo do vizinho até lá)

4. Se algum custo mudou, ele avisa os vizinhos. Se nada mudou, fica quieto.

Quando ninguém tem novidade, as mensagens param e todos já têm a melhor rota. Do 0 ao 3, por exemplo, a ligação direta custa 7, mas por `0 → 1 → 2 → 3` custa 1 + 1 + 2 = 4.

Cada roteador é um processo separado em C++, e os avisos vão por UDP. O `simulation.py` liga os quatro, muda o custo de uma ligação no meio e compara o resultado com o algoritmo de Dijkstra, que conhece a rede inteira.

## Boa notícia corre, má notícia se arrasta

Quando um custo diminui, a novidade se espalha rápido. Quando aumenta, pode demorar. Nesta outra rede, a ligação 0-1 sobe de 4 para 60:

```
    4
 0 --- 1
  \    |
 50\   |1
    \  |
     \ |
       2
```

1. O roteador 1 perde o caminho direto, mas lembra que o 2 disse "chego no 0 com custo 5".
2. Ele não sabe que esse caminho do 2 passava por ele mesmo. Então passa a ir pelo 2, com custo 6.
3. O 2 ouve 6 e corrige o seu para 7. O 1 corrige para 8, e assim por diante, até o custo passar de 50 e a ligação direta 0-2 valer a pena.

O **poisoned reverse** evita isso: se a minha rota até um destino passa por você, eu digo a você que não chego lá. Mensagens trocadas depois que o custo sobe:

| Rede | Sem poisoned reverse | Com poisoned reverse |
|---|---|---|
| quadrado, 0-1 de 1 para 20 | 12 | 10 |
| triângulo, 0-1 de 4 para 60 | 96 | 7 |

Ele resolve o engano entre dois roteadores. Em círculos com três ou mais, o problema ainda pode acontecer.

## Formato da mensagem

| Campo | Tamanho |
|---|---|
| quem envia | 2 bytes |
| quem recebe | 2 bytes |
| custo até os nós 0, 1, 2 e 3 | 2 bytes cada |

## Arquivos

| Arquivo | O que faz |
|---|---|
| `router.cpp` | um roteador |
| `simulation.py` | liga os quatro, muda os custos e confere as tabelas |

O socket vem da [libs/net](../libs/net).

## Como rodar

Compile (veja o README da raiz) e rode em `08-distance-vector`:

```
python3 simulation.py
```

| Opção | O que faz |
|---|---|
| `--poisoned-reverse` | liga o poisoned reverse |
| `--triangle` | usa a rede em triângulo |
| `--router <caminho>` | usa um programa `router` de outra pasta de compilação |
| `--port <porta>` | troca a porta do roteador 0; os outros usam as seguintes (padrão 10000) |

## Exemplo de saída

A parte em que a ligação 0-1 sobe de 1 para 20. O número entre colchetes é o roteador:

```
== A ligação 0-1 sobe de 1 para 20
[0] ligação com 1 agora custa 20
[0] custos agora: 0 4 3 5
[0] enviei para 1: 0 4 3 5
...
[3] custos agora: 5 3 2 0
[3] enviei para 0: 5 3 2 0
[3] enviei para 2: 5 3 2 0

  de \ para           0           1           2           3
          0           0   4 (via 2)   3 (via 2)   5 (via 2)
          1   4 (via 2)           0   1 (via 2)   3 (via 2)
          2   3 (via 0)   1 (via 1)           0   2 (via 3)
          3   5 (via 2)   3 (via 2)   2 (via 2)           0

  12 mensagens, igual ao Dijkstra
```

A ordem dos eventos muda a cada execução, porque os quatro processos rodam ao mesmo tempo. No início, até o número de mensagens varia. As tabelas finais são sempre as mesmas.
