#!/usr/bin/env python3
import hashlib,json,os,pathlib,urllib.request
root=pathlib.Path(__file__).resolve().parents[1];base='https://api.github.com/repos/'+os.environ['GITHUB_REPOSITORY'];headers={'Authorization':'Bearer '+os.environ['GH_TOKEN'],'Accept':'application/vnd.github+json'}
def request(url,data=None,method=None,kind='application/json'):
 with urllib.request.urlopen(urllib.request.Request(url,data=data,method=method,headers={**headers,'Content-Type':kind}),timeout=120)as r:
  raw=r.read();return json.loads(raw)if raw else None
marker='<!-- TEO-V040-TEST2 -->';tag='v0.4.0-test.2'
body=marker+'\n'+(root/'docs/V042.md').read_text()
# Paginate; never replace any published release or unrelated draft.
releases=[]
for page in range(1,21):
 batch=request(base+f'/releases?per_page=100&page={page}');releases+=batch
 if len(batch)<100:break
else:raise RuntimeError('Too many release pages; no mutation')
existing=next((r for r in releases if r['tag_name']==tag),None)
info=dict(tag_name=tag,target_commitish=os.environ['GITHUB_SHA'],name='TÈO v0.4.0-test.2 — TFT/MIC fixes, Wi-Fi, Xiaozhi provisioning & signed Auto OTA',prerelease=True,draft=True,body=body)
if existing:
 assert existing['draft']and marker in(existing.get('body')or'')and existing['author']['login']=='github-actions[bot]','Do not overwrite old/active releases'
 for a in existing['assets']:request(a['url'],method='DELETE')
 release=request(existing['url'],json.dumps(info).encode(),method='PATCH')
else:release=request(base+'/releases',json.dumps(info).encode())
for p in sorted((root/'dist').iterdir()):
 if p.is_file():
  data=p.read_bytes();a=request(release['upload_url'].split('{')[0]+'?name='+p.name,data,kind='application/octet-stream')
  assert a['size']==len(data)and a.get('digest')=='sha256:'+hashlib.sha256(data).hexdigest()
request(release['url'],json.dumps({'draft':False}).encode(),method='PATCH')
print(release['html_url'])
