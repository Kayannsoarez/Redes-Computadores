# 07 - Reliable Transport

Dois protocolos de transporte confiável feitos em cima do UDP. Todas as mensagens chegam completas, na ordem e sem repetição, mesmo com uma rede que perde e estraga pacotes. É o mesmo trabalho que o TCP faz.

```
sender (C++)  <-- UDP -->  network.py  <-- UDP -->  receiver (C++)
```

O `network.py` fica no meio e faz o papel da rede ruim: perde, estraga e atrasa pacotes nos dois sentidos, mas nunca troca a ordem.

## Os dois protocolos

| | Bit alternado (`abp`) | Go-Back-N (`gbn`) |
|---|---|---|
| pacotes no caminho | 1 | até 8 |
| numeração | 1, 0, 1, 0... | 1, 2, 3, 4... |
| o que reenvia | o pacote que falhou | todos a partir do que falhou |
| mensagens guardadas | 1 | até 50 |

Cada problema da rede tem uma defesa:

| Problema | Como é percebido | O que acontece |
|---|---|---|
| pacote estragado | o checksum não confere | o receptor responde NAK, e o emissor reenvia |
| pacote perdido | o relógio de 200 ms acaba | o emissor reenvia |
| ACK perdido ou estragado | o relógio acaba | o emissor reenvia, e o receptor reconhece o repetido pelo número e não entrega de novo |

No Go-Back-N o ACK é cumulativo: o ACK 5 confirma o 5 e todos os anteriores. Por isso um ACK perdido muitas vezes nem faz falta, porque o próximo cobre.

## Formato do pacote

| Campo | Tamanho |
|---|---|
| tipo: dados, ACK, NAK ou fim | 1 byte |
| sequência | 4 bytes |
| ACK | 4 bytes |
| checksum de todos os campos | 2 bytes |
| texto | 20 bytes |

## Como termina

Depois da última mensagem, o emissor envia um pacote FIM, confirmado como os outros. O receptor ainda espera 3 segundos antes de sair, para o caso de o último ACK se perder e o FIM chegar de novo.

Se nada for confirmado depois de 50 esgotamentos do relógio (cerca de 10 segundos), o emissor desiste.

## Arquivos

| Arquivo | O que faz |
|---|---|
| `network.py` | a rede ruim |
| `sender.cpp` e `receiver.cpp` | os dois programas, com a parte de UDP e do relógio |
| `protocol.hpp` | o que separa os protocolos da rede: eles só conhecem `send`, `start_timer` e `stop_timer` |
| `alternating_bit.hpp` e `.cpp` | o bit alternado |
| `go_back_n.hpp` e `.cpp` | o Go-Back-N |
| `packet.hpp` e `.cpp` | montam e leem o pacote |

O socket e o checksum vêm da [libs/net](../libs/net).

## Como rodar

Compile (veja o README da raiz) e abra três terminais. O primeiro em `07-reliable-transport`, e os outros dois em `build/07-reliable-transport`:

```
python3 network.py --loss 0.2 --corruption 0.1 --delay 20 --seed 3
./receiver <abp|gbn> [porta]
./sender <abp|gbn> [mensagens] [porta da rede]
```

O emissor e o receptor precisam usar o mesmo protocolo. O padrão é de 20 mensagens, com a rede na porta 9000 e o receptor na 9001. Sem opções, a rede não perde nem estraga nada.

O `--delay` é o atraso médio em milissegundos, em cada sentido. Com mais de 60, a resposta pode demorar mais que o relógio: tudo continua chegando certo, mas com reenvios à toa.

A rede continua ligada para outros testes. O receptor termina sozinho e precisa ser aberto de novo a cada envio.

## Exemplo de saída

Com `gbn`, 5 mensagens e a rede do comando acima, o começo no emissor:

```
-> DADOS 1 "Mensagem 1"
-> DADOS 2 "Mensagem 2"
-> DADOS 3 "Mensagem 3"
-> DADOS 4 "Mensagem 4"
-> DADOS 5 "Mensagem 5"
-> FIM 6
<- ACK 1
<- resposta estragada, ignoro
<- ACK 2
Tempo esgotado, reenvio
-> DADOS 3 "Mensagem 3"
-> DADOS 4 "Mensagem 4"
-> DADOS 5 "Mensagem 5"
-> FIM 6
```

O mesmo trecho no receptor. O pacote 3 se perdeu, então ele descarta o 4 e o 5, que chegaram inteiros, e repete o ACK 2:

```
<- DADOS 1 "Mensagem 1"  -> ACK 1  entregue: Mensagem 1
<- DADOS 2 "Mensagem 2"  -> ACK 2  entregue: Mensagem 2
<- DADOS 4 "Mensagem 4"  -> ACK 2
<- DADOS 5 "Mensagem 5"  -> ACK 2
<- DADOS 3 "Mensagem 3"  -> ACK 3  entregue: Mensagem 3
<- DADOS 4 "Mensagem 4"  -> ACK 4  entregue: Mensagem 4
```

E o fim no emissor:

```
5 mensagens confirmadas em 1197 ms
15 pacotes enviados: 6 necessários e 9 reenvios
```

## Comparação

50 mensagens, com atraso de 20 ms:

| Rede | Protocolo | Tempo | Reenvios |
|---|---|---|---|
| perfeita | bit alternado | 2068 ms | 0 |
| perfeita | Go-Back-N | 327 ms | 0 |
| perda 0,1 e corrupção 0,1 | bit alternado | 6509 ms | 26 |
| perda 0,1 e corrupção 0,1 | Go-Back-N | 2108 ms | 86 |

O Go-Back-N é mais rápido porque não para a cada pacote. O preço é reenviar mais, já que uma falha faz voltar a janela inteira.
