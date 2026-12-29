"""Cliente web simples: pede um arquivo e mostra a resposta do servidor."""
import socket
import sys
from urllib.parse import quote

TIMEOUT = 10


# Lê até o servidor fechar a conexão, como combinado no Connection: close
def read_all(server: socket.socket) -> bytes:
    data = b''
    while part := server.recv(4096):
        data += part
    return data


def fetch(host: str, port: int, path: str) -> bytes:
    request = (
        f'GET /{quote(path.lstrip("/"))} HTTP/1.1\r\n'
        f'Host: {host}:{port}\r\n'
        'Connection: close\r\n'
        '\r\n'
    )
    with socket.create_connection((host, port), timeout=TIMEOUT) as server:
        server.sendall(request.encode('ascii'))
        return read_all(server)


def main() -> None:
    try:
        host, port, path = sys.argv[1], int(sys.argv[2]), sys.argv[3]
    except (IndexError, ValueError):
        sys.exit('Uso: python client.py <host> <porta> <arquivo>')

    try:
        response = fetch(host, port, path)
    except (OSError, OverflowError) as error:
        sys.exit(f'Erro: {error}')

    # A primeira linha em branco separa os cabeçalhos do conteúdo
    head, _, body = response.partition(b'\r\n\r\n')
    print(head.decode('latin-1').replace('\r\n', '\n'))
    print()
    try:
        print(body.decode('utf-8'))
    except UnicodeDecodeError:
        print(f'[conteúdo binário: {len(body)} bytes]')


if __name__ == '__main__':
    main()
