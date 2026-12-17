"""Testes locais de KFX2 com quadros sintéticos. Requer a compilação nativa."""
from pathlib import Path
from tempfile import TemporaryDirectory
from struct import pack
import os
import random
import subprocess

BIN = Path(__file__).resolve().parents[1] / "build"
EXT = ".exe" if os.name == "nt" else ""
CONVERTER = BIN / ("converter_kfx2" + EXT)
READER = BIN / ("ler_quadro" + EXT)
W, H, N = 1280, 720, 66

def invoke(*argv, ok=True):
    result = subprocess.run([str(arg) for arg in argv], capture_output=True)
    if (result.returncode == 0) != ok:
        raise AssertionError((argv, result.returncode, result.stderr[:300], result.stdout[:300]))
    return result.stdout

def frame(i):
    if i in (12, 13, 31, 65):
        return 0, 0, 0, 0, b""
    x, y, w, h = (i // 6) * 17, i // 12, 48, 3
    if i == 60:
        x, y = W-w, H-h
    # Faixas transparente, constante e variável. Alpha pré-multiplicado.
    row = bytes(64) + bytes([80, 77, 14, 127])*16 + bytes([i, 46, 142, 210])*16
    return x, y, w, h, row*h

def create(path):
    start = 32 + N*28
    head = pack("<4s7I", b"KFX1", 32, W, H, 60, N, 32, start)
    idx, data = bytearray(), bytearray()
    for i in range(N):
        x, y, w, h, crop = frame(i)
        if not crop:
            idx += bytes(28)
            continue
        kind = 1
        if i == 3:
            # LZ4 de teste. Primeiro zero literal, mais 63 zeros por cópia e o restante literal.
            n = len(crop)-64-15
            crop = bytes([31,0,1,0,44,240]) + bytes([255])*(n//255) + bytes([n%255]) + crop[64:]
            kind = 2
        idx += pack("<7I", x, y, w, h, start+len(data), len(crop), kind)
        data += crop
    path.write_bytes(head + idx + data)

def expected(i):
    x, y, w, h, crop = frame(i)
    full = bytearray(W*H*4)
    for j in range(h):
        p = ((y+j)*W+x)*4
        full[p:p+4*w] = crop[4*w*j:4*w*(j+1)]
    return full

def check(tmp):
    src, dst = tmp/"exemplo.kfx", tmp/"exemplo.kfx2"
    create(src)
    assert b"Modo 0" in invoke(CONVERTER, src, "-s")
    for q in range(4):
        out = dst if not q else tmp/("modo%d.kfx2"%q)
        assert b"[OK]" in invoke(CONVERTER, src, out, q)
    print("[OK] Estimativa e quatro modos do conversor")
    original = dst.read_bytes()
    assert original[:4] == b"KFX2"
    invoke(CONVERTER, src, dst, 0, ok=False)
    assert dst.read_bytes() == original
    order = list(range(N)) + [29,30,31,32,14,60,64,65,4,4,1,0]
    order += random.Random(127).choices(range(N), k=150)
    result = invoke(READER, dst, *order).decode().splitlines()
    assert result[0] == "1280x720 fps=60 frames=66" and len(result) == len(order)+1
    for i, line in zip(order, result[1:]):
        x, y, w, h, _ = frame(i)
        assert line == f"frame={i} x={x} y={y} w={w} h={h} stride={w*4}"
    for i in (0, 3, 11, 12, 13, 14, 29, 30, 31, 32, 59, 60, 64, 65):
        assert invoke(READER, "--bgra", dst, i) == expected(i), i
    assert invoke(READER, "--bgra", dst, "500ms") == expected(30)
    assert invoke(READER, "--bgra", dst, "1099ms") == expected(65)
    print("[OK] Leitura por indice e tempo, buscas e BGRA com transparencia")
    for bad in ("-1", "66", "1100ms", "18446744073709551615ms"):
        invoke(READER, dst, bad, ok=False)
    bad = tmp/"invalido.kfx2"
    for v in (b"XXXX"+original[4:], original[:-1], original[:32]+pack("<I",W)+original[36:],
              original[:56]+pack("<I",2)+original[60:]):
        bad.write_bytes(v)
        invoke(READER, bad, ok=False)
    corrupt = bytearray(original)
    corrupt[32+N*28] ^= 1
    bad.write_bytes(corrupt)
    invoke(READER, bad, "0", ok=False)
    print("[OK] Limites, arquivo existente, indice e bloco corrompido")

if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Rode sem a opcao -O do Python.")
    if not CONVERTER.exists() or not READER.exists():
        raise SystemExit("Execute python compilar.py primeiro.")
    with TemporaryDirectory(prefix="KFX2 teste ") as root:
        check(Path(root))
