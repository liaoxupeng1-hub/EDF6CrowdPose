import csv,hashlib,statistics as st,sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
import observer099 as obs
if not __debug__:raise RuntimeError('Use assertions')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
release=sha(root/'Mods/Plugins/EDF6CrowdPose.dll')
ev=root/'evidence'
sw=(root/'build/sweep099.csv').read_text('ascii').splitlines()
assert sw[0].startswith('PASS 480000')
jobs=list(csv.reader(sw[1:]))
assert len(jobs)==192 and len({tuple(r[:3]) for r in jobs})==192
proof=['CrowdPose SHA256 '+release,'Tested source SHA256 '+sha(root/'src/sweep.h'),sw[0]]
for variant in range(4):
 for shape in (3,4):
  d=[100*(1-int(v[4])/int(v[3]))for v in jobs if int(v[1])==shape and int(v[2])==variant]
  assert len(d)==24
  proof.append(f'local paired savings median, n={shape}, variant={variant} {st.median(d):.2f}% ({sum(x>0 for x in d)}/24)')
for name,tag in [('actor099-proof','BERSERK_COST'),('watch099-proof','STEP_WORK'),('watch099-proof','STATE_WAIT')]:
 data=(ev/(name+'.txt')).read_text('utf-8-sig')
 assert release in data.lower() and 'PASS' in data
 rows=[s for s in data.splitlines() if s.startswith(tag+' ')]
 assert rows
 for row in rows:
  obs.validate(row)
  try:obs.validate(row+' tid=1')
  except ValueError:pass
  else:raise AssertionError(tag)
 proof.append('PASS '+name+' '+tag+' '+str(len(rows)))
assert '5376 property combinations' in (ev/'physics099-proof.txt').read_text()
obs.validate('AREA_TAIL tid=1 up=5000 first=1 second=7 first_native=0 second_native=7')
for bad in ['AREA_TAIL tid=1 up=5000 first=1 second=7 first_native=2 second_native=0','AREA_TAIL tid=1 up=5000 first=-1 second=7 first_native=0 second_native=0']:
 try:obs.validate(bad)
 except ValueError:pass
 else:raise AssertionError(bad)
proof.append('PASS 0.9.9 checks')
(ev/'check099-proof.txt').write_text('\n'.join(proof)+'\n',encoding='ascii')
print('\n'.join(proof))
