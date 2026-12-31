"""Reusable harness for current DLL. Each arm is loaded in a private process."""
from pathlib import Path
import re,itertools,sys,os,subprocess,shutil,statistics as st,csv,hashlib,argparse
w=Path(__file__).resolve().parents[1]
out=w/'build'/'check083'
def setup():
 parser=argparse.ArgumentParser()
 parser.add_argument('--game',type=Path,required=True)
 parser.add_argument('--baseline',type=Path)
 parser.add_argument('--rounds',type=int,default=12)
 parser.add_argument('--toolchain',type=Path,default=Path('D:/Program Files/msys64/ucrt64/bin'))
 args=parser.parse_args()
 assert __debug__ and args.rounds>=6 and args.rounds%6==0
 args.game=args.game.resolve()
 assert args.game.parent not in out.parents
 assert hashlib.sha256(args.game.read_bytes()).hexdigest()=='0d5092393a1b9d8f1b75b0c93d8a8f65615a36a92c46e40349c2b66c733d0916'
 os.environ['PATH']=str(args.toolchain)+os.pathsep+os.environ['PATH']
 out.mkdir(exist_ok=True,parents=True)
 if args.baseline:
  args.baseline=args.baseline.resolve()
  assert hashlib.sha256((args.baseline/'EDF6CrowdPose.dll').read_bytes()).hexdigest()=='eb2a22d9ca7913048a6baae2de4fb393fd6de68900a31c08e8aca89823ae7957'
 return args
def build(args,name,extra=()):
 exe=out/(name+'.exe')
 subprocess.run([args.toolchain/'g++.exe','-std=c++20','-O3','-ffp-contract=off','-Wall','-Wextra','-Werror','-Wno-unused-function','-static','-m64','-municode','-Wl,--no-insert-timestamp,--dynamicbase,--nxcompat','tests/'+name+'.cpp','-o',os.path.relpath(exe,w),*extra],cwd=w,check=True)
 return exe
def copy(name,change=None,test=False,base=None):
 dll=out/(name+'.dll')
 ini=base or (w/('profiles/Test' if test else 'Mods/Plugins'))
 origin=base or w/'Mods/Plugins'
 shutil.copyfile(origin/'EDF6CrowdPose.dll',dll)
 cfg=(ini/'EDF6CrowdPose.ini').read_text(encoding='ascii')
 for key,value in (change or {}).items():
  cfg,n=re.subn('(?m)^'+key+r'=\d+$',key+'='+str(value),cfg)
  assert n==1,(key,n)
 dll.with_suffix('.ini').write_text(cfg,encoding='ascii')
 return dll
def call(exe,game,dll,*args,quiet=True):
 log=dll.with_suffix('.log');offset=log.stat().st_size if log.exists() else 0
 txt=subprocess.check_output([exe,game,dll,*map(str,args)],cwd=out,text=True,timeout=120)
 trace=log.read_bytes()[offset:].decode('ascii').splitlines() if log.exists() else []
 assert not quiet or not trace,(dll,trace[:2])
 assert not any(x.startswith(('REFUSED','SKIPPED','ERROR','WARNING')) for x in trace),[x for x in trace if x.startswith(('REFUSED','SKIPPED','ERROR','WARNING'))]
 return txt.splitlines(),trace
def write(name,items):
 with (out/(name+'.csv')).open('w',encoding='utf-8',newline='')as f:
  wr=csv.DictWriter(f,fieldnames=list(items[0]));wr.writeheader();wr.writerows(items)
def fields(x):return {a:int(b)for a,b in re.findall(r'(\w+)=(\d+)(?=\s|$)',x)}
def summary(a,b):
 delta=[100*(1-y/x)for x,y in zip(a,b)]
 med=st.median;lo,_,hi=st.quantiles(delta,n=4,method='inclusive')
 return dict(before=round(med(a),4),after=round(med(b),4),savings=round(med(delta),3),q25=round(lo,3),q75=round(hi,3),wins=sum(x>0 for x in delta),pairs=len(a))
def variants(args,pairs):
 for t in range(args.rounds):
  seq=list(itertools.permutations(pairs))
  yield t,seq[t%len(seq)]
