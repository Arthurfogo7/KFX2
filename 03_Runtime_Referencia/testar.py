"""Build and test the portable KFX2 reference player with the authoring kit."""
import argparse
from importlib.util import find_spec
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import runpy
import shutil
import subprocess
import sys

here = Path(__file__).resolve().parent
codec = here.parent / "02_KFX_para_KFX2"

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--cc", choices=["auto","gcc","zig"], default="auto")
    opt = ap.parse_args()
    if not (codec / "api/kfx2.h").is_file():
        ap.error("Place this folder alongside 02_KFX_para_KFX2 first.")
    zig = [shutil.which("zig"),"cc"] if shutil.which("zig") else None
    if not zig and find_spec("ziglang") is not None:
        zig = [sys.executable,"-m","ziglang","cc"]
    use_zig = opt.cc == "zig" or (opt.cc == "auto" and
              (os.name == "nt" or not shutil.which("gcc")) and zig)
    if use_zig:
        if not zig:
            ap.error("Zig is required for --cc zig.")
        cc = zig
        if os.name == "nt":
            arch = "x86_64" if sys.maxsize > 2**32 else "x86"
            cc += ["-target",arch+"-windows-gnu"]
    else:
        if not shutil.which("gcc"):
            ap.error("Install GCC or Zig.")
        cc = ["gcc"]
    subprocess.run([sys.executable,str(codec/"compilar.py"),"--cc","zig" if use_zig else "gcc"],
                   check=True)
    ext = ".exe" if os.name == "nt" else ""
    fixture_factory = runpy.run_path(str(codec/"testes/testar.py"))["create"]
    with TemporaryDirectory(prefix="KFX2 runtime ") as temp:
        t = Path(temp)
        src, fixture = t/"fixture.kfx", t/"fixture.kfx2"
        fixture_factory(src)
        subprocess.run([str(codec/"build"/("converter_kfx2"+ext)),str(src),str(fixture),"0"],check=True)
        exe = t/("test_player"+ext)
        flags = ["-O2","-std=gnu11"]
        flags += ["-municode"] if os.name == "nt" else ["-D_FILE_OFFSET_BITS=64","-pthread"]
        subprocess.run(cc+flags+[
            "-I"+str(here),"-I"+str(codec/"api"),"-I"+str(codec/"src"),"-I"+str(codec/"zstd"),
            str(here/"kfx2_player.c"),str(here/"test_player.c"),str(codec/"api/kfx2.c"),
            str(codec/"build/zstd.o"),"-o",str(exe)],check=True)
        subprocess.run([str(exe),str(fixture)],check=True)

if __name__ == "__main__":
    main()
