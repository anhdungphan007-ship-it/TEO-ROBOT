#!/usr/bin/env python3
import os,json,urllib.request,pathlib
repo=os.environ['GITHUB_REPOSITORY'];token=os.environ['GH_TOKEN'];base='https://api.github.com/repos/'+repo
headers={'Authorization':'Bearer '+token,'Accept':'application/vnd.github+json','X-GitHub-Api-Version':'2022-11-28'}
def request(url,data=None,content_type='application/json'):
 h={**headers,'Content-Type':content_type};r=urllib.request.Request(url,data=data,headers=h)
 with urllib.request.urlopen(r,timeout=90)as resp:return json.load(resp)
release=request(base+'/releases',json.dumps(dict(tag_name='v0.1.0',target_commitish=os.environ['GITHUB_SHA'],name='TÈO AI ROBOT v0.1.0 — ESP32-S3 N16R8',prerelease=True,draft=True,body='Firmware nền headless. Build và kiểm thử phần mềm: xem BUILD-REPORT.txt và Actions. **Chưa kiểm thử trên mạch thật.** Không điều khiển motor GPIO. Dùng merged.bin khi nạp lần đầu; OTA dùng ota.bin và manifest.json có chữ ký. Hướng dẫn và sơ đồ phân vùng trong README.md.')).encode())
for p in sorted(pathlib.Path('dist').iterdir()):
 if p.is_file():request(release['upload_url'].split('{')[0]+'?name='+p.name,p.read_bytes(),'application/octet-stream')
r=urllib.request.Request(base+'/releases/'+str(release['id']),data=json.dumps({'draft':False}).encode(),headers={**headers,'Content-Type':'application/json'},method='PATCH')
with urllib.request.urlopen(r,timeout=30)as resp:print(json.load(resp)['html_url'])
