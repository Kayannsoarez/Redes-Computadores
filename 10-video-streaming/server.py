"""Servidor de vídeo com RTSP e RTP.

São dois canais. Os comandos (SETUP, PLAY, PAUSE e TEARDOWN) chegam por RTSP, em
uma conexão TCP, porque nenhum pode se perder. Os quadros saem por RTP, em pacotes
UDP: se um se perde, é melhor pular do que parar o vídeo para esperar.
"""
import argparse
import random
import re
import socket
import threading
import time
from pathlib import Path
from urllib.parse import unquote, urlsplit

import rtp

DEFAULT_PORT = 8554
INTERVAL = 0.05     # um quadro a cada 50 ms, 20 por segundo
MAX_LINE = 4096
MAX_LINES = 50

REASONS = {200: 'OK', 404: 'Not Found', 500: 'Internal Server Error'}
INIT, READY, PLAYING = 'INIT', 'READY', 'PLAYING'


# Um arquivo .mjpeg é uma imagem JPEG atrás da outra. Cada uma começa com FF D8 e
# termina com FF D9, e essas marcas não aparecem no meio dos dados da imagem.
def read_frames(path: Path) -> list[bytes]:
    frames = re.findall(rb'\xff\xd8.*?\xff\xd9', path.read_bytes(), re.DOTALL)
    if not frames:
        raise ValueError(f'{path.name} não tem nenhum quadro')
    if max(len(frame) for frame in frames) > rtp.MAX_PAYLOAD:
        raise ValueError(f'{path.name} tem quadros que não cabem em um pacote UDP')
    return frames


# Lê um pedido até a linha em branco e devolve a primeira linha e os cabeçalhos.
# Devolve None se o player fechou a conexão.
def read_request(stream) -> tuple[str, dict[str, str]] | None:
    lines: list[str] = []
    while len(lines) < MAX_LINES:
        line = stream.readline(MAX_LINE)
        if not line.endswith(b'\n'):
            return None
        text = line.decode('utf-8', errors='replace').strip()
        if text:
            lines.append(text)
        elif lines:
            headers = {}
            for header in lines[1:]:
                name, _, value = header.partition(':')
                headers[name.strip().lower()] = value.strip()
            return lines[0], headers
    return None


# A sessão de um player: o estado, o vídeo e a thread que envia os quadros
class Session:
    def __init__(self, folder: Path, host: str, loss: float) -> None:
        self.folder = folder
        self.host = host
        self.loss = loss
        self.state = INIT
        self.id = ''
        self.port = 0
        self.frames: list[bytes] = []
        self.sent = 0  # número do último quadro; continua de onde parou depois do PAUSE
        self.source = random.getrandbits(32)
        self.stop = threading.Event()
        self.thread: threading.Thread | None = None

    # Executa um pedido e devolve o status
    def handle(self, method: str, url: str, headers: dict[str, str]) -> int:
        if method == 'SETUP':
            return self.setup(url, headers.get('transport', ''))
        # Depois do SETUP, todo pedido precisa trazer o número da sessão
        if self.state == INIT or headers.get('session') != self.id:
            return 500
        if method == 'PLAY':
            self.play()
        elif method == 'PAUSE':
            self.pause()
        elif method == 'TEARDOWN':
            self.close()
        else:
            return 500
        return 200

    def setup(self, url: str, transport: str) -> int:
        port = re.search(r'client_port=(\d{1,5})\b', transport)
        if self.state != INIT or not port or not 1 <= int(port[1]) <= 65535:
            return 500
        # Calcula o caminho final e confere se ele continua dentro da pasta
        try:
            path = (self.folder / unquote(urlsplit(url).path).lstrip('/')).resolve()
            if not path.is_relative_to(self.folder) or not path.is_file():
                return 404
            self.frames = read_frames(path)
        except (OSError, ValueError) as error:
            print(f'Não consegui abrir o vídeo: {error}')
            return 500
        self.port = int(port[1])
        self.id = str(random.randint(100000, 999999))
        self.state = READY
        return 200

    def play(self) -> None:
        if self.state == PLAYING:
            return
        self.stop.clear()
        self.thread = threading.Thread(target=self.send_frames, daemon=True)
        self.thread.start()
        self.state = PLAYING

    def pause(self) -> None:
        if self.state == PLAYING:
            self.stop.set()
            self.thread.join()
            self.state = READY

    def close(self) -> None:
        self.pause()
        self.state = INIT

    # Envia um quadro a cada 50 ms até o PAUSE. No fim do vídeo, recomeça.
    def send_frames(self) -> None:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sender:
            moment = time.monotonic()
            while not self.stop.is_set():
                frame = self.frames[self.sent % len(self.frames)]
                self.sent += 1
                if random.random() >= self.loss:
                    packet = rtp.make_packet(self.sent, self.sent * INTERVAL, self.source, frame)
                    try:
                        sender.sendto(packet, (self.host, self.port))
                    except OSError:
                        pass  # um quadro perdido não para o vídeo
                # Soma na hora prevista, e não na atual, para o atraso não acumular
                moment += INTERVAL
                self.stop.wait(max(0, moment - time.monotonic()))


def send_answer(client: socket.socket, status: int, sequence: str, session: str) -> None:
    lines = [f'RTSP/1.0 {status} {REASONS[status]}', f'CSeq: {sequence}']
    if status == 200:
        lines.append(f'Session: {session}')
    client.sendall(('\r\n'.join(lines) + '\r\n\r\n').encode('utf-8'))


# Atende um player (roda em uma thread por conexão). Se ele fechar a janela ou
# cair, a conexão termina e o envio para junto.
def handle_client(client: socket.socket, address: tuple[str, int], folder: Path, loss: float) -> None:
    session = Session(folder, address[0], loss)
    name = f'{address[0]}:{address[1]}'
    print(f'{name} conectou')
    with client, client.makefile('rb') as stream:
        try:
            while request := read_request(stream):
                line, headers = request
                method, _, rest = line.partition(' ')
                url, _, version = rest.rpartition(' ')
                sequence = headers.get('cseq', '')
                if version == 'RTSP/1.0' and sequence.isdecimal():
                    status = session.handle(method, url, headers)
                else:
                    status = 500
                print(f'{name} {method} -> {status}, estado {session.state}')
                send_answer(client, status, sequence, session.id)
                if method == 'TEARDOWN' and status == 200:
                    break
        except OSError:
            pass  # o player caiu
        finally:
            session.close()
    print(f'{name} saiu, parou no quadro {session.sent}')


def probability(text: str) -> float:
    value = float(text)
    if not 0 <= value <= 1:
        raise ValueError
    return value


def main() -> None:
    parser = argparse.ArgumentParser(description='Servidor de vídeo com RTSP e RTP')
    parser.add_argument('port', nargs='?', type=int, default=DEFAULT_PORT, help='porta do RTSP')
    parser.add_argument('--folder', type=Path, default=Path(__file__).parent, help='pasta dos vídeos')
    parser.add_argument('--loss', type=probability, default=0, help='chance de perder um quadro de propósito, de 0 a 1')
    options = parser.parse_args()
    if not 1 <= options.port <= 65535:
        parser.error('a porta vai de 1 a 65535')
    folder = options.folder.resolve()

    try:
        server = socket.create_server(('', options.port))
    except OSError:
        raise SystemExit(f'Não consegui usar a porta {options.port}. Ela já está em uso?')
    server.settimeout(1)  # acorda a cada 1 s para o Ctrl+C funcionar
    print(f'Esperando players na porta {options.port}')

    with server:
        try:
            while True:
                try:
                    client, address = server.accept()
                except TimeoutError:
                    continue
                client.settimeout(None)  # um player pode ficar pausado o quanto quiser
                threading.Thread(target=handle_client, args=(client, address, folder, options.loss), daemon=True).start()
        except KeyboardInterrupt:
            print('Servidor encerrado.')


if __name__ == '__main__':
    main()
