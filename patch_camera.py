"""Enable the game's existing per-eye projection path on the supported Steam build."""
from hashlib import sha256
from pathlib import Path
from struct import pack
import sys

original = "5cf071b3717923ab22111754867f8091f9977c7088bcca82963d34f033688d97"


def patch(data):
    if sha256(data).hexdigest() != original:
        raise ValueError("Expected the original Assembly-CSharp.dll from depot 15561")

    # OVRCameraRig.ConfigureCamera, .text RVA 0x2000, 12-byte fat method header.
    # Replace only the symmetric aspect assignment. Keep the field of view for
    # scripts reading it, and preserve the game's near and far clip distances.
    code = 0x19634 - 0x2000 + 0x200 + 12
    start, end = code + 0x3D, code + 0x5C
    def call(token):
        return b'\x6f' + pack('<I', token)

    camera = b'\x07'  # ldloc.1
    body = b''.join((
        camera,
        b'\x28' + pack('<I', 0x060002F8),  # OVRManager.get_display
        b'\x03',                          # ldarg.1 (eye)
        camera, call(0x0A0004F5),          # Camera.get_nearClipPlane
        camera, call(0x0A0004F4),          # Camera.get_farClipPlane
        call(0x060002CB),                  # OVRDisplay.GetProjection
        call(0x0A0004F6),                  # Camera.set_projectionMatrix
    ))
    if len(body) > end - start or data[start] != 7 or data[end] != 7:
        raise ValueError("Unexpected camera method layout")
    patched = bytearray(data)
    patched[start:end] = body.ljust(end - start, b'\0')

    # OVRDisplay.ConfigureEyeTexture. Don't inherit desktop MSAA from the
    # launcher. Resolve each native-resolution pixel once on the mobile GPU.
    eye = 0x1A0EC - 0x2000 + 0x200 + 12
    patched[eye+0x61:eye+0x76] = b'\x17' + bytes(20)  # ldc.i4.1, padding
    return patched


if __name__ == '__main__':
    source, target = map(Path, sys.argv[1:])
    patched = patch(source.read_bytes())
    with target.open('xb') as stream:
        stream.write(patched)
