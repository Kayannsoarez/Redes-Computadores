# 05 - ICMP Ping

O comando `ping` feito do zero. O programa envia um pedido por segundo para outra máquina e mede quanto tempo a resposta leva para voltar (RTT).

O ICMP é o protocolo que a rede usa para mensagens de teste e de erro. Ele vai direto dentro do pacote IP, sem TCP nem UDP, e não tem porta. Quem responde é o sistema operacional da outra máquina, sem precisar de um servidor nosso.

## Como funciona

1. O programa envia um *echo request* (tipo 8).
2. A outra máquina devolve um *echo reply* (tipo 0) com o mesmo conteúdo.
3. O programa mostra o RTT e o TTL, ou `Request timed out` se passar 1 segundo.
4. No fim, mostra a perda e o RTT mínimo, médio e máximo.

## Formato do pedido

| Campo | Tamanho | Valor |
|---|---|---|
| tipo | 1 byte | 8 |
| código | 1 byte | 0 |
| checksum | 2 bytes | calculado sobre o ICMP inteiro |
| identificador | 2 bytes | número do processo |
| sequência | 2 bytes | 1, 2, 3... |
| conteúdo | 56 bytes | hora do envio em 8 bytes, e zeros |

**A hora vai dentro do pacote** e volta na resposta. O RTT é a hora atual menos a hora que voltou.

**São 56 bytes de conteúdo**, como no `ping` do Linux, porque há firewalls que descartam pings com só 8 bytes.

## Qual resposta vale

O socket é do tipo *raw*: recebe todo o ICMP que chega na máquina, até as respostas de outros pings abertos. Só vale um echo reply que veio do destino, com o identificador e a sequência do pedido atual e com o checksum certo.

O pacote chega com o cabeçalho IP na frente. O tamanho dele varia de 20 a 60 bytes, então é lido no próprio pacote.

Se um roteador avisa que não conseguiu entregar o pedido, o programa mostra o motivo, como `host inalcançável`.

## Arquivos

| Arquivo | O que faz |
|---|---|
| `ping.cpp` | envia os pedidos, mede o RTT e mostra as estatísticas |

O checksum, a montagem e a leitura dos pacotes ficam na [libs/net](../libs/net), em `socket_icmp`.

## Como rodar

Depois de compilar (veja o README da raiz), em `build/05-icmp-ping`:

```
sudo ./ping <host> [quantidade]
```

A quantidade padrão é 4. O socket raw exige `sudo`.

## Exemplo de saída

```
$ sudo ./ping gaia.cs.umass.edu
Ping para gaia.cs.umass.edu (128.119.245.12)
Resposta de 128.119.245.12: seq=1 ttl=63 RTT 127.650 ms
Resposta de 128.119.245.12: seq=2 ttl=63 RTT 122.655 ms
Resposta de 128.119.245.12: seq=3 ttl=63 RTT 124.061 ms
Resposta de 128.119.245.12: seq=4 ttl=63 RTT 123.094 ms

4 enviados, 4 recebidos, 0% de perda
RTT mínimo 122.655 ms, médio 124.365 ms, máximo 127.650 ms
```

## Quatro continentes

RTT médio de 4 pings, medido no Brasil:

| Host | Lugar | Este programa | `ping` do Linux |
|---|---|---|---|
| `gaia.cs.umass.edu` | Estados Unidos | 121 ms | 122 ms |
| `www.ethz.ch` | Suíça | 148 ms | 149 ms |
| `www.iij.ad.jp` | Japão | 262 ms | 262 ms |
| `www.anu.edu.au` | Austrália | 296 ms | 296 ms |

Muitos sites grandes usam uma CDN e respondem de um servidor perto de quem pergunta, então o RTT não mostra a distância até o país deles.

## O que testar

- `127.0.0.1`: responde em menos de 1 ms, com exceção do primeiro, que pode demorar mais.
- `10.255.255.1`: ninguém usa esse endereço na maioria das redes, e todos dão timeout.
- Um timeout não prova que a máquina está desligada. Muitas ignoram o ping de propósito.
