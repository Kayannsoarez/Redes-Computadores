"""Player de vídeo com RTSP e RTP.

Os botões enviam comandos RTSP por TCP. Os quadros chegam por RTP, em pacotes UDP,
em uma thread separada, e a janela mostra sempre o mais novo.
"""
import io
import queue
import socket
import sys
import threading
import time
import tkinter as tk
from collections import deque
from urllib.parse import quote

from PIL import Image, ImageTk

import rtp

DEFAULT_HOST = '127.0.0.1'
DEFAULT_PORT = 8554
DEFAULT_VIDEO = 'video.mjpeg'
ANSWER_TIMEOUT = 5  # segundos esperando a resposta de um comando
RTP_TIMEOUT = 0.5   # de quanto em quanto tempo a thread confere se deve parar
REFRESH = 15        # de quantos em quantos ms a janela procura um quadro novo
SIZE = (640, 360)

INIT, READY, PLAYING = 'INIT', 'READY', 'PLAYING'

# Em que estados cada comando pode ser usado e para qual estado ele leva
COMMANDS = {
    'SETUP': ((INIT,), READY),
    'PLAY': ((READY,), PLAYING),
    'PAUSE': ((PLAYING,), READY),
    'TEARDOWN': ((READY, PLAYING), INIT),
}


# Conta os quadros e decide quais ainda servem
class Statistics:
    def __init__(self) -> None:
        self.last = 0  # número do último quadro aceito
        self.received = 0
        self.lost = 0
        self.recent: deque[tuple[float, int]] = deque()  # hora e tamanho do último segundo

    # Devolve False para um quadro repetido ou atrasado: mostrar um quadro antigo
    # faria o vídeo voltar no tempo. O número tem 16 bits e dá a volta, por isso a
    # distância é calculada em 16 bits, e a metade de cima quer dizer "para trás".
    def accept(self, sequence: int, size: int) -> bool:
        distance = (sequence - self.last) & 0xFFFF
        if distance == 0 or distance >= 0x8000:
            return False
        self.lost += distance - 1
        self.last = sequence
        self.received += 1
        self.recent.append((time.monotonic(), size))
        return True

    def text(self) -> str:
        now = time.monotonic()
        while self.recent and self.recent[0][0] < now - 1:
            self.recent.popleft()
        total = self.received + self.lost
        loss = 100 * self.lost / total if total else 0
        rate = sum(size for _, size in list(self.recent)) * 8 / 1000
        return f'{self.received} quadros recebidos, {self.lost} perdidos ({loss:.1f}%), {rate:.0f} kbit/s'


# A conversa com o servidor, sem nada da janela
class Connection:
    def __init__(self, host: str, port: int, video: str) -> None:
        self.host = host
        self.port = port
        self.url = f'rtsp://{host}:{port}/{quote(video)}'
        self.state = INIT
        self.control: socket.socket | None = None
        self.video: socket.socket | None = None
        self.sequence = 0
        self.session = ''
        self.statistics = Statistics()
        self.frames: queue.Queue[bytes] = queue.Queue()

    # Envia um comando e espera a resposta. Dá erro se o servidor não aceitar.
    def command(self, method: str) -> None:
        try:
            if method == 'SETUP':
                self.open()
            status = self.request(method)
        except OSError:
            self.close()
            raise RuntimeError('o servidor não respondeu. Ele está ligado?')
        if status != 200:
            if method == 'SETUP':
                self.close()
            raise RuntimeError('o servidor não achou o vídeo' if status == 404 else f'o servidor respondeu {status}')
        self.state = COMMANDS[method][1]
        if method == 'TEARDOWN':
            self.close()

    # Conecta no servidor e abre uma porta UDP livre para receber o vídeo
    def open(self) -> None:
        self.sequence = 0
        self.session = ''
        self.statistics = Statistics()
        self.frames = queue.Queue()
        self.control = socket.create_connection((self.host, self.port), timeout=ANSWER_TIMEOUT)
        self.video = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.video.bind(('', 0))
        self.video.settimeout(RTP_TIMEOUT)
        arguments = (self.video, self.control.getpeername()[0], self.statistics, self.frames)
        threading.Thread(target=receive_frames, args=arguments, daemon=True).start()

    def request(self, method: str) -> int:
        self.sequence += 1
        lines = [f'{method} {self.url} RTSP/1.0', f'CSeq: {self.sequence}']
        if method == 'SETUP':
            lines.append(f'Transport: RTP/AVP;unicast;client_port={self.video.getsockname()[1]}')
        else:
            lines.append(f'Session: {self.session}')
        self.control.sendall(('\r\n'.join(lines) + '\r\n\r\n').encode('ascii'))

        answer = b''
        while b'\r\n\r\n' not in answer:
            part = self.control.recv(1024)
            if not part or len(answer) > 8192:
                raise ConnectionError('a conexão terminou')
            answer += part
        first, *headers = answer.decode('utf-8', errors='replace').split('\r\n')
        values = {name.lower(): value.strip() for name, _, value in (header.partition(':') for header in headers)}
        words = first.split()
        # A resposta precisa ser do pedido que acabou de sair
        if len(words) < 2 or not words[1].isdecimal() or values.get('cseq') != str(self.sequence):
            raise ConnectionError('resposta inválida')
        if method == 'SETUP':
            self.session = values.get('session', '')
        return int(words[1])

    # Fechar a porta do vídeo também faz a thread dos quadros terminar
    def close(self) -> None:
        for connection in (self.control, self.video):
            if connection:
                connection.close()
        self.control = None
        self.video = None
        self.state = INIT


# Recebe os quadros até a porta ser fechada (roda em uma thread separada)
def receive_frames(video: socket.socket, server: str, statistics: Statistics, frames: queue.Queue) -> None:
    while True:
        try:
            data, origin = video.recvfrom(65535)
        except TimeoutError:
            continue
        except OSError:
            if video.fileno() == -1:
                return
            continue
        packet = rtp.read_packet(data)
        if packet and origin[0] == server and statistics.accept(packet[0], len(data)):
            frames.put(packet[1])


# A janela. Só a thread principal pode mexer nela, então os comandos rodam em outra
# thread e devolvem o resultado por uma fila. Assim a janela não trava na espera.
class Player:
    def __init__(self, window: tk.Tk, connection: Connection) -> None:
        self.window = window
        self.connection = connection
        self.results: queue.Queue[str] = queue.Queue()
        self.busy = False
        self.closing = False

        window.title('Player RTSP')
        window.resizable(False, False)
        window.protocol('WM_DELETE_WINDOW', self.leave)
        self.empty = ImageTk.PhotoImage(Image.new('RGB', SIZE, '#202020'))
        self.picture = self.empty
        self.screen = tk.Label(window, image=self.empty, borderwidth=0)
        self.screen.pack()
        row = tk.Frame(window)
        row.pack(pady=8)
        self.buttons = {}
        for method in COMMANDS:
            self.buttons[method] = tk.Button(row, text=method, width=12, command=lambda method=method: self.press(method))
            self.buttons[method].pack(side='left', padx=4)
        self.status = tk.Label(window, text='Clique em SETUP para conectar', anchor='w')
        self.status.pack(fill='x', padx=10)
        self.numbers = tk.Label(window, text=connection.statistics.text(), anchor='w')
        self.numbers.pack(fill='x', padx=10, pady=(0, 8))
        self.update_buttons()
        self.refresh()

    # Só ficam ativos os botões que fazem sentido no estado atual
    def update_buttons(self) -> None:
        for method, button in self.buttons.items():
            allowed = not self.busy and self.connection.state in COMMANDS[method][0]
            button.config(state='normal' if allowed else 'disabled')

    def press(self, method: str) -> None:
        self.busy = True
        self.update_buttons()
        threading.Thread(target=self.run, args=(method,), daemon=True).start()

    def run(self, method: str) -> None:
        try:
            self.connection.command(method)
            self.results.put(f'{method} aceito, estado {self.connection.state}')
        except RuntimeError as error:
            self.results.put(f'Erro no {method}: {error}')

    # Roda de tempos em tempos: trata o fim de um comando e mostra o quadro novo
    def refresh(self) -> None:
        try:
            self.status.config(text=self.results.get_nowait())
            self.busy = False
            self.update_buttons()
        except queue.Empty:
            pass
        if self.closing and not self.busy:
            self.finish()
            return
        self.show_frame()
        self.numbers.config(text=self.connection.statistics.text())
        self.window.after(REFRESH, self.refresh)

    # Se vários quadros chegaram juntos, mostra só o último
    def show_frame(self) -> None:
        if self.connection.state == INIT and not self.busy:
            self.picture = self.empty
            self.screen.config(image=self.picture)
            return
        data = None
        while not self.connection.frames.empty():
            data = self.connection.frames.get()
        if data:
            try:
                self.picture = ImageTk.PhotoImage(Image.open(io.BytesIO(data)))
            except (OSError, ValueError):
                return  # quadro estragado: fica o anterior
            self.screen.config(image=self.picture)

    # Fechar a janela espera o comando em andamento e encerra a sessão
    def leave(self) -> None:
        self.closing = True
        self.window.withdraw()

    def finish(self) -> None:
        if self.connection.state != INIT:
            try:
                self.connection.command('TEARDOWN')
            except RuntimeError:
                pass  # o servidor já tinha caído
        self.connection.close()
        self.window.destroy()


def main() -> None:
    try:
        host = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_HOST
        port = int(sys.argv[2]) if len(sys.argv) > 2 else DEFAULT_PORT
        video = sys.argv[3] if len(sys.argv) > 3 else DEFAULT_VIDEO
        if not 1 <= port <= 65535 or len(sys.argv) > 4:
            raise ValueError
    except ValueError:
        sys.exit('Uso: python client.py [host] [porta] [vídeo]')
    window = tk.Tk()
    Player(window, Connection(host, port, video))
    window.mainloop()


if __name__ == '__main__':
    main()
