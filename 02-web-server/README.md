# 02 - Web Server

Um servidor HTTP feito só com `socket`, sem o `http.server` do Python. Ele entrega os arquivos de uma pasta para o navegador. Há também um cliente simples, que mostra a resposta inteira.

## Como funciona

1. O navegador conecta e envia um pedido em texto, que termina em uma linha em branco.
2. O servidor lê até essa linha. O pedido pode chegar em pedaços, porque o TCP é um fluxo de bytes.
3. Ele separa o método e o caminho, e procura o arquivo na pasta servida.
4. Responde com a linha de status, os cabeçalhos, uma linha em branco e o conteúdo, e fecha a conexão.

| Situação | Resposta |
|---|---|
| o arquivo existe | `200 OK` |
| não existe, ou fica fora da pasta servida | `404 Not Found` |
| o pedido está malformado | `400 Bad Request` |
| o método não é GET | `405 Method Not Allowed` |

**Arquivos fora da pasta:** um pedido como `/../segredo.txt` tentaria ler outros arquivos do computador. O servidor calcula o caminho final e confere se ele continua dentro da pasta. Isso também barra `%2e%2e` e links simbólicos, que passariam se ele só procurasse `..` no texto.

**Uma thread por conexão:** o navegador costuma abrir conexões extras e deixá-las paradas. Sem threads, uma delas travaria as outras. Uma conexão parada é fechada depois de 5 segundos.

## Como rodar

Precisa de Python 3.10 ou mais novo, sem instalar nada:

```
python server.py [porta] [pasta]
```

O padrão é a porta 6789 e a pasta `public`. Abra `http://localhost:6789` no navegador. A página de exemplo tem um link para um arquivo que não existe, para ver o 404.

O cliente é executado em outro terminal:

```
python client.py localhost 6789 index.html
```

## Exemplo de saída

Servidor, com o navegador abrindo a página e depois clicando no link:

```
Servindo /repo/02-web-server/public em http://localhost:6789
127.0.0.1:56215 'GET / HTTP/1.1' -> 200
127.0.0.1:56217 'GET /style.css HTTP/1.1' -> 200
127.0.0.1:56219 'GET /network.svg HTTP/1.1' -> 200
127.0.0.1:56221 'GET /favicon.ico HTTP/1.1' -> 404
127.0.0.1:56223 'GET /nao-existe.html HTTP/1.1' -> 404
```

O `favicon.ico` é o ícone da aba, que o navegador pede sozinho.

Cliente:

```
$ python client.py localhost 6789 nada.html
HTTP/1.1 404 Not Found
Content-Type: text/html; charset=utf-8
Content-Length: 65
Connection: close

<!doctype html><title>404 Not Found</title><h1>404 Not Found</h1>
```
