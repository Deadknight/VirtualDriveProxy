#!/usr/bin/env python3
import importlib.util, tempfile, os, threading, json
from pathlib import Path
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
spec=importlib.util.spec_from_file_location('presets',Path(__file__).with_name('engine-presets.py'));m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
prefix='wasm.virtualdrive.'
state={prefix+'custom-engine-library':'{}',prefix+'custom-engine-name':'',prefix+'engine-preset':'v8_cross_plane',prefix+'engine-displacement-cc':6200,prefix+'engine-layout':'v',prefix+'engine-cylinders':8,prefix+'spatial-output':True,prefix+'background-mix-percent':100,prefix+'virtual-gear-ratios':'4,2,1',prefix+'production-enabled':True,prefix+'app-key':'do-not-copy','wasm_audio_source_auto':True}
class Handler(BaseHTTPRequestHandler):
 def log_message(self,*args):pass
 def reply(self,v):
  data=json.dumps(v).encode();self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
 def do_GET(self):assert self.path=='/config';self.reply(state)
 def do_POST(self):
  assert self.path=='/config-entry';body=json.loads(self.rfile.read(int(self.headers['Content-Length'])));key=body['key'];assert key.startswith(prefix);assert key[len(prefix):] in m.KEYS|{m.LIB,m.NAME};state[key]=body['value'];self.reply({'status':'success','key':key})
server=ThreadingHTTPServer(('127.0.0.1',0),Handler);threading.Thread(target=server.serve_forever,daemon=True).start();url='http://127.0.0.1:'+str(server.server_port)
with tempfile.TemporaryDirectory() as temp:
 os.environ['HOME']=temp
 c=m.Client(url);c.save('V8 sport');assert set(c.library()['V8 sport'])<=m.KEYS
 assert 'production-enabled' not in c.library()['V8 sport'] and 'app-key' not in c.library()['V8 sport']
 try:c.save('V8 sport');raise AssertionError('duplicate accepted')
 except ValueError:pass
 c.set('engine-preset','v12');c.set('engine-displacement-cc',6000);c.set('engine-layout','v');c.set('engine-cylinders',12);c.save('V12 comfort');assert len(c.library())==2
 c.load('V8 sport');assert state[prefix+'engine-preset']=='v8_cross_plane' and state[prefix+'engine-cylinders']==8 and state[prefix+'spatial-output']==True
 c=m.Client(url);assert c.values[m.NAME]=='V8 sport';c.load('V12 comfort');assert state[prefix+'engine-cylinders']==12
 c.delete('V12 comfort');assert c.values[m.NAME]=='' and len(c.library())==1
 assert state[prefix+'production-enabled'] and state[prefix+'app-key']=='do-not-copy' and state['wasm_audio_source_auto']
 assert len(list((Path(temp)/'Downloads').glob('*.json')))==2
server.shutdown();print('PASS: persistent named library, duplicate protection, two distinct custom engines, audio/gear reload, active delete, backup, protected settings excluded')
