"""Canonical native OTA v3. RSA key remains exclusively in Actions Secrets."""
import base64,json,os,re,subprocess,tempfile
from pathlib import Path
FIELDS=('repository','release','version','channel','board','hardware','partition_sha256','assets_sha256','assets_size','size','sha256','url','deploy','flash_bytes','psram_bytes','project','min_bootloader')
def canonical(m):
 values=[]
 for k in FIELDS:
  v=m[k]
  if k in ('size','assets_size','flash_bytes','psram_bytes'):
   assert type(v)is int and 0<v<=16777216
   v=str(v)
  elif k=='deploy':
   assert type(v)is bool
   v='true'if v else'false'
  assert isinstance(v,str)and v and not any(c in v for c in '|\r\n')
  values.append(v)
 return ('teo-native-ota-v3|'+'|'.join(values)).encode()
def verify(m,public):
 try:
  payload=canonical(m);signature=base64.b64decode(m['signature'],validate=True)
  if len(signature)!=256:return False
  with tempfile.TemporaryDirectory() as d:
   p=Path(d);(p/'payload').write_bytes(payload);(p/'signature').write_bytes(signature)
   return subprocess.run(['openssl','dgst','-sha256','-verify',str(public),'-signature',str(p/'signature'),str(p/'payload')],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode==0
 except (ValueError,KeyError,TypeError,AssertionError):return False

def sign(m,public,key_text):
 with tempfile.TemporaryDirectory()as d:
  p=Path(d);key=p/'key.pem';key.write_text(key_text);key.chmod(0o600)
  derived=subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout'],stderr=subprocess.DEVNULL)
  assert derived.strip()==Path(public).read_bytes().strip(),'Signing key does not match preserved public key'
  (p/'payload').write_bytes(canonical(m))
  signature=subprocess.check_output(['openssl','dgst','-sha256','-sign',str(key),str(p/'payload')],stderr=subprocess.DEVNULL)
  assert len(signature)==256
 m=dict(m,signature=base64.b64encode(signature).decode());assert verify(m,public);return m

def manifest(app,partition,version=None,channel='stable'):
 import hashlib
 version=version or (Path(__file__).resolve().parents[1]/"profile/VERSION").read_text().strip()
 assert re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+",version) and channel=="stable"
 return dict(repository='anhdungphan007-ship-it/TEO-ROBOT',release='teo-xiaozhi-vn-v'+version,version=version,channel=channel,board='esp32s3-n16r8',hardware='teo-vn-gpio-v1-6m-embedded',partition_sha256=hashlib.sha256(Path(partition).read_bytes()).hexdigest(),assets_sha256='45e97ec886ceedde7666dd1c266f5417feef63083c7273852f02592253e84e2d',assets_size=322459,size=Path(app).stat().st_size,sha256=hashlib.sha256(Path(app).read_bytes()).hexdigest(),url='https://github.com/anhdungphan007-ship-it/TEO-ROBOT/releases/download/teo-xiaozhi-vn-v'+version+'/'+Path(app).name,deploy=True,flash_bytes=16777216,psram_bytes=8388608,project='xiaozhi_vn',min_bootloader='native-v111-rollback')
if __name__=='__main__':
 root=Path(__file__).resolve().parents[1]
 # Fail before the costly ESP build when the existing signing Secret is unavailable/mismatched.
 probe=dict.fromkeys(FIELDS,'probe');probe.update(size=1,assets_size=1,flash_bytes=16777216,psram_bytes=8388608,deploy=False)
 sign(probe,root/'profile/teo_ota_public.pem',os.environ['TEO_OTA_SIGNING_KEY'])
 print('PASS existing signing Secret matches preserved RSA public key; no secret printed')
