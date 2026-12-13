#!/usr/bin/env python3
"""Offline authenticated reverse-host mock; no sound or proxy hardware."""
import argparse, socket, secrets, hashlib, hmac, json, time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--key-file',required=True);p.add_argument('--port',type=int,default=24120);p.add_argument('--host',default='127.0.0.1');p.add_argument('--once',action='store_true');a=p.parse_args()
key=bytes.fromhex(Path(a.key_file).read_text().strip());assert len(key)==32
mac=lambda s:hmac.new(key,s.encode(),hashlib.sha256).hexdigest()
def session():
 with socket.create_connection((a.host,a.port),timeout=4) as s:
  s.settimeout(15)
  f=s.makefile('rb')
  def read():
   b=f.readline(32770);assert b.endswith(b'\n') and len(b)<=32769;return b[:-1].decode('ascii')
  def write(v):s.sendall((v+'\n').encode('ascii'))
  hello=read().split();assert hello[0]=='HELLO' and len(bytes.fromhex(hello[1]))==16
  host=secrets.token_hex(16);ctx=f'AAP-APP-1 24120 virtualdrive.control {hello[1]} {host}'
  write(f'AUTH {host} {mac("server "+ctx)}');assert hmac.compare_digest(read(),'OK '+mac('client '+ctx));print('Authenticated phone controller',flush=True)
  gain=18;armed_until=0;hold_until=0;seq=1
  while True:
   fields=read().split();assert len(fields)==4 and fields[0]=='REQ' and int(fields[1])==seq
   assert hmac.compare_digest(fields[3],mac(ctx+' '+' '.join(fields[:3])))
   cmd=bytes.fromhex(fields[2]).decode();print(cmd,flush=True);now=time.monotonic()
   if cmd=='arm-bench':armed_until=now+60
   elif cmd=='stop':armed_until=hold_until=0
   elif cmd=='hold-bench':hold_until=now+60
   elif cmd.startswith('gain:'):gain=max(0,min(25,int(cmd[5:])))
   armed=now<armed_until
   result=dict(mode='revforge-bench',bench_enabled=True,armed=armed,media_channel=4,sensor_channel=2,rate=48000,channels=2,started=True,focus=True,speed_fresh=True,bench_hold=now<hold_until,speed_kph=72,rpm=4519 if armed else 0,gear=2,gain=gain,observed=101,mixed=100 if armed else 0,skipped=1,reason='MOCK ONLY — no real audio')
   body=f'RES {seq} '+json.dumps(result).encode().hex();write(body+' '+mac(ctx+' '+body));seq+=1
while True:
 try:session()
 except (OSError,AssertionError,ValueError,IndexError) as e:
  print('Disconnected:',type(e).__name__,flush=True)
  if a.once:break
  time.sleep(2)
