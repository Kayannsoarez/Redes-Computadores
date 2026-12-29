# 01 - Simple Socket

Um cliente e um servidor TCP que trocam nome e número. Os dois mostram a soma, que precisa ser a mesma dos dois lados.

1. O cliente pergunta o seu nome e um número de 1 a 100, conecta e envia os dois.
2. O servidor mostra os dois nomes, os dois números e a soma, e responde com o nome e o número dele.
3. O cliente mostra a mesma soma, fecha o socket e termina.

O servidor atende um cliente por vez. Um número fora de 1 a 100 é a forma de desligar: o servidor fecha os sockets e termina.

## Formato da mensagem

É o mesmo nos dois sentidos:

| Campo | Tamanho |
|---|---|
| tamanho do nome | 2 bytes |
| nome, em UTF-8 | de 0 a 255 bytes |
| número, com sinal | 4 bytes |

Os números vão em ordem de rede, com o byte mais significativo primeiro.

O TCP entrega um fluxo de bytes, sem separar as mensagens, e um `recv` pode trazer só uma parte. Por isso o tamanho vai na frente: o receptor lê 2 bytes, descobre quanto falta e continua lendo até completar.

## Arquivos

| Arquivo | O que faz |
|---|---|
| `server.cpp` e `client.cpp` | os dois programas |
| `message.hpp` e `message.cpp` | montam e leem a mensagem, e conferem os números digitados |
| `socket.hpp` e `socket.cpp` | abrem, conectam e fecham o socket; enviam e recebem todos os bytes |

## Como rodar

Depois de compilar (veja o README da raiz), abra dois terminais em `build/01-simple-socket`:

```
./server [porta] [nome] [número]
./client [ip] [porta] [nome]
```

Todos os parâmetros são opcionais. O padrão é a porta 5050, o nome Server of Kayann e o número 50 no servidor, e o IP 127.0.0.1 no cliente. A porta precisa ser maior que 5000. Se o nome do cliente for passado na linha de comando, ele não é perguntado.

## Exemplo de saída

Cliente:

```
Digite o seu nome: Maria
Digite um número de 1 a 100: 7
Conectei em 127.0.0.1:5050
Enviei o meu nome e o número 7
Recebi a resposta
  Cliente:  Maria (7)
  Servidor: Server of Kayann (50)
  Soma:     57
Fechei o socket. Fim.
```

Servidor, com esse cliente e depois outro que enviou 101:

```
Esperando clientes na porta 5050

Conectou: 127.0.0.1:60788
Recebi a mensagem de "Maria"
  Cliente:  Maria (7)
  Servidor: Server of Kayann (50)
  Soma:     57
Enviei a resposta
Fechei a conexão com 127.0.0.1:60788

Conectou: 127.0.0.1:60802
Recebi a mensagem de "João"
Número 101 fora de 1 a 100: pedido para desligar
Fechei a conexão com 127.0.0.1:60802

Fechei o socket do servidor. Fim.
```

## O que testar

- Envie 0 ou 101: o cliente avisa, e o servidor desliga.
- Ligue o servidor de novo logo em seguida: funciona na hora, por causa do `SO_REUSEADDR`.
- Feche um cliente no meio: o servidor avisa e continua. Um cliente que conecta e não envia nada é desconectado depois de 5 segundos.
