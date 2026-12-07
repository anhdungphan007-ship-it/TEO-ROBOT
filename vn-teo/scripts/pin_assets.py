"""Freeze existing assets for app-only recovery; never accept a newly generated hash."""
from pathlib import Path
import hashlib,json,sys,urllib.request,urllib.error
EXPECTED='45e97ec886ceedde7666dd1c266f5417feef63083c7273852f02592253e84e2d';SIZE=322459
URL='https://github.com/anhdungphan007-ship-it/TEO-ROBOT/releases/download/teo-xiaozhi-vn-v1.1.2/assets.bin'
ALLOWED=('https://github.com/','https://release-assets.githubusercontent.com/','https://objects.githubusercontent.com/')
def valid(data):return len(data)==SIZE and hashlib.sha256(data).hexdigest()==EXPECTED
class NoRedirect(urllib.request.HTTPRedirectHandler):
 def redirect_request(self,*a,**k):return None
def download():
 op=urllib.request.build_opener(NoRedirect);url=URL
 for hop in range(5):
  assert url.startswith(ALLOWED)
  try:
   with op.open(urllib.request.Request(url,headers={'User-Agent':'TEO-assets-pin'}),timeout=30) as r:return r.read(SIZE+1)
  except urllib.error.HTTPError as e:
   if e.code not in (301,302,303,307,308):raise
   url=e.headers.get('Location','')
 raise RuntimeError('Assets redirect limit')
def main():
 if sys.argv[1]=='--embed':
  vn=Path(sys.argv[2]);raw=download();assert valid(raw);(vn/'main/teo_assets.bin').write_bytes(raw);(vn/'teo-assets-pin.json').write_text(json.dumps(dict(pinned_sha256=EXPECTED,size=SIZE,embedded=True,device_write=False)));print('PASS app-embedded assets verified');return
 vn=Path(sys.argv[1]);build=vn/'build';flash=json.loads((build/'flasher_args.json').read_text())['flash_files'];path=next(v for k,v in flash.items()if int(k,0)==0xa20000);target=build/path
 generated=hashlib.sha256(target.read_bytes()).hexdigest();raw=download();assert valid(raw),'Pinned assets size/SHA mismatch; no write'
 assert not valid(raw[:-1]) and not valid(bytes([raw[0]^1])+raw[1:])
 target.write_bytes(raw)
 (build/'teo-assets-pin.json').write_text(json.dumps(dict(source_release='teo-xiaozhi-vn-v1.1.2',generated_sha256=generated,pinned_sha256=EXPECTED,size=SIZE,device_write=False),indent=2))
 print('PASS preserved v1.1.2 assets SHA256; generated hash was',generated,'; only CI reference replaced, no device flash')
if __name__=='__main__':main()
