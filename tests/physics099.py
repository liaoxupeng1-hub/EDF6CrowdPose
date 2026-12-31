"""Verify the 099 bounded two-pass area property reads on a private fixture."""
from pathlib import Path
import argparse,hashlib,os,subprocess
def sha(x):return hashlib.sha256(x.read_bytes()).hexdigest()
def main():
 if not __debug__:raise RuntimeError("Assertions must be enabled")
 p=Path(__file__).resolve().parents[1]
 a=argparse.ArgumentParser()
 a.add_argument('--game',required=True,type=Path)
 a.add_argument('--toolchain',type=Path,default=Path('D:/Program Files/msys64/ucrt64/bin'))
 args=a.parse_args()
 g=args.game.resolve()
 assert sha(g)=='0d5092393a1b9d8f1b75b0c93d8a8f65615a36a92c46e40349c2b66c733d0916'
 b=p/'build/physics099'
 assert g.parent not in b.resolve().parents
 b.mkdir(parents=True,exist_ok=True)
 tc=args.toolchain.resolve()
 os.environ['PATH']=str(tc)+os.pathsep+os.environ['PATH']
 out=b/'physics099.exe'
 subprocess.run([tc/'g++.exe','-std=c++20','-O3','-ffp-contract=off','-Wall','-Wextra','-Werror','-Wno-unused-function','-static','-m64','-municode','-Wl,--no-insert-timestamp,--dynamicbase,--nxcompat','tests/physics099.cpp','-o',str(out.relative_to(p))],cwd=p,check=True)
 run=subprocess.run([out,g],cwd=b,text=True,capture_output=True,check=True,timeout=60)
 assert 'PASS 5376 property combinations' in run.stdout
 proof='Image '+sha(g)+'\nFixture '+sha(out)+'\nSource '+sha(p/'src/physics099.h')+'\n'+run.stdout
 (b/'proof.txt').write_text(proof,encoding='ascii')
 print(proof)
if __name__=='__main__':main()
