#!/usr/bin/env python3
"""Read-only HU gear diagnostics. Run while parked or with a passenger operating the terminal."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--seconds",type=int,default=45);p.add_argument("--ws",default="ws://192.168.1.166:80/ws");args=p.parse_args()
root=Path(__file__).resolve().parents[1];d=Path.home()/"Downloads";d.mkdir(exist_ok=True);path=d/("VirtualDrive-gear-"+time.strftime("%Y%m%d-%H%M%S")+".jsonl")
print("Read-only gear diagnostics. Keep vehicle stationary for gear checks.",flush=True)
with path.open("w") as f:
    until=time.monotonic()+max(1,args.seconds)
    while time.monotonic()<until:
        try:
            s=json.loads(subprocess.check_output(["python3",str(root/"tools/control.py"),args.ws,"status"],timeout=8))
            v=s.get("vehicle") or {}; m=s.get("motion_diag") or {}
            rec={"time":time.time(),"session":v.get("session"),"sensor_channels":v.get("sensor_channels"),"requested":v.get("requested"),"gear_sample":(v.get("samples") or {}).get("gear"),"speed_sample":(v.get("samples") or {}).get("speed_kph"),"motion_diag":m,"virtual_gear":s.get("gear"),"runtime":s.get("runtime"),"error":s.get("error")}
        except Exception as e: rec={"time":time.time(),"error":str(e)}
        line=json.dumps(rec,ensure_ascii=False);f.write(line+"\n");f.flush();print(line,flush=True);time.sleep(.5)
print("Report:",path)
