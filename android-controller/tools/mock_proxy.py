#!/usr/bin/env python3
"""Local-only fake aa-proxy. Does not emit, capture or modify any actual audio."""
import asyncio, json, argparse, time
from websockets.asyncio.server import serve
TOPIC="virtualdrive.control"
class Mock:
    def __init__(self, probe=False): self.probe=probe; self.gain=18; self.arm_until=0; self.hold_until=0; self.mixed=0
    def response(self, cmd):
        if self.probe:
            if cmd not in ('status','stop'): return {'error':'observe-only build; renderer unavailable'}
            return dict(mode='observe-only',armed=False,hu_packets=30,md_packets=24,discovery=1,sensor_batch_candidates=2,data_candidates=20,context_sensor=2,context_audio=[4],mixed=0)
        now=time.monotonic()
        if cmd=='arm-bench':self.arm_until=now+60
        elif cmd=='hold-bench':self.hold_until=now+60
        elif cmd=='stop':self.arm_until=self.hold_until=0
        elif cmd.startswith('gain:'):
            try:self.gain=max(0,min(25,int(cmd[5:])))
            except ValueError:return {'error':'invalid gain'}
        elif cmd!='status':return {'error':'unknown command'}
        armed=now<self.arm_until
        if armed:self.mixed+=40
        return dict(mode='revforge-bench',bench_enabled=True,armed=armed,media_channel=4,sensor_channel=2,rate=48000,channels=2,started=True,focus=True,speed_fresh=True,bench_hold=now<self.hold_until,speed_kph=72.0,rpm=4519 if armed else 850,gear=2,gain=self.gain,observed=1000+self.mixed,mixed=self.mixed,skipped=1,reason='MOCK ONLY — armed' if armed else 'MOCK ONLY — stopped')
    async def handler(self,ws):
        await ws.send(json.dumps(dict(type='event',topic='system',payload='connected')))
        async for msg in ws:
            try:
                e=json.loads(msg)
                if e.get('type') not in ('script_event','script-event') or e.get('topic')!=TOPIC or not isinstance(e.get('payload'),str):raise ValueError()
                await ws.send(json.dumps(dict(type='event',topic=TOPIC,payload=json.dumps(self.response(e['payload'])))))
            except (ValueError,TypeError,AttributeError):await ws.send(json.dumps(dict(type='error',message='invalid json message')))
async def main():
    p=argparse.ArgumentParser();p.add_argument('--port',type=int,default=8765);p.add_argument('--probe',action='store_true');a=p.parse_args();m=Mock(a.probe)
    async with serve(m.handler,'127.0.0.1',a.port):
        print(f'MOCK ONLY: ws://127.0.0.1:{a.port}/ws (adb reverse or emulator 10.0.2.2)',flush=True);await asyncio.Future()
if __name__=='__main__':asyncio.run(main())
