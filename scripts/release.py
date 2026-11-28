#!/usr/bin/env python3
"""Stage an unpublished firmware release. APK verification finalizes publication."""
import os,json,urllib.request,pathlib
repo=os.environ['GITHUB_REPOSITORY'];base='https://api.github.com/repos/'+repo
headers={'Authorization':'Bearer '+os.environ['GH_TOKEN'],'Accept':'application/vnd.github+json'}
marker='<!-- TEO-V031-STAGING -->'
body=marker+'''Tèo v0.3.1: Android Xiaozhi MCP tools with real ESP32 acknowledgements and conservative STT compatibility path, foreground VAD/half-duplex continuous conversation, held manual controls, encrypted IP/token settings, connection status and signed Wi-Fi OTA from Android. Dashboard authentication/session handling fixed; motor update lock remains active until reboot.

GPIO and partition layout unchanged: rear1/2, front10/42; voice defaults200ms, rear max3s, voice front cap200ms. AI cannot arm/reset/config GPIO. LED hardware remains locked until confirmed. Existing Xiaozhi IDs, Android package/signing key, OTA RSA key and NVS schema retained.

Update from0.3.0-diag1 through current Dashboard using manifest.json plus OTA .bin; no USB/Erase Flash required. Version0.3.1 is numeric for the old OTA validator. Install APK over the existing app, without clearing data. Alternatively, APK can perform the same signed OTA. See RELEASE-NOTES.md for order/recovery.

CI verifies host safety/bridge/JS checks, Android JUnit, real firmware image/partition/public-key compatibility, OTA RSA/SHA256 including tampered signature, APK build and original signing certificate. Live Xiaozhi account tool calling, Android audio/VAD, physical motors, AP/LAN operation, actual OTA/NVS preservation/rollback and actual APK install-over have NOT been tested in this build environment. No offline wake word or background listening. Private GitHub downloads use the user's browser/file picker; no embedded PAT or automatic LAN discovery.'''
def request(url,data=None,method=None,kind='application/json'):
 req=urllib.request.Request(url,data=data,method=method,headers={**headers,'Content-Type':kind})
 with urllib.request.urlopen(req,timeout=120)as r:
  raw=r.read();return json.loads(raw)if raw else None
releases=request(base+'/releases?per_page=100')
existing=next((r for r in releases if r['tag_name']=='v0.3.1'),None)
info=dict(tag_name='v0.3.1',target_commitish=os.environ['GITHUB_SHA'],name='TÈO v0.3.1 — AI Tiểu Trí, motor & OTA Wi-Fi',prerelease=True,draft=True,body=body)
if existing:
 assert existing['draft'] and marker in (existing.get('body')or'') and existing['author']['login']=='github-actions[bot]','Do not overwrite an active or unrelated release'
 # Retry may replace only this task's unpublished staging assets; never old releases.
 for asset in existing['assets']:request(asset['url'],method='DELETE')
 release=request(base+'/releases/'+str(existing['id']),json.dumps(info).encode(),method='PATCH')
else:release=request(base+'/releases',json.dumps(info).encode())
for p in sorted(pathlib.Path('dist').iterdir()):
 if p.is_file()and p.name!='SHA256SUMS.txt':
  uploaded=request(release['upload_url'].split('{')[0]+'?name='+p.name,p.read_bytes(),kind='application/octet-stream')
  assert uploaded['size']==p.stat().st_size
print('Firmware staged privately; APK job must pass before publication. Draft ID:',release['id'])
