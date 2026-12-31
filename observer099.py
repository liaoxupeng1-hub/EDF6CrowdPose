"""Read-only 0.9.9 detailed report. Select an individual launch, 1-based."""
import argparse,collections,sys
from pathlib import Path

def require(b,field):
    if not b:raise ValueError(field)
def fields(line):
    parts=line.split()[1:]
    data={k:int(v) for k,v in (p.split('=',1) for p in parts)}
    require(len(parts)==len(data)and all(0<=v<2**64 for v in data.values()),'bad field or duplicate')
    return data
def validate(line):
    a=fields(line); k=line.split()[0]
    require(a['up'] and a['tid'],'missing timestamp')
    if k=='STATE_WAIT':
        require(a['hz'] and a['n'] and a['peak_bad']<=1,'state header')
        require(a['none']+a['multi']+a['invalid']<=a['n'],'invalid states')
        require(a['pairs']>=a['n']-a['invalid']-a['none']+a['multi'],'incomplete pairs')
        require(a['signal']+a['cleanup']<=a['ticks'] and a['peak_signal']+a['peak_cleanup']<=a['peak']<=a['ticks'],'state time')
    elif k=='STEP_WORK':
        require(1<=a['ordinal']<=3 and a['hz'],'step header')
        for i in '0123':
            require(a['samples'+i]<=a['n'+i] and max(a['peak'+i],a['sampled'+i])<=a['t'+i],'step totals')
            require(a['samples'+i] or a['cycles'+i]==a['sampled'+i]==0,'cycles without samples')
    elif k=='BERSERK_COST':
        require(a['ok']+a['mixed']+a['other']+a['shape']==a['n']and a['arm']<=1,'actor totals')
        require(a['mode2']+a['mode4']<=a['mixed'] and a['mixed_fallback']<=a['fallback'],'mixed')
    elif k=='AREA_TAIL':
        require(all(a[j+'_native']<=a[j]for j in ['first','second']),'tail')
    else:raise ValueError(k)
    return a

def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('log',type=Path)
    cli.add_argument('--session',type=int,default=-1)
    args=cli.parse_args()
    lines=args.log.read_text('utf-8-sig',errors='replace').splitlines()
    if any(l.startswith('WATCH_START ')for l in lines):
        for l in lines:
            if l.startswith('WATCH_'): print(l)
        return
    sessions=[i for i,t in enumerate(lines) if t.startswith('CrowdPose ')]
    j=len(sessions) if args.session==-1 else args.session
    require(1<=j<=len(sessions),'session unavailable')
    selected=lines[sessions[j-1]:sessions[j] if j<len(sessions) else None]
    require(selected[0]=='CrowdPose 0.9.9 installed','wrong version')
    print('Session',j,'of',len(sessions),'complete records only. Times include long intervals.')
    for i,line in enumerate(selected):
        k=line.partition(' ')[0]
        if k not in {'STEP_WORK','STATE_WAIT','AREA_TAIL','BERSERK_COST'}:continue
        try:
            t=validate(line)
            if k=='STEP_WORK':
                costs=['%.3f'%(1000*t['t'+c]/t['hz']/t['n'+c]) if t['n'+c] else '-' for c in '0123']
                print(t['up'],'step',t['ordinal'],'mean ms per call (+20 pre objects post)',*costs)
            if k=='STATE_WAIT':
                print(t['up'],'state peak ms, nested signal and cleanup ms in that peak',
                      *(round(t[q]*1000/t['hz'],4)for q in ('peak','peak_signal','peak_cleanup')),
                      'peak incomplete',t['peak_bad'],'unpaired',t['invalid'])
            if k=='AREA_TAIL':print(t['up'],'resolved after prefix',*[t[q]-t[q+'_native']for q in ('first','second')])
            if k=='BERSERK_COST':
                print(t['up'],hex(t['table']),t['slots'],'arm',t['arm'],'accepted samples',t['ok'],
                      'aggregate ticks (prep put finish leave reject native)',
                      *[t[q] for q in 'prep put finish leave reject fallback'.split()],'invalid',t['invalid'])
        except (ValueError,KeyError) as e:
            print('Incomplete record at line',sessions[j-1]+i+1,e,file=sys.stderr)
if __name__=='__main__':main()
