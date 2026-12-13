#!/usr/bin/env python3
"""Stationary DHU lab only. Explicit short tone or motor run; always stop."""
import argparse, json, subprocess, sys, time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('mode',choices=['tone','motor']);p.add_argument('--ws',default='ws://192.168.1.166:80/ws');a=p.parse_args()
control=Path(__file__).resolve().with_name('control.py')
def cmd(action):
    proc=subprocess.run([sys.executable,str(control),a.ws,action],capture_output=True,text=True,timeout=8)
    try: result=json.loads(proc.stdout)
    except ValueError: raise RuntimeError(proc.stderr or proc.stdout or 'No response')
    return result
out=Path.home()/'Downloads'/f'VirtualDriveProxy-{a.mode}-{time.strftime("%Y%m%d-%H%M%S")}.jsonl'
out.parent.mkdir(parents=True,exist_ok=True)
def log(s):
    with out.open('a') as f:f.write(json.dumps(s)+'\n')
    print(json.dumps({k:s.get(k) for k in ['armed','gain','speed_kph','speed_fresh','bench_hold','focus','started','mixed','reason','audio_diag','error']}),flush=True)
print('Keep music playing. Change DHU speed NOW (e.g. speed 5). Test only while parked/on emulator.',flush=True)
armed=False;attempted=False
try:
    deadline=time.monotonic()+45
    while time.monotonic()<deadline:
        s=cmd('status');log(s)
        if not s.get('audio_diag'):sys.exit('Upload v0.2.1 first')
        if (s.get('speed_fresh') or s['audio_diag'].get('test_speed_enabled')) and s.get('focus') and s.get('started') and s.get('bench_enabled'):
            synthetic=s['audio_diag'].get('test_speed_enabled')
            h=s if synthetic else cmd('hold-bench');log(h)
            if (synthetic or h.get('bench_hold')) and not h.get('error'):
                attempted=True
                r=cmd('arm-tone' if a.mode=='tone' else 'arm-bench');log(r)
                if r.get('armed'):
                    armed=True;break
        time.sleep(.25)
    if not armed:sys.exit('No successful arm; change DHU speed again and retry')
    end=time.monotonic()+(5.5 if a.mode=='tone' else 10)
    while time.monotonic()<end:
        time.sleep(.5);log(cmd('status'))
finally:
    if attempted:
        try:log(cmd('stop'))
        except Exception as e:print('Stop request failed:',e,'(bench lease still applies)',file=sys.stderr)
    print('Report:',out)
