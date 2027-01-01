# Redes de Computadores

Labs em C++ e Python feitos para estudo da disciplina de Redes de Computadores. Os temas vêm das Programming Assignments do livro *Computer Networking: A Top-Down Approach*, de Kurose e Ross, e o código foi escrito do zero.

| # | Lab | Linguagem | Situação |
|---|---|---|---|
| 01 | [Simple Socket](01-simple-socket) | C++ | pronto |
| 02 | [Web Server](02-web-server) | Python | pronto |
| 03 | [UDP Pinger](03-udp-pinger) | C++ | pronto |
| 04 | [Web Proxy](04-web-proxy) | Python | pronto |
| 05 | [ICMP Ping](05-icmp-ping) | C++ | pronto |
| 06 | [Traceroute](06-traceroute) | C++ | pronto |
| 07 | [Reliable Transport](07-reliable-transport) | C++ e Python | pronto |
| 08 | [Distance-Vector](08-distance-vector) | C++ e Python | pronto |
| 09 | [RAN Scheduler 5G](09-ran-scheduler) | Python | pronto |
| 10 | [Video Streaming](10-video-streaming) | Python | pronto |

## Como rodar

Os labs em C++ rodam em Linux e precisam de CMake 3.22 e de um compilador com C++20 (GCC 11 ou mais novo):

```
cmake -S . -B build
cmake --build build
```

Os programas ficam em `build/<pasta do lab>`.

A pasta [libs/net](libs/net) tem as funções de socket que os labs em C++ compartilham: `socket` tem a parte comum, `socket_tcp` a do TCP, `socket_udp` a do UDP e `socket_icmp` a do ICMP.

Os labs em Python precisam do Python 3.10 ou mais novo. Só dois usam bibliotecas de fora: o lab 09, numpy e matplotlib, e o lab 10, Pillow. O README de cada pasta mostra como rodar.
