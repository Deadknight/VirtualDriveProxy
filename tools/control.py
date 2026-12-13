#!/usr/bin/env python3
"""Independent trusted-lab control client. No background activity or auto-arm."""
import argparse,json,sys
from urllib.parse import urlsplit
try:
    import websocket
except ImportError:
    sys.exit('Install websocket-client in your venv: python3 -m pip install websocket-client')
p=argparse.ArgumentParser();p.add_argument('url',help='ws://PROXY:8080/ws');p.add_argument('command',choices=['status','arm-bench','arm-tone','hold-bench','stop','resume','gain']);p.add_argument('value',type=int,nargs='?');a=p.parse_args()
if urlsplit(a.url).scheme not in ('ws','wss'):p.error('Use ws:// or wss://')
if a.command=='gain' and (a.value is None or not 0<=a.value<=100):p.error('gain requires 0..100')
cmd=f'gain:{a.value}' if a.command=='gain' else a.command
ws=websocket.create_connection(a.url,timeout=5)
try:
    ws.send(json.dumps({'type':'script_event','topic':'virtualdrive.control','payload':cmd}))
    for _ in range(20):
        msg=json.loads(ws.recv())
        if msg.get('type')=='event' and msg.get('topic')=='virtualdrive.control':
            try:r=json.loads(msg['payload'])
            except (ValueError,TypeError):sys.exit('No VirtualDrive hook response (check /wasm-hooks).')
            print(json.dumps(r,indent=2));
            if r.get("error"):sys.exit(1)
            if a.command in ("arm-bench","arm-tone") and not r.get("armed"):sys.exit(1)
            break
    else:sys.exit('No matching response')
finally:ws.close()
