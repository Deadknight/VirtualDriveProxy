#!/usr/bin/env python3
"""Read-only status polling. Records no positions, raw packets, keys or pairing secrets."""
import argparse, json, subprocess, time, math, statistics
from pathlib import Path
NAMES={1:'GPS',2:'Compass',3:'Speed',4:'RPM',7:'Parking brake',8:'Gear',11:'Environment',13:'Driving status',14:'Dead reckoning',19:'Accelerometer',20:'Gyroscope',21:'GPS satellites'}

def ids(obj):
    return {int(v) for row in (obj or {}).values() if isinstance(row,list) for v in row if isinstance(v,int)} if isinstance(obj,dict) else set()

def record(s):
    v=s.get('vehicle') or {}; d=s.get('sensor_diag'); m=s.get('motion_diag') or {}
    if not isinstance(d,dict) or not isinstance(d.get('meters'),dict): raise ValueError('Stage 6 sensor_diag missing')
    return {'utc':time.time(),'session':v.get('session'),'active':v.get('active'), 'advertised':sorted(ids(v.get('sensor_channels'))),'requested':sorted(ids(v.get('requested'))),'speed_kph':s.get('speed_kph'),'speed_fresh':s.get('speed_fresh'),'imu_used':m.get('hu_imu_used'),'axis_setting':m.get('hu_imu_axis'),'sensor_diag':d}

def summarize(rows):
    groups={}
    for r in rows:
        if 'error' in r or r.get('active') is not True:continue
        groups.setdefault(r.get('session'),[]).append(r)
    out=[]
    for session,rs in groups.items():
        adv=set().union(*(set(r['advertised']) for r in rs)); req=set().union(*(set(r['requested']) for r in rs)); sensors={}
        for sid,name in NAMES.items():
            a=[r['sensor_diag']['meters'].get(str(sid),[0,0,-1,0]) for r in rs]; hz=[m[3] for m in a if len(m)==4 and m[3]>0 and math.isfinite(m[3])];
            sensors[str(sid)]={'name':name,'advertised':sid in adv,'requested':sid in req,'received_session_max':max(m[0] for m in a),'invalid_session_max':max(m[1] for m in a),'median_arrival_hz':round(statistics.median(hz),2) if hz else None}
        out.append({'session':session,'polls':len(rs),'imu_used_polls':sum(r['imu_used'] is True for r in rs),'sensors':sensors})
    return out

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--ws',default='ws://192.168.1.166:80/ws');p.add_argument('--seconds',type=int,default=90);p.add_argument('--interval',type=float,default=1.);a=p.parse_args()
    if not 1<=a.seconds<=1800 or not .5<=a.interval<=10:p.error('seconds 1..1800; interval .5..10')
    d=Path.home()/'Downloads';d.mkdir(exist_ok=True);path=d/('VirtualDrive-HU-'+time.strftime('%Y%m%d-%H%M%S')+'.jsonl');rows=[];end=time.monotonic()+a.seconds;control=Path(__file__).with_name('control.py')
    print('Read only. Use while parked or passenger-operated; no changes to AA.',flush=True)
    with path.open('x') as f:
        try:
            while time.monotonic()<end:
                try:r=record(json.loads(subprocess.check_output(['python3',str(control),a.ws,'status'],timeout=8,stderr=subprocess.STDOUT)))
                except Exception as e:r={'utc':time.time(),'error':str(e)[:300]}
                rows.append(r);f.write(json.dumps(r,allow_nan=False)+'\n');f.flush()
                if 'error' in r:print(r['error'],flush=True)
                else:
                    d=r['sensor_diag'];print('session',r['session'],'speed',r['speed_kph'],'axis',d.get('auto_axis'),'confidence',d.get('confidence'),'IMU active',r['imu_used'],flush=True)
                time.sleep(min(a.interval,max(0,end-time.monotonic())))
        except KeyboardInterrupt:pass
    summary=path.with_suffix('.summary.json');summary.write_text(json.dumps(summarize(rows),indent=2)+'\n');print('Report:',path,'\nSummary:',summary)
if __name__=='__main__':main()
