"""Pacote RTP: um cabeçalho de 12 bytes e um quadro do vídeo."""
import struct

VERSION = 2
JPEG = 26            # tipo de conteúdo: imagem JPEG
CLOCK = 90000        # o RTP conta o tempo do vídeo em 1/90000 de segundo
MAX_PAYLOAD = 65495  # o maior pacote UDP, menos o cabeçalho do RTP

# Versão e opções, tipo, sequência, hora e quem envia (SSRC)
HEADER = struct.Struct('!BBHII')


def make_packet(sequence: int, seconds: float, source: int, payload: bytes) -> bytes:
    # A versão ocupa os 2 primeiros bits. As opções dos outros 6 ficam em zero.
    # A sequência tem 16 bits e volta a zero depois de 65535.
    timestamp = int(seconds * CLOCK) & 0xFFFFFFFF
    return HEADER.pack(VERSION << 6, JPEG, sequence & 0xFFFF, timestamp, source) + payload


# Devolve a sequência e o quadro, ou None se não for um pacote nosso
def read_packet(data: bytes) -> tuple[int, bytes] | None:
    if len(data) <= HEADER.size:
        return None
    first, kind, sequence, _, _ = HEADER.unpack_from(data)
    if first != VERSION << 6 or kind != JPEG:
        return None
    return sequence, data[HEADER.size:]
