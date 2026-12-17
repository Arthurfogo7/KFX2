import subprocess,sys,os
from pathlib import Path
os.chdir(Path(__file__).resolve().parent)
cc=[sys.executable,'-m','ziglang','cc','-target','x86-windows-gnu','-O2','-s','-Wall','-Wextra']
subprocess.run(cc+['-shared','EustiaKaraokeCore.c','-o','../EustiaKaraokeCore.dll'],check=True)
subprocess.run(cc+['-municode','renderizar_kfx.c','-o','../renderizar_kfx.exe'],check=True)
