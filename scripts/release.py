#!/usr/bin/env python3
import os,json,urllib.request,pathlib
repo=os.environ['GITHUB_REPOSITORY'];token=os.environ['GH_TOKEN'];base='https://api.github.com/repos/'+repo
headers={'Authorization':'Bearer '+token,'Accept':'application/vnd.github+json','X-GitHub-Api-Version':'2022-11-28'}
def request(url,data=None,content_type='application/json'):
 h={**headers,'Content-Type':content_type};r=urllib.request.Request(url,data=data,headers=h)
 with urllib.request.urlopen(r,timeout=90)as resp:return json.load(resp)
release=request(base+'/releases',json.dumps(dict(tag_name='v0.3.0-diag1',target_commitish=os.environ['GITHUB_SHA'],name='TÈO v0.3.0-diag1 — two-motor GPIO diagnostics',prerelease=True,draft=True,body="Diagnostic firmware for two motors: rear IN1=GPIO1 / IN2=GPIO2; front IN3=GPIO10 / IN4=GPIO42. Adds isolated short motor tests, PWM/GPIO readback and Serial RX/output logs. Host tests and firmware build must pass before publication. Motors stay disarmed at boot; LED pins remain unassigned pending confirmation. Hardware testing is still pending. Update through Dashboard with OTA .bin plus manifest.json to retain NVS/Wi-Fi/token. For ESP Tool with the existing compatible TEO partition layout, use ota_data_initial.bin at 0xF000 and OTA app .bin at 0x20000; do not Erase Flash. Read FLASH-TOOL.txt. merged.bin at 0x0 is only for first install/full recovery and can overwrite NVS. Xiaozhi conversation remains in the phone app; no standalone voice/audio stack is added to ESP32.")).encode())
for p in sorted(pathlib.Path('dist').iterdir()):
 if p.is_file():request(release['upload_url'].split('{')[0]+'?name='+p.name,p.read_bytes(),'application/octet-stream')
r=urllib.request.Request(base+'/releases/'+str(release['id']),data=json.dumps({'draft':False}).encode(),headers={**headers,'Content-Type':'application/json'},method='PATCH')
with urllib.request.urlopen(r,timeout=30)as resp:print(json.load(resp)['html_url'])

