#!/usr/bin/env python3
"""Publish the firmware draft only after APK tests/build/signature all pass."""
import hashlib,json,os,pathlib,urllib.request,urllib.error
repo=os.environ['GITHUB_REPOSITORY'];base='https://api.github.com/repos/'+repo
headers={'Authorization':'Bearer '+os.environ['GH_TOKEN'],'Accept':'application/vnd.github+json'}
def request(url,data=None,method=None,kind='application/json'):
 req=urllib.request.Request(url,data=data,method=method,headers={**headers,'Content-Type':kind})
 with urllib.request.urlopen(req,timeout=120)as r:return json.load(r)
releases=request(base+'/releases?per_page=100')
release=next(r for r in releases if r['tag_name']=='v0.3.1')
assert release['draft'] and release['target_commitish']==os.environ['GITHUB_SHA'],'Refuse to replace an existing release'
paths={
 'TEO-ROBOT-v0.3.1.apk':pathlib.Path('phone/app/build/outputs/apk/release/app-release.apk'),
 'teo-phone-signing.p12.enc':pathlib.Path('phone-dist/teo-phone-signing.p12.enc'),
 'OPUS-LICENSE.txt':pathlib.Path('vendor/opus/COPYING'),
 'APK-VERIFY.txt':pathlib.Path('APK-VERIFY.txt'),
}
checks=[]
for asset in release['assets']:
 assert asset['name']!='SHA256SUMS.txt','Checksums must only be published after both builds'
 assert asset.get('digest','').startswith('sha256:'),'Release asset digest missing'
 checks.append((asset['name'],asset['digest'][7:]))
for name,path in paths.items():
 data=path.read_bytes();digest=hashlib.sha256(data).hexdigest()
 uploaded=request(release['upload_url'].split('{')[0]+'?name='+name,data,kind='application/octet-stream')
 assert uploaded['size']==len(data) and uploaded.get('digest')=='sha256:'+digest
 checks.append((name,digest))
sums=''.join(digest+'  '+name+'\n'for name,digest in sorted(checks))
request(release['upload_url'].split('{')[0]+'?name=SHA256SUMS.txt',sums.encode(),kind='application/octet-stream')
data=request(base+'/releases/'+str(release['id']),json.dumps({'draft':False}).encode(),method='PATCH')
print(data['html_url'])
