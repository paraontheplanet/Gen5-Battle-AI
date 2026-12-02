"""Re-run protected-pane comparisons with the exact compiled candidate."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

from check_damage import DEST, DEV, ROOT, build
from verify_compact import check_candidate

CP01=ROOT/'readonly/cp01'
CP03=ROOT/'readonly/cp03'
REPORT=DEV/'regression'


def recorded():
    build()
    output=REPORT/'installed'
    output.mkdir(exist_ok=True,parents=True)
    check_candidate(DEV/'work/addon.elf',DEST,output)


def suites():
    with TemporaryDirectory(prefix='pwt-integrated-suites-') as temp:
        restored=Path(temp)/'cp01'
        shutil.copytree(CP01,restored,ignore=shutil.ignore_patterns('__pycache__'))
        for file in (CP03/'baselines').glob('*.elf'):
            shutil.copyfile(file,restored/'work'/file.name)
        shutil.copyfile(DEV/'work/addon.elf',restored/'work/source/work/addon.elf')
        subprocess.run([sys.executable, str(CP03/'verify_regression.py'),str(restored),str(REPORT/'suites')],
                       check=True)


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('test', choices=('installed','suites'))
    {'installed':recorded,'suites':suites}[cli.parse_args().test]()
