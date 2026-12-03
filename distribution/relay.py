#!/usr/bin/env python3
"""Read-only private GitHub Releases relay. Run behind HTTPS, never expose raw port.
GitHub App private key remains on server. Device capability keys are NOT GitHub PATs.
"""
import base64,hashlib,hmac,json,os,pathlib,re,subprocess,tempfile,threading,time,urllib.request,urllib.error
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
REPO='anhdungphan007-ship-it/TEO-ROBOT'; API='https://api.github.com/repos/'+REPO
DEVICE_KEYS=[v for v in os.environ.get('TEO_DEVICE_KEYS','').split(',')if v]
assert DEVICE_KEYS,'Provision at least one scoped read-only device capability'
PUBLIC_BASE=os.environ['TEO_PUBLIC_HTTPS_BASE'].rstrip('/')
assert PUBLIC_BASE.startswith('https://')
APP=os.environ['GITHUB_APP_ID'];INSTALL=os.environ['GITHUB_INSTALLATION_ID'];KEY=pathlib.Path(os.environ['GITHUB_APP_PRIVATE_KEY_FILE'])
_token='';expiry=0;lock=threading.Lock()
class NoRedirect(urllib.request.HTTPRedirectHandler):
 def redirect_request(self,*a,**k):return None
opener=urllib.request.build_opener(NoRedirect)
def b64(b):return base64.urlsafe_b64encode(b).rstrip(b'=')
def token():
 global _token,expiry
 with lock:
  if expiry>time.time():return _token
  now=int(time.time());head=b64(b'{"alg":"RS256","typ":"JWT"}');claims=b64(json.dumps({'iat':now-60,'exp':now+540,'iss':APP},separators=(',',':')).encode());payload=head+b'.'+claims
  signed=subprocess.run(['openssl','dgst','-sha256','-sign',str(KEY)],input=payload,stdout=subprocess.PIPE,check=True).stdout
  jwt=(payload+b'.'+b64(signed)).decode()
  req=urllib.request.Request('https://api.github.com/app/installations/'+INSTALL+'/access_tokens',data=b'{}',headers={'Authorization':'Bearer '+jwt,'Accept':'application/vnd.github+json','User-Agent':'TEO-private-OTA-relay'})
  with urllib.request.urlopen(req,timeout=15)as r:d=json.load(r)
  _token=d['token'];expiry=now+3000;return _token

def get(path,binary=False):
 req=urllib.request.Request(API+path,headers={'Authorization':'Bearer '+token(),'Accept':'application/octet-stream'if binary else'application/vnd.github+json','User-Agent':'TEO-private-OTA-relay'})
 try:return opener.open(req,timeout=30)
 except urllib.error.HTTPError as e:
  if binary and e.code in(301,302,303,307,308):
   url=e.headers.get('Location','');assert url.startswith('https://release-assets.githubusercontent.com/')or url.startswith('https://objects.githubusercontent.com/')
   # Installation token NEVER forwarded to asset CDN or arbitrary redirect.
   return opener.open(urllib.request.Request(url),timeout=30)
  raise
class Handler(BaseHTTPRequestHandler):
 def log_message(self,*a):pass # no credentials, paths, download URLs in access logs
 def do_GET(self):
  capability=self.headers.get('X-TEO-OTA-Key','')
  if not any(hmac.compare_digest(capability,k)for k in DEVICE_KEYS):self.send_error(401);return
  try:
   if self.path.startswith('/releases?page='):
    page=int(self.path.split('=',1)[1]);assert 1<=page<=10
    with get('/releases?per_page=10&page='+str(page))as r:rows=json.load(r)
    output=[]
    for row in rows:
     if row['draft']:continue
     tag=row['tag_name'];assert re.fullmatch(r'v?[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9.-]+)?',tag)
     assets=[{'name':a['name'],'browser_download_url':PUBLIC_BASE+'/assets/'+tag+'/'+a['name']}for a in row['assets']if a['name']=='manifest.json']
     output.append({k:row[k]for k in('tag_name','draft','prerelease','published_at')}|{'assets':assets})
    data=json.dumps(output).encode();self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
   else:
    m=re.fullmatch(r'/assets/(v?[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9.-]+)?)/(manifest\.json|teo-robot-v[0-9A-Za-z.-]+-ota\.bin)',self.path);assert m
    with get('/releases/tags/'+m[1])as r:release=json.load(r)
    assert not release['draft']and release['published_at']
    asset=next(a for a in release['assets']if a['name']==m[2]);assert asset['size']<=0x600000
    with get('/releases/assets/'+str(asset['id']),True)as r:
     self.send_response(200);self.send_header('Content-Type','application/json'if m[2]=='manifest.json'else'application/octet-stream');self.send_header('Content-Length',str(asset['size']));self.send_header('Cache-Control','no-store');self.end_headers()
     remaining=asset['size']
     while remaining:
      b=r.read(min(65536,remaining));assert b;self.wfile.write(b);remaining-=len(b)
  except Exception:self.send_error(502,'OTA relay failed; no secrets logged')
if __name__=='__main__':ThreadingHTTPServer(('127.0.0.1',8088),Handler).serve_forever()
