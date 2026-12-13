#!/usr/bin/env python3
"""Manage named, persistent VirtualDrive presets via existing local dashboard API.
Run while AA disconnected. No pairing keys, production gates, vehicle SI or host settings copied.
"""
import argparse,json,urllib.request,urllib.error,re
ENGINE={'engine-preset','engine-layout','engine-cylinders','engine-redline-rpm','engine-displacement-cc','engine-bore-mm','engine-boost-centibar','engine-exhaust','engine-routing','engine-pops','engine-aspiration','engine-turbo','engine-filter','engine-carb','engine-fuel','engine-insulation','engine-gearbox','engine-teeth','engine-boostControl','engine-cycle'}
AUDIO={'listener','gain-percent','motor-volume-percent','music-percent','sound-components','keep-combustion','coast-load-percent','overboost-percent','stereo-output','stereo-width-percent','production-gain-percent','production-music-percent','production-normalize','background-mix-percent','spatial-output','engine-position','exhaust-position','spatial-listener','cabin-reflections-percent','bass-focus-percent'}|{'mix-'+x+'-percent' for x in ('exhaust','bay','intake','body','wind','tyres','hiss','jet','turbo','gearbox')}
GEAR={'cal-gearbox','drive-mode','shift-duration-ms','virtual-idle-rpm','wheel-radius-mm','final-drive-x100','upshift-redline-percent','downshift-rpm','virtual-gear-ratios'}
KEYS=ENGINE|AUDIO|GEAR
LIB='custom-engine-library'; NAME='custom-engine-name'
class Client:
 def __init__(self,host,script=None):
  self.host=host.rstrip('/'); data=self.req('/config'); candidates=[k[:-len(LIB)] for k in data if k.startswith('wasm.') and k.endswith('.'+LIB)]
  if script: candidates=[x for x in candidates if x=='wasm.'+script+'.']
  if len(candidates)!=1:raise ValueError('Expected one upgraded VirtualDrive hook; use --script ID if multiple: '+str(candidates))
  self.prefix=candidates[0]; self.values={k[len(self.prefix):]:v for k,v in data.items() if k.startswith(self.prefix)}
 def req(self,path,body=None):
  q=urllib.request.Request(self.host+path,data=None if body is None else json.dumps(body).encode(),headers={'Content-Type':'application/json'})
  with urllib.request.urlopen(q,timeout=8) as f:return json.load(f)
 def set(self,key,value):
  if key not in KEYS|{LIB,NAME}:raise ValueError('Unknown preset setting '+key)
  reply=self.req('/config-entry',{'key':self.prefix+key,'value':value})
  if reply.get('status')!='success':raise ValueError(str(reply))
  self.values[key]=value
 def library(self):
  raw=self.values.get(LIB,'{}'); obj=json.loads(raw) if isinstance(raw,str) else raw
  if not isinstance(obj,dict) or len(obj)>32 or any(not isinstance(x,dict) for x in obj.values()):raise ValueError('Invalid preset library; refusing to overwrite')
  return obj
 def write_library(self,lib):
  raw=json.dumps(lib,ensure_ascii=False,separators=(',',':'))
  if len(lib)>32 or len(raw.encode())>32768:raise ValueError('Preset library limit: 32 entries / 32 KiB')
  self.set(LIB,raw)
 def save(self,name,overwrite=False):
  if not 1<=len(name)<=60 or name!=name.strip() or any(ord(x)<32 for x in name):raise ValueError('Name must be 1–60 printable characters')
  lib=self.library()
  if name in lib and not overwrite:raise ValueError('Name exists; use --overwrite explicitly')
  snap={k:v for k,v in self.values.items() if k in KEYS}
  selected=self.values.get(NAME,'')
  if selected:
   if selected not in lib:raise ValueError('Active named engine not found')
   # Engine settings are taken from the active named engine, audio/gearing from current dashboard.
   snap.update({k:v for k,v in lib[selected].items() if k in ENGINE})
  if 'engine-preset' not in snap:raise ValueError('No engine-preset in dashboard config')
  lib[name]=snap;self.write_library(lib)
 def load(self,name):
  lib=self.library();snap=lib[name]
  if 'engine-preset' not in snap or not set(snap)<=KEYS:raise ValueError('Invalid saved preset')
  # Stop on first error. Backup previous safe settings for manual recovery; no global production toggles.
  from pathlib import Path
  import datetime
  out=Path.home()/'Downloads'/('VirtualDrive-preset-before-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f')+'.json')
  out.parent.mkdir(exist_ok=True);out.write_text(json.dumps({k:v for k,v in self.values.items() if k in KEYS|{NAME}},indent=2));print('Previous settings backup:',out)
  self.set(NAME,'')
  for k in sorted(snap):self.set(k,snap[k])
  self.set(NAME,name)
 def delete(self,name):
  lib=self.library();del lib[name]
  if self.values.get(NAME)==name:self.set(NAME,'')
  self.write_library(lib)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--host',default='http://192.168.1.166');p.add_argument('--script');p.add_argument('action',choices=['list','save','load','delete','factory']);p.add_argument('name',nargs='?');p.add_argument('--overwrite',action='store_true');a=p.parse_args()
 if a.action in ('save','load','delete') and not a.name:p.error('Preset name required')
 try:
  c=Client(a.host,a.script)
  if a.action=='list':print('Active:',c.values.get(NAME,'') or '(factory settings)');print('\n'.join(sorted(c.library())) or '(no named presets)')
  elif a.action=='save':c.save(a.name,a.overwrite)
  elif a.action=='load':c.load(a.name)
  elif a.action=='delete':c.delete(a.name)
  elif a.action=='factory':c.set(NAME,'')
  if a.action!='list':print('OK')
 except (ValueError,KeyError,OSError,urllib.error.URLError) as e:raise SystemExit('Preset operation stopped: '+str(e))
if __name__=='__main__':main()
