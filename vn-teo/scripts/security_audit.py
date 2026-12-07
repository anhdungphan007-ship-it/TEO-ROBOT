"""Fail closed before public release. Never print matches, keys, or binary strings."""
from pathlib import Path
import hashlib,json,os,re,subprocess,tempfile,urllib.request,urllib.error,zipfile,io
repo=os.environ['GITHUB_REPOSITORY'];assert repo=='anhdungphan007-ship-it/TEO-ROBOT'
token=os.environ['GH_TOKEN'];root=Path(__file__).resolve().parents[2]
def get(url,auth=False):
 headers={'User-Agent':'TEO-security-audit','Accept':'application/vnd.github+json'}
 if auth:headers['Authorization']='Bearer '+token
 with urllib.request.urlopen(urllib.request.Request(url,headers=headers),timeout=90)as r:return r.read()
findings=[];labels={};marker_constants=0
with tempfile.TemporaryDirectory()as tmp:
 t=Path(tmp);data=get('https://github.com/gitleaks/gitleaks/releases/download/v8.30.1/gitleaks_8.30.1_linux_x64.tar.gz')
 assert hashlib.sha256(data).hexdigest()=='551f6fc83ea457d62a0d98237cbad105af8d557003051f41f3e7ca7b3f2470eb'
 import tarfile
 with tarfile.open(fileobj=io.BytesIO(data))as z:
  binary=z.extractfile('gitleaks').read()
 exe=t/'gitleaks';exe.write_bytes(binary);exe.chmod(0o700)
 def scan(kind,path,label):
  out=t/'results.json';out.unlink(missing_ok=True)
  cmd=[str(exe),kind,str(path),'--redact=0','--report-format=json','--report-path='+str(out),'--no-banner']
  if kind=='git':cmd+=['--log-opts=--all']
  result=subprocess.run(cmd,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
  if result.returncode not in(0,1):raise RuntimeError('Security scanner execution failed: '+label)
  if out.exists():
   for f in json.loads(out.read_text()):
    secret=f.get('Secret','');line=f.get('Match','')
    filename=Path(f.get('File',''));label_file=labels.get(filename.name,'')
    # apksigner public certificate fingerprints are verification metadata, not API credentials.
    if f.get('RuleID')=='generic-api-key' and label_file=='v0.3.1/APK-VERIFY.txt' and re.fullmatch(r'[a-fA-F0-9]{32}|[a-fA-F0-9]{40}|[a-fA-F0-9]{64}',secret):
     source=filename.read_text().splitlines();row=source[f['StartLine']-1]
     if re.fullmatch(r'Signer #\d+ (?:certificate|public key) (?:SHA-256|SHA-1|MD5) digest: [a-fA-F0-9]+',row.strip()):continue
    findings.append({'scope':label,'rule':f.get('RuleID'),'file':labels.get(Path(f.get('File','')).name,f.get('File')),'commit':f.get('Commit',''),'secret_length':len(secret),'secret_sha256':hashlib.sha256(secret.encode()).hexdigest(),'match_length':len(line),'is_format_placeholder':secret in ('%s','%.*s','your-token-here','your_api_key_here'),'is_code_identifier':bool(re.fullmatch(r'[a-zA-Z_][a-zA-Z_0-9:<>.()]{15,100}',secret))})
 scan('git',root,'all Git history/branches/tags/PR refs')
 releases=[]
 for page in range(1,101):
  rows=json.loads(get('https://api.github.com/repos/'+repo+'/releases?per_page=100&page='+str(page),True));releases+=rows
  if len(rows)<100:break
 else:raise RuntimeError('Release pagination exceeded')
 folder=t/'firmware-strings';folder.mkdir();assets=0
 class NoRedirect(urllib.request.HTTPRedirectHandler):
  def redirect_request(self,*a,**k):return None
 opener=urllib.request.build_opener(NoRedirect)
 def inspect(raw,label,depth=0):
  global marker_constants
  if depth>2:raise RuntimeError('Nested archive limit')
  if len(raw)>64*1024*1024:raise RuntimeError('Asset limit')
  if zipfile.is_zipfile(io.BytesIO(raw)):
   with zipfile.ZipFile(io.BytesIO(raw))as z:
    if sum(i.file_size for i in z.infolist())>256*1024*1024:raise RuntimeError('Archive size limit')
    for i in z.infolist():
     if not i.is_dir():inspect(z.read(i),label+'/'+i.filename,depth+1)
  else:
   # mbedTLS contains NUL-terminated PEM delimiter constants, not key payloads.
   # Remove only isolated C string constants. Real PEM has a newline and remains scanned.
   raw,n=re.subn(rb'-----((?:BEGIN|END) (?:RSA |EC |ENCRYPTED |OPENSSH )?PRIVATE KEY)-----\x00',b'[TLS PEM delimiter constant]\x00',raw)
   marker_constants+=n
   strings=b'\n'.join(re.findall(rb'[\x20-\x7e]{8,}',raw))
   name=hashlib.sha256(label.encode()).hexdigest()+'.txt';(folder/name).write_bytes(strings);labels[name]=label
 for release in releases:
  for a in release['assets']:
   req=urllib.request.Request(a['url'],headers={'Authorization':'Bearer '+token,'Accept':'application/octet-stream','User-Agent':'TEO-security-audit'})
   try:response=opener.open(req,timeout=90)
   except urllib.error.HTTPError as e:
    assert e.code in(301,302,303,307,308)
    url=e.headers.get('Location','');assert url.startswith(('https://release-assets.githubusercontent.com/','https://objects.githubusercontent.com/'))
    response=opener.open(urllib.request.Request(url),timeout=90)
   with response:raw=response.read(64*1024*1024+1)
   assert len(raw)==a['size'];inspect(raw,release['tag_name']+'/'+a['name']);assets+=1
 scan('dir',folder,'all published firmware/assets including nested ZIP')
 if os.environ.get('SECURITY_SCAN_DIST'):
  for file in (root/'vn-teo/dist').iterdir():
   if file.is_file():inspect(file.read_bytes(),'new-build/'+file.name)
  scan('dir',folder,'all release assets plus newly built distribution')
 report={'passed':not findings,'git_history_scanned':True,'release_count':len(releases),'asset_count':assets,'scanner':'gitleaks8.30.1 verified SHA256','isolated_tls_delimiter_constants':marker_constants,'findings':findings,'scope':'TEO-ROBOT only; not runtime NVS on the physical robot'}
 (root/'security-audit.json').write_text(json.dumps(report,indent=2))
 print(json.dumps(report,indent=2))
 if findings:raise SystemExit('SECURITY GATE BLOCKED: sanitize/rotate before making repository public')
