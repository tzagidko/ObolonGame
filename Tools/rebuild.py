"""Rebake a working copy. Requires Python 3.12, never UE Python."""
from pathlib import Path
import sys,subprocess
d=Path(__file__).resolve().parent
for task in ('prepare','height','build','route','authoring','glb','atlas','verify'):
    subprocess.run([sys.executable,str(d/(task+'.py'))],check=True)
