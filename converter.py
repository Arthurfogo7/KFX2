"""Executa ASS -> KFX1 -> KFX2 ou apenas KFX1 -> KFX2. Windows x64, Python 3.8+."""
import argparse
from pathlib import Path
import os
import struct
import subprocess
import sys

BASE = Path(__file__).resolve().parent
STAGE1 = BASE / "01_ASS_para_KFX"
RENDER = STAGE1 / "renderizar_kfx.exe"
CONVERT = BASE / "02_KFX_para_KFX2" / "converter_kfx2.exe"


def check_header(path, magic, expected=None):
    with path.open("rb") as fh:
        head = fh.read(32)
    if len(head) != 32:
        raise ValueError("Cabecalho incompleto em " + str(path))
    tag, size, w, h, fps, count, index, data = struct.unpack("<4s7I", head)
    if (tag != magic or size != 32 or (w, h) != (1280, 720)
            or not 10 <= fps <= 60 or not 1 <= count <= 3600 * fps
            or index != 32 or data != index + 28 * count
            or path.stat().st_size < data):
        raise ValueError("Cabecalho inesperado em " + str(path))
    if expected and (fps, count) != expected:
        raise ValueError("FPS ou numero de quadros divergente em " + str(path))
    return fps, count


def invoke(*args):
    print("+", subprocess.list2cmdline([str(x) for x in args]), flush=True)
    subprocess.run([str(x) for x in args], check=True)


def convert(src, ms, fps, mode, folder):
    render = src.suffix.lower() == ".ass"
    if not src.is_file():
        raise ValueError("Entrada nao encontrada: " + str(src))
    if not render and src.suffix.lower() != ".kfx":
        raise ValueError("A entrada deve ser .ass ou .kfx.")
    if render:
        if ms is None or not 1 <= ms <= 3600000 or not 10 <= fps <= 60:
            raise ValueError("Para ASS informe duracao em ms (1 a 3600000) e FPS de 10 a 60.")
    elif ms is not None:
        raise ValueError("O KFX ja contem a duracao. Informe apenas o caminho de entrada.")
    files = [CONVERT]
    if render:
        files += [RENDER, STAGE1 / "EustiaKaraokeCore.dll", STAGE1 / "VSFilterMod.dll",
                  STAGE1 / "calibracao.ass"]
    for file in files:
        if not file.is_file():
            raise ValueError("Falta " + str(file))
    first = folder / (src.stem + ".kfx") if render else src
    final = folder / (src.stem + ".kfx2")
    for dst in [final] + ([first, Path(str(first) + ".tmp")] if render else []):
        if dst.exists():
            raise ValueError("Arquivo ja existe: %s. Escolha outra pasta com --saida." % dst)
    folder.mkdir(parents=True, exist_ok=True)
    if render:
        invoke(RENDER, src, first, ms, fps)
        print("[OK] KFX intermediario preservado em", first, flush=True)
    expected = (fps, (ms * fps + 999) // 1000) if render else None
    timing = check_header(first, b"KFX1", expected)
    invoke(CONVERT, first, final, mode)
    check_header(final, b"KFX2", timing)
    print("[OK] %s | %d fps | %d quadros | modo %d" % (final, *timing, mode))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("entrada", type=Path, help="Arquivo ASS aplicado ou KFX1 pronto.")
    ap.add_argument("duracao_ms", type=int, nargs="?", help="Duracao total em milissegundos, somente para ASS.")
    ap.add_argument("--fps", type=int, default=None, help="10 a 60. Padrao para ASS: 60.")
    ap.add_argument("--modo", type=int, choices=(0,1,2,3), default=0, help="0 = sem perdas na segunda etapa.")
    ap.add_argument("--saida", type=Path, default=BASE / "saida", help="Pasta para arquivos novos.")
    opt = ap.parse_args()
    if opt.entrada.suffix.lower() == ".kfx" and opt.fps is not None:
        ap.error("A taxa de quadros vem do proprio KFX. Remova --fps.")
    if os.name != "nt":
        ap.error("As ferramentas prontas deste pacote sao para Windows x64.")
    try:
        convert(opt.entrada.resolve(), opt.duracao_ms, opt.fps if opt.fps is not None else 60,
                opt.modo, opt.saida.resolve())
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        print("[ERRO]", exc, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
