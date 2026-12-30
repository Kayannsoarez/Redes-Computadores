"""Proxy web com cache em disco.

Fica entre o navegador e o site. Na primeira vez busca no site, entrega e guarda
uma cópia. Nas próximas responde com a cópia, sem conectar no site.

A resposta é repassada em bytes, do jeito que chegou. Por isso HTML e imagem
passam pelo mesmo caminho.
"""
import hashlib
import os
import socket
import sys
import tempfile
import threading
from pathlib import Path
from urllib.parse import urlsplit

DEFAULT_PORT = 8888
CACHE = Path(__file__).parent / 'cache'
TIMEOUT = 10            # segundos esperando o navegador ou o site
MAX_HEAD = 65536        # limite da primeira linha mais os cabeçalhos
BLOCK = 65536

ERRORS = {
    400: ('Bad Request', 'Use http://localhost:8888/site/arquivo, só com sites http.'),
    405: ('Method Not Allowed', 'Este proxy só aceita GET.'),
    502: ('Bad Gateway', 'Não consegui uma resposta do site.'),
    504: ('Gateway Timeout', 'O site demorou demais para responder.'),
}


# Lê até a linha em branco que termina os cabeçalhos. Serve para o pedido e para
# a resposta, e pode trazer junto o começo do conteúdo. Devolve vazio se o outro
# lado fechar antes.
def read_head(connection: socket.socket) -> bytes:
    data = b''
    while b'\r\n\r\n' not in data:
        if len(data) > MAX_HEAD:
            raise ValueError('cabeçalhos grandes demais')
        part = connection.recv(4096)
        if not part:
            return b''
        data += part
    return data


# Separa site, porta e caminho. O navegador pode pedir de dois jeitos:
#   GET /site/arquivo           endereço digitado como localhost:8888/site/arquivo
#   GET http://site/arquivo     proxy configurado no navegador
def parse_target(target: str) -> tuple[str, int, str]:
    address = target.removeprefix('/').removeprefix('http://')
    if address.startswith('https:'):
        raise ValueError('https')
    url = urlsplit('http://' + address)
    if not url.hostname:
        raise ValueError('faltou o site')
    path = url.path or '/'
    if url.query:
        path += '?' + url.query
    return url.hostname, 80 if url.port is None else url.port, path


# O nome do arquivo é um hash do endereço: tem sempre o mesmo tamanho e nenhum
# endereço consegue apontar para fora da pasta
def cache_file(host: str, port: int, path: str) -> Path:
    return CACHE / hashlib.sha256(f'{host}:{port}{path}'.encode()).hexdigest()


# Conecta no site, envia o pedido e lê os cabeçalhos da resposta. O pedido é em
# HTTP/1.0 para o site mandar o conteúdo direto e fechar a conexão no fim.
def ask_site(host: str, port: int, path: str) -> tuple[socket.socket, bytes]:
    name = f'[{host}]' if ':' in host else host  # IPv6 vai entre colchetes
    request = (
        f'GET {path} HTTP/1.0\r\n'
        f'Host: {name if port == 80 else f"{name}:{port}"}\r\n'
        'User-Agent: web-proxy\r\n'
        'Accept: */*\r\n'
        'Connection: close\r\n'
        '\r\n'
    )
    site = socket.create_connection((host, port), timeout=TIMEOUT)
    try:
        site.sendall(request.encode('ascii'))
        data = read_head(site)
        parse_response(data)  # se não for HTTP, falha antes de enviar algo ao navegador
        return site, data
    except BaseException:
        site.close()
        raise


# Devolve o status e o tamanho total da resposta, ou None se o site não informou
def parse_response(data: bytes) -> tuple[int, int | None]:
    head = data.split(b'\r\n\r\n', 1)[0]
    first, *lines = head.decode('latin-1').split('\r\n')
    if not first.startswith('HTTP/') or ' ' not in first:
        raise ValueError('a resposta não é HTTP')
    status = int(first.split(' ')[1])
    for line in lines:
        name, _, value = line.partition(':')
        if name.lower() == 'content-length':
            return status, len(head) + 4 + int(value)
    return status, None


# Entrega ao navegador enquanto a resposta chega e grava uma cópia. A cópia
# nasce com um nome temporário e só entra no cache se veio inteira. Assim uma
# resposta cortada no meio nunca é servida depois.
def relay(client: socket.socket, site: socket.socket, data: bytes, file: Path) -> int:
    status, total = parse_response(data)
    received = 0
    with tempfile.NamedTemporaryFile(dir=CACHE, delete=False) as copy:
        temporary = Path(copy.name)
        try:
            while data:
                client.sendall(data)
                copy.write(data)
                received += len(data)
                if total is not None and received >= total:
                    break
                data = site.recv(BLOCK)
            copy.close()
            if status == 200 and total in (None, received):
                os.replace(temporary, file)
        finally:
            copy.close()
            temporary.unlink(missing_ok=True)
    return status


def send_error(client: socket.socket, status: int) -> None:
    reason, message = ERRORS[status]
    title = f'{status} {reason}'
    body = f'<!doctype html><meta charset="utf-8"><title>{title}</title><h1>{title}</h1><p>{message}</p>'.encode()
    lines = [
        f'HTTP/1.1 {title}',
        'Content-Type: text/html; charset=utf-8',
        f'Content-Length: {len(body)}',
        'Connection: close',
    ]
    if status == 405:
        lines.append('Allow: GET')
    client.sendall('\r\n'.join(lines).encode('ascii') + b'\r\n\r\n' + body)


# Sem a barra no fim, o navegador procuraria o style.css de localhost:8888/site
# em localhost:8888/style.css. O redirecionamento coloca a barra.
def send_redirect(client: socket.socket, location: str) -> None:
    client.sendall(
        f'HTTP/1.1 301 Moved Permanently\r\nLocation: {location}\r\n'
        'Content-Length: 0\r\nConnection: close\r\n\r\n'.encode('ascii')
    )


# Responde a um pedido e devolve o texto que vai para a tela
def answer(client: socket.socket, request: bytes) -> str:
    try:
        method, target, version = request.split(b'\r\n', 1)[0].decode('ascii').split(' ')
        if not version.startswith('HTTP/1.'):
            raise ValueError('versão desconhecida')
        if method != 'GET':
            send_error(client, 405)
            return f'{method} {target} -> 405'
        host, port, path = parse_target(target)
    except ValueError:
        send_error(client, 400)
        return 'pedido malformado -> 400'

    if target.startswith('/') and target.count('/') == 1 and '?' not in target:
        send_redirect(client, target + '/')
        return f'{target} -> 301'

    url = f'{host}:{port}{path}'
    file = cache_file(host, port, path)
    try:
        with file.open('rb') as copy:
            client.sendfile(copy)
        return f'{url} -> 200 do cache'
    except FileNotFoundError:
        pass  # primeira vez: busca no site

    try:
        site, data = ask_site(host, port, path)
    except TimeoutError:
        send_error(client, 504)
        return f'{url} -> 504'
    except (OSError, ValueError):
        send_error(client, 502)
        return f'{url} -> 502'
    with site:
        status = relay(client, site, data, file)
    return f'{url} -> {status} do site'


# Atende uma conexão (roda em uma thread por cliente)
def handle(client: socket.socket) -> None:
    with client:
        client.settimeout(TIMEOUT)
        try:
            request = read_head(client)
            if request:
                print(answer(client, request))
        except ValueError as error:
            print(error)
        except OSError:
            print('conexão interrompida')


def main() -> None:
    try:
        port = int(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_PORT
        if not 1 <= port <= 65535 or len(sys.argv) > 2:
            raise ValueError
    except ValueError:
        sys.exit('Uso: python proxy.py [porta]')
    CACHE.mkdir(exist_ok=True)

    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    # No Linux permite reiniciar logo em seguida. No Windows a mesma opção
    # deixaria dois servidores na mesma porta, então lá ela não é usada.
    if os.name != 'nt':
        server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        server.bind(('127.0.0.1', port))  # só este computador pode usar o proxy
    except OSError as error:
        sys.exit(f'Não consegui usar a porta {port}: {error.strerror}')
    server.listen()
    server.settimeout(1)  # acorda a cada 1 s para o Ctrl+C funcionar
    print(f'Proxy em http://localhost:{port}/<site>')

    with server:
        try:
            while True:
                try:
                    client, _ = server.accept()
                except TimeoutError:
                    continue
                threading.Thread(target=handle, args=(client,), daemon=True).start()
        except KeyboardInterrupt:
            print('Proxy encerrado.')


if __name__ == '__main__':
    main()
