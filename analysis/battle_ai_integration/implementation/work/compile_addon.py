"""Compile the fixed-address freestanding addon. Run from the package root."""
from pathlib import Path
import subprocess,sys
ROOT=Path(__file__).resolve().parent
cmd=[sys.executable,'-m','ziglang','cc','-target','arm-freestanding-eabi',
 '-mcpu=arm946e_s','-mthumb','-Oz','-g','-ffreestanding','-fno-builtin',
 '-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables',
 '-mllvm','-inline-threshold=0','-mllvm','-enable-machine-outliner=always',
 '-fdata-sections','-ffunction-sections','-nostdlib',
 '-Wl,-T,work/addon.ld','-Wl,-e,addon_dispatch',
 'work/shin_core.c','work/bw2_adapter.c','work/hooks.S','-o','work/addon.elf']
subprocess.run(cmd,cwd=ROOT.parent,check=True)
print('Built mixed ARM C / Thumb guard using BX interworking; see ELF symbols.')
