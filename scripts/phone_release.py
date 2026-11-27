#!/usr/bin/env python3
import hashlib,json,os,pathlib,shutil,urllib.request
out=pathlib.Path('phone-dist');out.mkdir(exist_ok=True)
shutil.copy('phone/app/build/outputs/apk/release/app-release.apk',out/'teo-ai-phone-v0.1.0-arm64.apk')
shutil.copy('docs/PHONE-AI.md',out/'PHONE-AI.md')
shutil.copy('vendor/opus/COPYING',out/'OPUS-LICENSE.txt')
(out/'BUILD-REPORT.txt').write_text('Tèo AI Phone 0.1.0 experimental\nSource: '+os.environ['GITHUB_SHA']+'\nABI: arm64-v8a; Android >=8.0\nProtocol JUnit tests: PASS\nAndroid APK build: PASS\nOpus: 1.5.2 pinned ddbe48383984d56acd9e1ab6a090c54ca6b735a6\nReal Android microphone/playback: NOT TESTED\nReal Xiaozhi account activation/conversation: NOT TESTED\nNo firmware update required for ESP32 v0.2.0\n')
(out/'SHA256SUMS.txt').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest()+'  '+p.name+'\n' for p in sorted(out.iterdir()) if p.is_file() and p.name!='SHA256SUMS.txt'))
repo=os.environ['GITHUB_REPOSITORY'];headers={'Authorization':'Bearer '+os.environ['GH_TOKEN'],'Accept':'application/vnd.github+json'};base='https://api.github.com/repos/'+repo

def request(url,data,method='POST',kind='application/json'):
 req=urllib.request.Request(url,data=data,method=method,headers={**headers,'Content-Type':kind})
 with urllib.request.urlopen(req,timeout=120) as r:return json.load(r)
r=request(base+'/releases',json.dumps(dict(tag_name='phone-v0.1.0',target_commitish=os.environ['GITHUB_SHA'],name='Tèo AI Phone v0.1.0 — Android mic/speaker companion',prerelease=True,draft=True,body='Android companion for virtual robot: native microphone/speaker, Opus 16 kHz uplink, Xiaozhi WebSocket v1, text input, device pairing/configuration. **Build/protocol tests passed; real Android audio, server pairing and live conversation NOT TESTED.** ESP32 v0.2.0 unchanged; no firmware flash needed. Requires Internet and compatible Xiaozhi account/server. No offline wake word, motor control or ESP32 audio relay. Read PHONE-AI.md before use. Signing backup is encrypted, not an installable file.')).encode())
for p in sorted(out.iterdir()):
 if p.is_file():request(r['upload_url'].split('{')[0]+'?name='+p.name,p.read_bytes(),kind='application/octet-stream')
r=request(base+'/releases/'+str(r['id']),json.dumps({'draft':False}).encode(),method='PATCH');print(r['html_url'])
