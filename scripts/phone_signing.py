#!/usr/bin/env python3
"""Keep the Android signing identity across ephemeral runners without publishing it.
Only the AES-encrypted backup is uploaded; encryption keys derive from the existing
OTA Actions secret using separate HMAC contexts. Never print keys or credentials.
"""
import hashlib,hmac,json,os,pathlib,subprocess,urllib.request
repo=os.environ['GITHUB_REPOSITORY']; gh=os.environ['GH_TOKEN']; root=pathlib.Path('/tmp/teo-phone-signing');root.mkdir(mode=0o700,exist_ok=True)
secret=os.environ['TEO_OTA_SIGNING_KEY'].encode();assert secret
password=hmac.new(secret,b'teo-phone-pkcs12-v1',hashlib.sha256).hexdigest()
wrap=hmac.new(secret,b'teo-phone-backup-v1',hashlib.sha256).hexdigest()
os.environ['PHONE_STORE_PASSWORD']=password;os.environ['PHONE_WRAP_PASSWORD']=wrap
keystore=root/'teo-phone.p12';backup=pathlib.Path('phone-dist/teo-phone-signing.p12.enc');backup.parent.mkdir(exist_ok=True)
headers={'Authorization':'Bearer '+gh,'Accept':'application/vnd.github+json'}
def get(url,accept=None):
 req=urllib.request.Request(url,headers={**headers,**({'Accept':accept} if accept else {})})
 with urllib.request.urlopen(req,timeout=60) as r:return r.read()
releases=json.loads(get('https://api.github.com/repos/'+repo+'/releases?per_page=100'))
asset=next((a for release in releases for a in release.get('assets',[]) if a['name']==backup.name),None)
if asset:
 # Fetch signed download redirect separately; never forward authorization to CDN.
 class NoRedirect(urllib.request.HTTPRedirectHandler):
  def redirect_request(self,req,fp,code,msg,hdrs,newurl):return None
 req=urllib.request.Request(asset['url'],headers={**headers,'Accept':'application/octet-stream'})
 try:
  with urllib.request.build_opener(NoRedirect).open(req,timeout=60) as r:data=r.read()
 except urllib.error.HTTPError as e:
  if e.code!=302:raise
  location=e.headers['Location'];assert location.startswith('https://')
  with urllib.request.urlopen(location,timeout=60) as r:data=r.read()
 backup.write_bytes(data)
 subprocess.run(['openssl','enc','-d','-aes-256-cbc','-pbkdf2','-iter','200000','-in',str(backup),'-out',str(keystore),'-pass','env:PHONE_WRAP_PASSWORD'],check=True)
else:
 # Fail closed if an earlier phone release exists without a recoverable key.
 assert not any(r.get('tag_name','').startswith('phone-v') for r in releases),'Previous phone signing backup missing'
 subprocess.run(['keytool','-genkeypair','-storetype','PKCS12','-keystore',str(keystore),'-storepass:env','PHONE_STORE_PASSWORD','-keypass:env','PHONE_STORE_PASSWORD','-alias','teo-phone','-keyalg','RSA','-keysize','3072','-validity','10000','-dname','CN=TEO Robot Phone'],check=True)
 subprocess.run(['openssl','enc','-aes-256-cbc','-salt','-pbkdf2','-iter','200000','-in',str(keystore),'-out',str(backup),'-pass','env:PHONE_WRAP_PASSWORD'],check=True)
keystore.chmod(0o600)
with open(os.environ['GITHUB_ENV'],'a') as f:f.write('PHONE_KEYSTORE='+str(keystore)+'\nPHONE_STORE_PASSWORD='+password+'\n')
print('::add-mask::'+password)
print('Phone signing key ready; encrypted backup only in release assets')
