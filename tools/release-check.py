#!/usr/bin/env python3
"""Read-only lab/release observer; it never arms, changes speed or controls AA."""
import argparse,json,subprocess,sys,time,urllib.request
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--proxy',default='http://192.168.1.166');p.add_argument('--seconds',type=int,default=120);p.add_argument('--interval',type=float,default=5);p.add_argument('--expect-playing',action='store_true');p.add_argument('--min-playing-ratio',type=float,default=.95);p.add_argument('--min-sessions',type=int,default=0);p.add_argument('--max-p99-us',type=int,default=2000);a=p.parse_args()
if a.seconds<1 or a.interval<2 or not 0<=a.min_playing_ratio<=1:p.error('seconds >= 1, interval >= 2, ratio 0..1')
base=a.proxy.rstrip('/');ws=base.replace('https://','wss://',1).replace('http://','ws://',1)+'/ws';control=Path(__file__).with_name('control.py');out=Path.home()/'Downloads'/('VirtualDrive-release-'+time.strftime('%Y%m%d-%H%M%S')+'.jsonl');out.parent.mkdir(parents=True,exist_ok=True)
def get(path):
    with urllib.request.urlopen(base+path,timeout=5) as r:return json.load(r)
def status():
    result=subprocess.run([sys.executable,str(control),ws,'status'],capture_output=True,text=True,timeout=8)
    return json.loads(result.stdout)
start=time.monotonic();sessions=set();n=playing=errors=0;previous=None;delta=0;maxp=0;quarantine=False;initial_errors=None;last_errors=None;last_calls=None;call_reset=False
print('Read-only sampling; perform DHU tests separately. Output:',out,flush=True)
try:
    while time.monotonic()-start<a.seconds:
        row={'timestamp':time.strftime('%Y-%m-%dT%H:%M:%S%z')};n+=1
        try:
            hooks=get('/wasm-hooks-runtime');m=next(x['runtime'] for x in hooks if x['name']=='virtualdrive');row['host']=m
            quarantine|=bool(m['quarantined']);maxp=max(maxp,m.get('p99_us_upper') or 0)
            if initial_errors is None:initial_errors=m['errors']
            last_errors=m['errors'];calls=m['calls'];call_reset|=last_calls is not None and calls<last_calls;last_calls=calls
            s=status();row['guest']=s
            if s.get('error'):raise RuntimeError(s['error'])
            if s.get('vehicle',{}).get('active'):sessions.add(s['vehicle'].get('session'))
            current=s.get('mixed',0)
            if previous is not None:delta+=max(0,current-previous) if current>=previous else 0
            previous=current
            if s.get('runtime',{}).get('state')=='playing' and s.get('armed'):playing+=1
            print(row['timestamp'],s.get('runtime',{}).get('state'), 'speed',s.get('speed_kph'),'mixed',current,'p99<=',m.get('p99_us_upper'),'quarantine',m['quarantined'],flush=True)
        except Exception as e:errors+=1;row['error']=str(e);print(row['timestamp'],'ERROR',e,flush=True)
        with out.open('a') as f:f.write(json.dumps(row)+'\n')
        time.sleep(min(a.interval,max(0,a.seconds-(time.monotonic()-start))))
except KeyboardInterrupt:print('Interrupted; partial report retained.')
ratio=playing/max(1,n);checks={'no_sample_errors':errors==0,'no_quarantine':not quarantine,'no_host_error_growth':initial_errors is not None and initial_errors==last_errors,'no_counter_reset':not call_reset,'p99_within_target':0<maxp<=a.max_p99_us,'sessions':len(sessions)>=a.min_sessions}
if a.expect_playing:checks.update(playing_ratio=ratio>=a.min_playing_ratio,mixing_progress=delta>0)
summary={'samples':n,'playing_ratio':ratio,'mixed_delta':delta,'sessions':sorted(x for x in sessions if x is not None),'max_reported_p99_us_upper':maxp,'checks':checks,'pass':all(checks.values())};out.with_suffix('.summary.json').write_text(json.dumps(summary,indent=2)+'\n');print(json.dumps(summary,indent=2));print('Report:',out);sys.exit(0 if summary['pass'] else 1)
