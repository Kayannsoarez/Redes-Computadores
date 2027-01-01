# 10 - Video Streaming

Um servidor que transmite vídeo e um player com os botões SETUP, PLAY, PAUSE e TEARDOWN. O vídeo é mostrado enquanto chega, sem baixar o arquivo antes.

![Player no meio do vídeo, com o servidor perdendo 20% dos quadros de propósito](player.png)

## Como funciona

O player e o servidor usam dois canais ao mesmo tempo:

| Canal | Protocolo | O que passa | Por quê |
|---|---|---|---|
| controle | RTSP, sobre TCP | os comandos dos botões | nenhum comando pode se perder |
| vídeo | RTP, sobre UDP | os quadros | se um quadro se perde, é melhor pular do que parar para esperar |

O player está sempre em um de três estados, e só ficam ativos os botões que fazem sentido nele:

| Botão | Funciona em | Vai para | O que acontece |
|---|---|---|---|
| SETUP | INIT | READY | abre a sessão e diz em que porta o player espera o vídeo |
| PLAY | READY | PLAYING | o servidor envia um quadro a cada 50 ms |
| PAUSE | PLAYING | READY | o envio para, e o próximo PLAY continua do mesmo ponto |
| TEARDOWN | READY ou PLAYING | INIT | encerra a sessão |

## Os comandos

São textos parecidos com os do HTTP. O player pede:

```
SETUP rtsp://127.0.0.1:8554/video.mjpeg RTSP/1.0
CSeq: 1
Transport: RTP/AVP;unicast;client_port=50712
```

E o servidor responde:

```
RTSP/1.0 200 OK
CSeq: 1
Session: 586922
```

O CSeq aumenta a cada pedido, e a resposta repete o número do pedido. Os outros comandos enviam o número da sessão, que o servidor sorteou no SETUP. Se o vídeo não existe, a resposta é `404`. Se o pedido não faz sentido, é `500`.

## O pacote de vídeo

Cada pacote leva um quadro inteiro, depois de um cabeçalho RTP de 12 bytes:

| Campo | Tamanho | Valor |
|---|---|---|
| versão e opções | 1 byte | versão 2, sem opções |
| tipo | 1 byte | 26, que é JPEG |
| sequência | 2 bytes | o número do quadro |
| hora | 4 bytes | o momento do quadro no vídeo |
| SSRC | 4 bytes | um número que identifica quem envia |

A sequência serve para duas coisas. Um salto nela mostra que quadros se perderam. E um número menor que o último é um quadro atrasado, que o player descarta para o vídeo não voltar no tempo.

O RTP oficial divide cada JPEG em pacotes pequenos. Aqui o quadro vai inteiro, por isso ele precisa ter menos de 64 KB, e outros players não entendem este formato.

## O arquivo de vídeo

Um `.mjpeg` é uma imagem JPEG atrás da outra, sem som. O servidor separa os quadros pelas marcas de início (`FF D8`) e de fim (`FF D9`) de cada imagem. No fim do vídeo, ele recomeça.

O `video.mjpeg` é uma animação 3D de uma manobra de skate, o kickflip, com 200 quadros: primeiro em velocidade normal e depois em câmera lenta. O número no canto é o do quadro dentro do arquivo.

## Como rodar

Precisa de Python 3.10 ou mais novo, com tkinter, e da biblioteca Pillow, que o player usa para abrir os quadros:

```
pip install pillow
```

O servidor e o player rodam em terminais separados:

```
python server.py
python client.py
```

Todas as opções:

```
python server.py [porta] [--folder pasta] [--loss chance]
python client.py [host] [porta] [vídeo]
```

O padrão é a porta 8554 e o `video.mjpeg` desta pasta. O servidor atende vários players ao mesmo tempo, cada um com a sua sessão, e aceita qualquer arquivo `.mjpeg` da pasta.

Na própria máquina quase nada se perde. Para ver o que a perda faz com o vídeo, `--loss 0.2` faz o servidor deixar de enviar cerca de 20% dos quadros. O player mostra quantos faltaram.

## Exemplo de saída

Servidor com `--loss 0.2`, com um player que pausou uma vez:

```
Esperando players na porta 8554
127.0.0.1:65404 conectou
127.0.0.1:65404 SETUP -> 200, estado READY
127.0.0.1:65404 PLAY -> 200, estado PLAYING
127.0.0.1:65404 PAUSE -> 200, estado READY
127.0.0.1:65404 PLAY -> 200, estado PLAYING
127.0.0.1:65404 TEARDOWN -> 200, estado INIT
127.0.0.1:65404 saiu, parou no quadro 201
```
