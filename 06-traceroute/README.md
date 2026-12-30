# 06 - Traceroute

Mostra por quais roteadores um pacote passa até chegar em outra máquina, e quanto tempo leva para ir e voltar de cada um.

## Como funciona

Todo pacote IP leva um TTL, um contador que cada roteador diminui em 1. Quando ele chega a 0, o roteador descarta o pacote e avisa quem enviou. Isso existe para um pacote perdido não circular para sempre, e o traceroute usa o aviso para descobrir o caminho:

| TTL enviado | O que acontece | Quem responde |
|---|---|---|
| 1 | acaba no primeiro roteador | o primeiro roteador (tipo 11) |
| 2 | acaba no segundo roteador | o segundo roteador (tipo 11) |
| ... | | |
| n | chega no destino | o destino (tipo 0) |

Cada salto tem 2 tentativas, com até 2 segundos de espera. O programa termina em um destes casos:

- o destino respondeu;
- um roteador avisou que não consegue entregar (tipo 3), e o motivo aparece na tela;
- passou de 30 saltos.

## Qual resposta vale

O aviso de um roteador traz dentro dele o começo do pacote que foi descartado. É ali que o programa acha o identificador e a sequência, para saber se o pacote era seu e de qual tentativa.

Como só o começo volta, a hora do envio pode não vir junto. Por isso ela fica guardada no programa, e não dentro do pacote como no [lab 05](../05-icmp-ping).

## Como ler a saída

- **`*`** quer dizer que ninguém respondeu a tempo. No meio da rota é normal: muitos roteadores repassam os pacotes, mas não enviam avisos.
- **O tempo não é a soma dos saltos.** Cada um é medido desde o seu computador. Um salto pode até ser mais rápido que o anterior, porque roteadores dão pouca prioridade para esses avisos.
- **Dois IPs na mesma linha** aparecem quando as duas tentativas passaram por roteadores diferentes.
- **O nome** vem do DNS reverso, e nem todo roteador tem um.

## Arquivos

| Arquivo | O que faz |
|---|---|
| `traceroute.cpp` | aumenta o TTL, espera as respostas e mostra a rota |

A montagem e a leitura dos pacotes ficam na [libs/net](../libs/net), em `socket_icmp`.

## Como rodar

Depois de compilar (veja o README da raiz), em `build/06-traceroute`:

```
sudo ./traceroute <host>
```

O socket raw exige `sudo`. Dentro de um container ou de uma máquina virtual, a rede virtual pode esconder os roteadores e mostrar só 1 ou 2 saltos.

## Exemplo de saída

Em uma rede simulada com 5 roteadores, em que o terceiro não envia avisos:

```
Rota para destino.exemplo (10.0.5.2), no máximo 30 saltos
 1  10.0.0.2  2.396 ms  0.074 ms
 2  roteador2.exemplo (10.0.1.2)  0.132 ms  0.028 ms
 3  *  *
 4  10.0.3.2  0.553 ms  0.108 ms
 5  10.0.4.2  2.383 ms  0.048 ms
 6  destino.exemplo (10.0.5.2)  0.131 ms  0.033 ms
```

Na internet, a rota foi comparada com a do `traceroute -I` do sistema, a partir do Brasil:

| Destino | Lugar | Saltos | RTT até o destino |
|---|---|---|---|
| `8.8.8.8` | servidor mais próximo do Google | 10 | 47 ms |
| `www.ethz.ch` | Suíça | 15 | 144 ms |
| `gaia.cs.umass.edu` | Estados Unidos | 29 | 118 ms |
| `www.anu.edu.au` | Austrália | 25 | 294 ms |

O número de saltos foi igual nos dois programas, e os roteadores que responderam aos dois também. Alguns responderam só a um deles.
