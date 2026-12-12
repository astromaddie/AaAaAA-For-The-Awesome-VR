"""Reduce only the temporary bloom buffers and blur loop in the VR copy."""
from hashlib import sha256
from pathlib import Path
from struct import pack
import sys


def patch(data):
    if sha256(data).hexdigest() != '5d47e09864230c6172b46c8cd2e8ab87da2a2848874a3ee54ac3c8b2b5679590':
        raise ValueError('Expected the original Assembly-UnityScript-firstpass.dll from depot 15561')
    # BloomAndFlares.OnRenderImage. Keep the full-size scene and composite.
    # Double the blur texel footprint and do one separable pass instead of four.
    code = 0x3160 - 0x2000 + 0x200 + 12
    result = bytearray(data)
    for offset in (0xCA, 0xD8, 0xED, 0xFB, 0x111, 0x11F, 0x135, 0x143):
        divisor = 2 if offset < 0xED else 4
        start = code + offset
        if data[start:start+5] != b'\x22' + pack('<f', divisor):
            raise ValueError('Unexpected bloom buffer calculation')
        result[start+1:start+5] = pack('<f', divisor*2)
    result[code+0x267:code+0x26D] = b'\x17' + bytes(5)  # ldc.i4.1
    return result


if __name__ == '__main__':
    source, target = map(Path, sys.argv[1:])
    patched = patch(source.read_bytes())
    with target.open('xb') as stream:
        stream.write(patched)
