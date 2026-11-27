#!/usr/bin/env python3
import os,json,urllib.request,pathlib
repo=os.environ['GITHUB_REPOSITORY'];token=os.environ['GH_TOKEN'];base='https://api.github.com/repos/'+repo
headers={'Authorization':'Bearer '+token,'Accept':'application/vnd.github+json','X-GitHub-Api-Version':'2022-11-28'}
def request(url,data=None,content_type='application/json'):
 h={**headers,'Content-Type':content_type};r=urllib.request.Request(url,data=data,headers=h)
 with urllib.request.urlopen(r,timeout=90)as resp:return json.load(resp)
release=request(base+'/releases',json.dumps(dict(tag_name='v0.2.0',target_commitish=os.environ['GITHUB_SHA'],name='TÈO v0.2.0 — Virtual Hardware Lab preview',prerelease=True,draft=True,body='Virtual Hardware Lab experimental preview. Four virtual motors, sensor scenarios, saved modes/GPIO, emergency latch, authenticated Dashboard and signed OTA. **Real peripheral adapters, bidirectional audio and Xiaozhi conversation are not integrated. Hardware/Android/Lyli untested.** See VIRTUAL-LAB.md for exact support and limitations. First flash: merged.bin at 0x0; update: ota.bin plus manifest.json. SHA256SUMS.txt and BUILD-REPORT.txt included.')).encode())
for p in sorted(pathlib.Path('dist').iterdir()):
 if p.is_file():request(release['upload_url'].split('{')[0]+'?name='+p.name,p.read_bytes(),'application/octet-stream')
r=urllib.request.Request(base+'/releases/'+str(release['id']),data=json.dumps({'draft':False}).encode(),headers={**headers,'Content-Type':'application/json'},method='PATCH')
with urllib.request.urlopen(r,timeout=30)as resp:print(json.load(resp)['html_url'])

