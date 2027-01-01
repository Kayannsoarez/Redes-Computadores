# 09 - RAN Scheduler 5G

Uma antena de celular atende 10 aparelhos ao mesmo tempo, mas o espaço no ar é limitado. A cada instante ela decide quem recebe dados. Este lab simula e compara quatro jeitos de decidir.

## O que é dividido

Em cada instante há 12 blocos (RBs), cada um com 84 símbolos, e um bloco inteiro vai para um só celular. Quantos bits cabem em um símbolo depende da qualidade do sinal, o CQI:

| CQI | Bits por símbolo | Bits por bloco |
|---|---|---|
| 1 a 4 | 2 | 168 |
| 5 a 8 | 4 | 336 |
| 9 a 12 | 6 | 504 |
| 13 a 15 | 8 | 672 |

O mesmo bloco rende 4 vezes mais para quem está perto da antena do que para quem está longe. Por isso ser eficiente e ser justo são objetivos que brigam entre si.

## Os quatro algoritmos

| Algoritmo | Quem vai primeiro |
|---|---|
| RR (Round Robin) | um bloco para cada um, em círculo |
| MT (Maximum Throughput) | o maior CQI |
| BET (Blind Equal Throughput) | a menor vazão média R |
| PF (Proportional Fair) | o maior CQI / R |

No MT, no BET e no PF, o primeiro leva todos os blocos que a fila dele consegue usar, o segundo leva o que sobrou, e assim por diante. Nos empates ganha o celular de menor número.

A vazão média R é atualizada a cada instante, com os bits que o celular acabou de receber:

```
R = peso * R + (1 - peso) * bits recebidos
```

O peso diz quanto do passado é lembrado. BET e PF rodam com dois valores:

- **memória curta (0,125):** o valor do enunciado, que esquece o passado em poucos instantes;
- **memória longa (0,99):** lembra uns 100 instantes.

## Resultado

São 1000 instantes, com os mesmos dados para todos. O celular 0 está perto da antena e o 9, na borda. Chegam mais bits do que a antena consegue enviar.

| Algoritmo | Total (bits por instante) | Justiça | Ocupação dos blocos |
|---|---|---|---|
| RR | 5134 | 0,885 | 100% |
| BET, memória curta | 5125 | 0,886 | 100% |
| BET, memória longa | 4250 | 0,999 | 100% |
| MT | 5996 | 0,530 | 86% |
| PF, memória curta | 5117 | 0,887 | 100% |
| PF, memória longa | 5712 | 0,874 | 100% |

A justiça é o índice de Jain: 1 quando todos recebem igual e 0,1 quando um só recebe tudo.

![Vazão média de cada celular em cada algoritmo](charts/throughput.png)

![Fila média de cada celular em cada algoritmo](charts/queue.png)

- **MT** entrega o maior total, mas os celulares 8 e 9 não recebem nada.
- **BET com memória longa** dá quase o mesmo para todos. O custo é o menor total, porque gasta muitos blocos com quem tem sinal ruim.
- **PF com memória longa** fica no meio: o total chega perto do MT e ninguém fica sem nada.
- **Com memória curta, BET e PF viram quase um RR.** Quem acabou de receber vai para o fim da fila, e quem está há alguns instantes sem receber vai para o começo, seja qual for o sinal.

O MT só ganha no total quando a antena está bem cheia. Ele esvazia rápido a fila de quem está perto e depois gasta blocos quase vazios com os poucos bits que chegam. Com metade dos bits chegando, ele teve o menor total dos quatro.

## Arquivos

| Arquivo | O que faz |
|---|---|
| `schedulers.py` | os quatro algoritmos |
| `simulation.py` | gera os dados, simula, mostra as tabelas e desenha os gráficos |
| `charts/` | os gráficos |

## Como rodar

Precisa de Python 3.10 ou mais novo, com numpy e matplotlib:

```
pip install numpy matplotlib
python simulation.py
```

Com `--seed <número>` os dados gerados mudam. A mesma semente dá sempre o mesmo resultado.

## Conferência com os autores

O enunciado do livro vem com dados de entrada e respostas prontas. Se eles estiverem em `third_party/ran_5g/`, na raiz do repositório, a simulação roda os algoritmos com esses dados e compara:

```
Conferência com as respostas dos autores
  RR   6 primeiros instantes iguais, vazão média final igual, fila média final igual
  MT   6 primeiros instantes iguais
  BET  6 primeiros instantes iguais
  PF   6 primeiros instantes iguais
```

Os arquivos não fazem parte deste repositório. Sem eles, a simulação avisa e pula esta parte. Eles estão no [enunciado do lab](https://gaia.cs.umass.edu/kurose_ross/programming/5G_scheduling.pdf): `PA1_CQI.dat`, `PA1_arriving_bits.dat` e as saídas `rr_output`, `mt_output`, `bet_output` e `pf_output`, que aqui precisam terminar em `.txt`.
