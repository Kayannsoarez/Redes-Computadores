# 03 - UDP Pinger

Um cliente envia 10 pings por UDP e mede o tempo de ida e volta (RTT) de cada um. O servidor devolve a mensagem em maiúsculas, mas ignora parte dos pacotes de propósito.

1. O cliente envia `Ping <número> <hora>` e espera a resposta por até 1 segundo.
2. O servidor sorteia um número de 0 a 10. Se for menor que 4, não responde.
3. O cliente mostra a resposta e o RTT, ou `Request timed out` se o prazo acabar, e passa para o próximo.
4. No fim, mostra a perda e o RTT mínimo, médio e máximo.

São 4 números em 11, uma perda de cerca de 36%. Com só 10 pings o valor varia bastante de uma execução para outra.

## Por que a perda é simulada

Na mesma máquina o UDP quase não perde pacotes. O descarte no servidor mostra o que acontece em uma rede com perda: o UDP não avisa nem reenvia, e o cliente só percebe pelo tempo.

## Respostas atrasadas

A resposta do ping 1 pode chegar quando o cliente já está esperando a do ping 2. Se ela fosse aceita, o ping 2 ganharia um RTT errado.

O cliente só aceita a resposta que veio do endereço do servidor e que é igual à mensagem atual em maiúsculas. As outras são ignoradas e não recomeçam a contagem de 1 segundo.

## Arquivos

| Arquivo | O que faz |
|---|---|
| `client.cpp` | envia os pings, mede o RTT e mostra as estatísticas |
| `server.cpp` | sorteia a perda e responde em maiúsculas |

A parte de socket vem da [libs/net](../libs/net), que os labs em C++ compartilham.

## Como rodar

Depois de compilar (veja o README da raiz), abra dois terminais em `build/03-udp-pinger`:

```
./server [porta] [descarte] [semente]
./client [ip] [porta]
```

Todos os parâmetros são opcionais. O padrão é a porta 12000, o descarte 4 e o IP 127.0.0.1. O descarte vai de 0 (responde tudo) a 11 (não responde nada). Com a mesma semente, o sorteio se repete.

O servidor fica ligado até um Ctrl+C.

## Exemplo de saída

Cliente, com o servidor em `./server 12000 4 7`:

```
Enviando 10 pings para 127.0.0.1:12000
Ping 1: Request timed out
Ping 2: Request timed out
PING 3 17:56:49.458  RTT 3.185 ms
Ping 4: Request timed out
PING 5 17:56:50.483  RTT 0.427 ms
PING 6 17:56:50.483  RTT 0.108 ms
PING 7 17:56:50.483  RTT 0.252 ms
PING 8 17:56:50.484  RTT 0.166 ms
PING 9 17:56:50.484  RTT 0.326 ms
Ping 10: Request timed out

10 enviados, 6 recebidos, 40% de perda
RTT mínimo 0.108 ms, médio 0.744 ms, máximo 3.185 ms
```

Começo da saída do servidor:

```
Esperando pings na porta 12000, descarte 4 em 11
127.0.0.1:39735  Ping 1 17:56:47.415  -> ignorado
127.0.0.1:39735  Ping 2 17:56:48.435  -> ignorado
127.0.0.1:39735  Ping 3 17:56:49.458  -> respondido
```

## O que testar

- `./server 12000 0`: os 10 pings são respondidos na hora.
- `./server 12000 11`, ou o servidor desligado: os 10 pings dão timeout e o cliente termina em cerca de 10 segundos. Para o cliente, os dois casos são iguais.
