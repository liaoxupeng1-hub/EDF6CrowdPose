"""Reproduce real-time stall reports against the production DLL, outside EDF6."""
import sys,hashlib,time,subprocess,shutil,os,re
import bench083 as b
b.out=d=b.w/'build'/'watch099'
a=b.setup()
exe=b.build(a,'watch099')
binary=b.w/'Mods/Plugins/EDF6CrowdPose.dll'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
out=['CrowdPose SHA256 '+sha(binary),'Game SHA256 '+sha(a.game)]
def values(line):
 return dict(s.split('=',1)for s in line.split()[1:])
def number(line):return {k:int(v) for k,v in values(line).items()}
for arg,pf in [(0,'Combat'),(1,'Combat'),(2,'Quiet'),(3,'Combat')]:
 dll=d/('sample'+str(arg)+'.dll')
 ini=dll.with_suffix('.ini')
 hang=dll.with_suffix('.hang.log')
 log=dll.with_suffix('.log')
 shutil.copyfile(binary,dll)
 text=(b.w/'profiles'/pf/'EDF6CrowdPose.ini').read_text('ascii')
 if arg==0:text=text.replace('HangThresholdMs=3000','HangThresholdMs=1000')
 if arg==1:text=text.replace('HangWatch=1','HangWatch=0')
 if arg==3:hang.mkdir(exist_ok=True)
 ini.write_text(text,'ascii')
 def size(f):return f.stat().st_size if f.is_file() else 0
 start=size(hang);offset=size(log)
 def read(f,where):return f.read_bytes()[where:].decode('ascii').splitlines() if f.is_file()else []
 with subprocess.Popen([exe,a.game,dll,str(arg)],cwd=d,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE) as p:
  try:
   if arg==0:
    for j,expect in enumerate(['state','state_signal','bomb','physics_pre','objects20'],1):
     lab=p.stdout.readline().strip()
     assert lab==f'BLOCK {j}'.encode(),lab
     end=time.monotonic()+8
     while True:
      events=[s for s in read(hang,start) if s.startswith('WATCH_STALL ')]
      if len(events)>=j:break
      assert time.monotonic()<end,(expect,events)
      time.sleep(.04)
     event=values(events[-1]);assert event['stage']==expect,(event,expect)
     assert event['step']=='2' and int(event['since_ms'])>=1000 and int(event['cpu_us'])>=0
     assert int(event['view_tid'])>0 and event['view_tid']!=event['tid'] and int(event['views'])>0
     assert int(event['depth'])==(4 if j==3 else 0)
     assert p.poll() is None
     print('PASS read before release',events[-1],flush=True)
     p.stdin.write(b'x');p.stdin.flush()
     if j==2:
      held=p.stdout.readline().split();assert held[0]==b'HELD'
      duration=int(held[1]);assert duration>0
   stdout,err=p.communicate(timeout=17)
   assert p.returncode==0,(stdout,err)
  except Exception:
   if p.poll() is None:p.kill()
   print('Stopped fixture',arg,p.communicate())
   raise
 trace=read(log,offset)
 notices=read(hang,start)
 if arg==0:
  assert sum(x.startswith('WATCH_START ')for x in notices)==1
  assert sum(x.startswith('WATCH_RESUME ')for x in notices)==5,notices
  assert sum(x.startswith('WATCH_STALL ')for x in notices)==5
  out.extend(notices)
  a1=[number(x)for x in trace if x.startswith('STATE_WAIT ')]
  a2=[number(x)for x in trace if x.startswith('STEP_WORK ')]
  assert sum(x['multi']for x in a1)==1 and sum(x['invalid']for x in a1)==1,a1
  assert max(x['peak_signal']for x in a1)>0
  assert sum(x['signal']for x in a1)>=duration
  out.append('Direct reference hold ticks '+str(duration))
  assert {x['ordinal'] for x in a2}=={1,2,3}
  for x in a2:
   assert x['n1']==x['n3']==x['n0'] and x['n2']==0,x
   for i in '0123':
    assert x['samples'+i]<=x['n'+i] and x['sampled'+i]<=x['t'+i]
  assert all(sum(x['samples'+i] for x in a2)>0 for i in '013')
  out.extend(x for x in trace if x.startswith(('STEP_WORK ','STATE_WAIT ')))
 else:
  assert not notices
  if arg==2:assert not trace
  if arg==1:assert not any('ACTIVE HangWatch'in s for s in trace)
 out.append('PASS profile='+pf+' mode='+str(arg)+' ini='+sha(ini))
out+=['PASS while blocked, independent view, resume, nested blast, conditional signal, malformed pair, disabled, quiet and unwritable watch log']
(b.w/'evidence').mkdir(exist_ok=True)
(b.w/'evidence/watch099-proof.txt').write_text('\n'.join(out)+'\n',encoding='utf-8')
print(out[-1])
