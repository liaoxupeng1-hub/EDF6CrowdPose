"""Cost sum, contingency and equivalence checks in a private process only."""
import bench083 as b
import os,re,hashlib,shutil
b.out=out=b.w/'build'/'actor099'
args=b.setup()
dll=b.w/'Mods/Plugins/EDF6CrowdPose.dll'
digest=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
before=digest(dll)
for name,file in [('berserk087','actor098_basis'),('actor098','actor099_basis')]:
    text=(b.w/'tests'/(name+'.cpp')).read_text(encoding='utf-8')
    assert text.count('int wmain(int')==1
    (out/(file+'.inc')).write_text(text.split('int wmain(int')[0],encoding='utf-8')
exe=b.build(args,'actor099',['-Itests','-I'+os.path.relpath(out,b.w)])
proof=['Plugin SHA256 '+before,'Inert image SHA256 '+digest(args.game)]
for mode in range(4):
    props=(b.w/'profiles'/('Combat' if mode>=2 else 'Quiet')/'EDF6CrowdPose.ini').read_text(encoding='ascii')
    for key,value in [('BerserkerMatrix',True),('BerserkerRows',True),('BerserkerAhead',mode!=0),
                      ('BerserkerCost',mode==2),('BerserkerRowsClock',mode>=2),('BerserkerProbe',False)]:
        props,n=re.subn('(?m)^'+key+r'=\d+$',key+'='+str(int(value)),props)
        assert n==1,key
    location=out/('arms'+str(mode)+'.dll')
    shutil.copyfile(dll,location)
    location.with_suffix('.ini').write_text(props,encoding='ascii')
    assert digest(location)==before
    transcript,trace=b.call(exe,args.game,location,mode,quiet=mode<2)
    assert transcript and all(s.startswith('PASS ') for s in transcript)
    proof.extend(['profile '+str(mode)+' '+digest(location.with_suffix('.ini')),*transcript])
    print(*transcript,sep='\n',flush=True)
    costs=[b.fields(s) for s in trace if s.startswith('BERSERK_COST ')]
    rows=[b.fields(s) for s in trace if s.startswith('BERSERK_ROWS ')]
    if mode!=2:
        assert not costs and len(rows)==(6 if mode==3 else 0)
        continue
    assert len(costs)==12 and len(rows)==6
    keys='tid up table slots'.split()
    for row in rows:
        assert row['mixed']==8192 and row['shape']==4096 and row['other']==0
        subgroup=[c for c in costs if all(c[k]==row[k] for k in keys)]
        assert len(subgroup)==2
        for i,arm in enumerate(('old','trial')):
            (x,)=[c for c in subgroup if c['arm']==i]
            assert x['invalid']==0
            assert x['n']==row[arm]==sum(x[k]for k in ('ok','mixed','shape','other'))
            assert x['ok']==row[arm+'_ok'] and x['parts']==row[arm+'_parts']
            assert x['all_mode2']==x['all_mode4']==(4096 if i==0 else 0)
            assert x['mode2']+x['mode4']==x['mixed']
            assert x['all_numeric']==x['all_layout']==x['all_foreign']==0
            assert x['mixed_fallback']<=x['fallback']
            assert row[arm+'_ticks']==sum(x[k]for k in ('prep','put','finish','leave','reject','fallback'))
    proof.extend(s for s in trace if s.startswith(('BERSERK_COST ','BERSERK_ROWS ')))
assert before==digest(dll)
msg='PASS samples, weighted part counts, per-segment tick conservation, first mode 2/4 rejects, disabled and quiet profiles'
proof.append(msg)
print(msg,flush=True)
(out/'actor099-proof.txt').write_text('\n'.join(proof)+'\n',encoding='utf8')
