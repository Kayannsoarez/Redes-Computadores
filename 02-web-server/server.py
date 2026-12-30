"""Servidor web feito só com socket.

O HTTP é texto sobre TCP: o navegador envia um pedido que termina em uma linha
em branco, e o servidor devolve uma linha de status, os cabeçalhos, outra linha
em branco e o conteúdo do arquivo.
"""
import os
import socket
import sys
import threading
from pathlib import Path
from urllib.parse import unquote, urlsplit

DEFAULT_PORT = 6789
DEFAULT_ROOT = Path(__file__).parent / 'public'
TIMEOUT = 5             # segundos esperando um cliente parado
MAX_REQUEST = 8192      # um GET comum tem menos de 2 KB

REASONS = {200: 'OK', 400: 'Bad Request', 404: 'Not Found', 405: 'Method Not Allowed'}

# Lista própria, porque a do Python consulta o registro do Windows e muda de um
# computador para outro
CONTENT_TYPES = {
    '.html': 'text/html; charset=utf-8',
    '.css': 'text/css; charset=utf-8',
    '.js': 'text/javascript; charset=utf-8',
    '.txt': 'text/plain; charset=utf-8',
    '.json': 'application/json',
    '.svg': 'image/svg+xml',
    '.png': 'image/png',
    '.jpg': 'image/jpeg',
    '.jpeg': 'image/jpeg',
    '.gif': 'image/gif',
    '.ico': 'image/x-icon',
    '.pdf': 'application/pdf',
}


# Lê até a linha em branco que termina os cabeçalhos. O pedido pode chegar em
# vários pedaços, então um recv só não basta. Devolve vazio se o cliente desistir.
def read_request(client: socket.socket) -> bytes:
    data = b''
    while b'\r\n\r\n' not in data:
        if len(data) > MAX_REQUEST:
            raise ValueError('pedido grande demais')
        part = client.recv(4096)
        if not part:
            return b''
        data += part
    return data


# Separa a primeira linha, por exemplo: GET /index.html HTTP/1.1
def parse_request(data: bytes) -> tuple[str, str]:
    line = data.split(b'\r\n', 1)[0].decode('ascii')
    method, target, version = line.split(' ')
    if not version.startswith('HTTP/1.'):
        raise ValueError('versão desconhecida')

    if not target.startswith('/'):
        target = urlsplit(target).path or '/'  # formato http://host/caminho
    path = target.split('?', 1)[0]
    return method, unquote(path, errors='strict')


# Acha o arquivo pedido. Em vez de procurar '..' no texto, calcula o caminho
# final e confere se ele continua dentro da pasta servida. Assim também barra
# %2e%2e, links simbólicos e caminhos como C:/Windows.
def find_file(root: Path, path: str) -> Path | None:
    try:
        file = (root / path.lstrip('/')).resolve()
        if file.is_dir():
            file = (file / 'index.html').resolve()
        if file.is_relative_to(root) and file.is_file():
            return file
    except (OSError, ValueError):
        pass  # nome que o sistema não aceita
    return None


def send_headers(client: socket.socket, status: int, content_type: str, length: int) -> None:
    lines = [
        f'HTTP/1.1 {status} {REASONS[status]}',
        f'Content-Type: {content_type}',
        f'Content-Length: {length}',
        'Connection: close',
    ]
    if status == 405:
        lines.append('Allow: GET')
    client.sendall(('\r\n'.join(lines) + '\r\n\r\n').encode('ascii'))


def send_error(client: socket.socket, status: int) -> None:
    title = f'{status} {REASONS[status]}'
    body = f'<!doctype html><title>{title}</title><h1>{title}</h1>'.encode('utf-8')
    send_headers(client, status, CONTENT_TYPES['.html'], len(body))
    client.sendall(body)


def send_file(client: socket.socket, path: Path) -> None:
    content_type = CONTENT_TYPES.get(path.suffix.lower(), 'application/octet-stream')
    with path.open('rb') as file:
        send_headers(client, 200, content_type, os.fstat(file.fileno()).st_size)
        client.sendfile(file)


# Responde a um pedido e devolve o status, para mostrar na tela
def answer(client: socket.socket, root: Path, data: bytes) -> int:
    try:
        method, path = parse_request(data)
    except ValueError:
        send_error(client, 400)
        return 400

    if method != 'GET':
        send_error(client, 405)
        return 405

    file = find_file(root, path)
    if file is None:
        send_error(client, 404)
        return 404
    send_file(client, file)
    return 200


# Atende uma conexão (roda em uma thread por cliente). O navegador costuma abrir
# conexões extras e deixá-las paradas; sem threads, uma delas travaria as outras.
def handle(client: socket.socket, address: tuple[str, int], root: Path) -> None:
    with client:
        client.settimeout(TIMEOUT)
        try:
            data = read_request(client)
            if not data:
                return
            status = answer(client, root, data)
            line = data.split(b'\r\n', 1)[0].decode('latin-1')
            print(f'{address[0]}:{address[1]} {line!r} -> {status}')
        except ValueError as error:
            print(f'{address[0]}:{address[1]} {error}')
        except OSError:
            pass  # cliente parado ou que caiu no meio


def main() -> None:
    try:
        port = int(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_PORT
        root = Path(sys.argv[2]) if len(sys.argv) > 2 else DEFAULT_ROOT
        if not 1 <= port <= 65535 or len(sys.argv) > 3:
            raise ValueError
    except ValueError:
        sys.exit('Uso: python server.py [porta] [pasta]')
    root = root.resolve()
    if not root.is_dir():
        sys.exit(f'A pasta {root} não existe')

    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    # No Linux permite reiniciar logo em seguida. No Windows a mesma opção
    # deixaria dois servidores na mesma porta, então lá ela não é usada.
    if os.name != 'nt':
        server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        server.bind(('', port))
    except OSError as error:
        sys.exit(f'Não consegui usar a porta {port}: {error.strerror}')
    server.listen()
    server.settimeout(1)  # acorda a cada 1 s para o Ctrl+C funcionar
    print(f'Servindo {root} em http://localhost:{port}')

    with server:
        try:
            while True:
                try:
                    client, address = server.accept()
                except TimeoutError:
                    continue
                threading.Thread(target=handle, args=(client, address, root), daemon=True).start()
        except KeyboardInterrupt:
            print('Servidor encerrado.')


if __name__ == '__main__':
    main()
