"""Compila o conversor e o exemplo com GCC/MinGW ou Zig. Somente biblioteca padrão."""
import argparse
from importlib.util import find_spec
from pathlib import Path
import os
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parent

def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--cc", choices=["auto", "zig", "gcc"], default="auto")
    cli.add_argument("--windows", choices=["x86", "x86_64"], help="Compilação cruzada com Zig.")
    opts = cli.parse_args()
    win = bool(opts.windows) or os.name == "nt"
    zig = [shutil.which("zig"), "cc"] if shutil.which("zig") else None
    if not zig and find_spec("ziglang") is not None:
        zig = [sys.executable, "-m", "ziglang", "cc"]
    if opts.windows and opts.cc == "gcc":
        cli.error("--windows requer Zig.")
    use_zig = bool(opts.windows or opts.cc == "zig" or
                   (opts.cc == "auto" and (win or not shutil.which("gcc")) and zig))
    if use_zig:
        if not zig:
            cli.error("Zig indisponível. Instale o Zig ou o pacote ziglang do Python.")
        cc = zig
        if win:
            arch = opts.windows or ("x86_64" if sys.maxsize > 2**32 else "x86")
            cc += ["-target", arch + "-windows-gnu"]
    else:
        if not shutil.which("gcc"):
            cli.error("Instale GCC/MinGW ou Zig. Veja LEIA-ME.md.")
        cc = ["gcc"]
    out = "build" if not opts.windows else "build-" + opts.windows
    (root / out).mkdir(exist_ok=True)
    cc += ["-O2", "-std=gnu11", "-Iapi", "-Isrc", "-Izstd"]
    if not win:
        cc += ["-D_FILE_OFFSET_BITS=64", "-pthread"]
    def run(args):
        print("+", subprocess.list2cmdline(cc + args), flush=True)
        subprocess.run(cc + args, cwd=root, check=True)
    obj = out + "/zstd.o"
    run(["-c", "zstd/zstd.c", "-o", obj])
    for name, source in [("converter_kfx2", ["src/converter.c"]),
                         ("ler_quadro", ["exemplos/ler_quadro.c", "api/kfx2.c"])]:
        exe = out + "/" + name + (".exe" if win else "")
        run(source + [obj] + (["-municode"] if win else []) + ["-o", exe])
    print("[OK]", root / out)

if __name__ == "__main__":
    main()
