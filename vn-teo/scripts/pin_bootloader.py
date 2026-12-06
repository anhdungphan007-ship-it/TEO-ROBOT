from pathlib import Path
import hashlib,json,os,sys,urllib.request,urllib.error
vn=Path(sys.argv[1]);root=Path(__file__).resolve().parents[1];target=vn/'build/bootloader/bootloader.bin';lockfile=root/'profile/rollback_bootloader.lock.json'
if lockfile.exists():
 lock=json.loads(lockfile.read_text());assert lock['repository']=='anhdungphan007-ship-it/TEO-ROBOT'and lock['compatibility']=='native-v111-rollback'
 api='https://api.github.com/repos/'+lock['repository'];headers={'Authorization':'Bearer '+os.environ['GH_TOKEN'],'Accept':'application/vnd.github+json','User-Agent':'TEO-bootloader-pinning'}
 with urllib.request.urlopen(urllib.request.Request(api+'/releases/tags/'+lock['release'],headers=headers),timeout=30)as r:release=json.load(r)
 asset=next(a for a in release['assets']if a['name']==lock['asset']);assert asset['size']==lock['bytes']
 class NoRedirect(urllib.request.HTTPRedirectHandler):
  def redirect_request(self,*a,**k):return None
 opener=urllib.request.build_opener(NoRedirect);binary_headers=dict(headers,Accept='application/octet-stream')
 try:stream=opener.open(urllib.request.Request(api+'/releases/assets/'+str(asset['id']),headers=binary_headers),timeout=30)
 except urllib.error.HTTPError as e:
  assert e.code in(301,302,303,307,308);url=e.headers.get('Location','');assert url.startswith('https://release-assets.githubusercontent.com/')or url.startswith('https://objects.githubusercontent.com/')
  stream=opener.open(urllib.request.Request(url),timeout=30) # Never forward GitHub credentials.
 with stream:b=stream.read(0x8000)
 assert len(b)==lock['bytes']and hashlib.sha256(b).hexdigest()==lock['sha256'];target.write_bytes(b)
b=target.read_bytes();assert 0<len(b)<0x8000
(vn/'main/boards/bread-compact-wifi-lcd/teo_boot_hash.h').write_text('#pragma once\n#define TEO_BOOT_BYTES '+str(len(b))+'\n#define TEO_BOOT_SHA "'+hashlib.sha256(b).hexdigest()+'"\n')
assert 'CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y' in (vn/'sdkconfig').read_text()
print('PASS actual rollback bootloader pinned into app:',hashlib.sha256(b).hexdigest())
