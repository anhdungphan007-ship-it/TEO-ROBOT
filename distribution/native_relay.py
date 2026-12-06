#!/usr/bin/env python3
"""Native Xiaozhi OTA adapter for the existing private read-only GitHub App relay.
Requires distribution/relay.py, HTTPS reverse proxy and provisioned device keys.
No credentials belong in firmware/source. Never run the loopback HTTP port publicly.
"""
import functools,hmac,json,re
from http.server import ThreadingHTTPServer
import relay
TAG=re.compile(r'teo-xiaozhi-vn-v([0-9]+\.[0-9]+\.[0-9]+(?:-[0-9A-Za-z.-]+)?)')
def parse(v):
 m=re.fullmatch(r'(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(?:-([0-9A-Za-z.-]+))?',v)
 if not m:raise ValueError('bad version')
 pre=m[4];ids=pre.split('.')if pre else[]
 if any(not i or(i.isdigit()and len(i)>1 and i[0]=='0')for i in ids):raise ValueError('bad prerelease')
 return tuple(map(int,m.group(1,2,3))),ids

def compare(a,b):
 x,xp=parse(a);y,yp=parse(b)
 if x!=y:return (x>y)-(x<y)
 if xp==yp:return 0
 if not xp:return 1
 if not yp:return -1
 for s,t in zip(xp,yp):
  if s==t:continue
  if s.isdigit()and t.isdigit():return (int(s)>int(t))-(int(s)<int(t))
  if s.isdigit()!=t.isdigit():return -1 if s.isdigit()else 1
  return (s>t)-(s<t)
 return (len(xp)>len(yp))-(len(xp)<len(yp))

def allowed(tag,name):
 m=TAG.fullmatch(tag)
 if not m:return False
 try:parse(m[1])
 except ValueError:return False
 return name in ('manifest.json','manifest.sig','teo-xiaozhi-vn-'+m[1]+'-app.bin')

def release_manifest(row,channel):
 if row['draft']or not TAG.fullmatch(row['tag_name']):return None
 if channel=='stable'and row['prerelease']:return None
 asset=next((a for a in row['assets']if a['name']=='manifest.json'),None)
 if not asset or asset['size']>16384:return None
 with relay.get('/releases/assets/'+str(asset['id']),True)as stream:
  data=stream.read(16385)
 if len(data)>16384:raise ValueError('oversized manifest')
 m=json.loads(data)
 if m['release']!=row['tag_name']or m['channel']!=channel or not m['deploy']:return None
 parse(m['version'])
 if channel=='stable'and parse(m['version'])[1]:return None
 return m,data

class Handler(relay.Handler):
 def do_GET(self):
  cap=self.headers.get('X-TEO-OTA-Key','')
  if not any(hmac.compare_digest(cap,k)for k in relay.DEVICE_KEYS):self.send_error(401);return
  try:
   match=re.fullmatch(r'/native/(stable|testing)/manifest\.json',self.path)
   if match:
    candidates=[]
    for page in range(1,11):
     with relay.get('/releases?per_page=100&page='+str(page))as stream:rows=json.load(stream)
     for row in rows:
      result=release_manifest(row,match[1])
      if result:candidates.append(result)
     if len(rows)<100:break
    else:raise ValueError('pagination bound reached; fail closed')
    if not candidates:self.send_error(404,'No matching native release');return
    m,data=max(candidates,key=functools.cmp_to_key(lambda a,b:compare(a[0]['version'],b[0]['version'])))
    self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Cache-Control','no-store');self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data);return
   match=re.fullmatch(r'/assets/([^/]+)/([^/]+)',self.path)
   if not match or not allowed(*match.groups()):self.send_error(404);return
   tag,name=match.groups()
   with relay.get('/releases/tags/'+tag)as stream:row=json.load(stream)
   if row['draft']or not row['published_at']:raise ValueError('unpublished')
   asset=next(a for a in row['assets']if a['name']==name)
   if not 0<asset['size']<=0x400000:raise ValueError('invalid size')
   with relay.get('/releases/assets/'+str(asset['id']),True)as stream:
    self.send_response(200);self.send_header('Content-Type','application/octet-stream');self.send_header('Cache-Control','no-store');self.send_header('Content-Length',str(asset['size']));self.end_headers();remaining=asset['size']
    while remaining:
     chunk=stream.read(min(65536,remaining))
     if not chunk:raise ValueError('truncated asset')
     self.wfile.write(chunk);remaining-=len(chunk)
  except Exception:self.send_error(502,'Private native OTA relay error')
if __name__=='__main__':ThreadingHTTPServer(('127.0.0.1',8088),Handler).serve_forever()
