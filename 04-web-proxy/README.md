# 04 - Web Proxy

Um proxy web com cache em disco, feito só com `socket`. Ele fica entre o navegador e o site: na primeira vez busca no site e guarda uma cópia, e nas próximas responde com a cópia.

```
1ª vez:  navegador -> proxy -> site     (guarda no cache)
2ª vez:  navegador -> proxy -> cache    (sem conectar no site)
```

## Como funciona

1. O navegador pede `http://localhost:8888/localhost:6789/style.css`.
2. O proxy separa o site (`localhost:6789`) do caminho (`/style.css`).
3. Se já existe uma cópia, ele responde com ela.
4. Se não existe, conecta no site e repassa a resposta enquanto ela chega, gravando a cópia ao mesmo tempo.

A resposta é repassada em bytes, sem ser interpretada como texto. Por isso HTML e imagem passam pelo mesmo caminho.

**O nome da cópia** é um hash do endereço completo. Assim, nenhum endereço consegue gravar fora da pasta `cache`.

**O que entra no cache:** só respostas 200 que chegaram inteiras. A cópia é gravada com um nome temporário e só recebe o nome final depois de completa. Ela não vence: para buscar tudo de novo, apague a pasta `cache`.

| Situação | O navegador recebe |
|---|---|
| o objeto não existe | o `404` do próprio site |
| o site está desligado ou não existe | `502 Bad Gateway` |
| o site demora mais de 10 segundos | `504 Gateway Timeout` |
| o pedido está malformado, ou é de um endereço `https` | `400 Bad Request` |
| o método não é GET | `405 Method Not Allowed` |

O proxy só fala HTTP e só aceita conexões do próprio computador.

## Como rodar

Precisa de Python 3.10 ou mais novo, sem instalar nada:

```
python proxy.py [porta]
```

O padrão é a porta 8888. Com o servidor do [lab 02](../02-web-server) ligado em outro terminal, abra `http://localhost:8888/localhost:6789/` no navegador. Com um site da internet, use `http://localhost:8888/example.com/`.

Nesse formato, um link que começa com `/` perde o nome do site. Isso não acontece quando o programa é configurado para usar o proxy, porque ele manda o endereço completo no pedido:

```
curl -x http://localhost:8888 http://example.com/
```

## Exemplo de saída

A página do lab 02 aberta duas vezes. Antes da segunda, o servidor do lab 02 foi desligado:

```
Proxy em http://localhost:8888/<site>
/localhost:6789 -> 301
localhost:6789/ -> 200 do site
localhost:6789/style.css -> 200 do site
localhost:6789/network.svg -> 200 do site
localhost:6789/ -> 200 do cache
localhost:6789/style.css -> 200 do cache
localhost:6789/network.svg -> 200 do cache
localhost:6789/outro -> 502
```

O 301 aparece quando falta a barra no fim do endereço. O navegador também pede sozinho o `favicon.ico`, o ícone da aba. Como esse pedido não tem o nome do site, ele aparece como 502.

## O que testar

- Abra a página do lab 02 pelo proxy, desligue o servidor e abra de novo em outra aba: ela continua funcionando.
- Com o servidor desligado, peça um arquivo que ainda não foi aberto: a resposta é 502.
