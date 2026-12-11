from pathlib import Path
import urllib.error, urllib.request, json, os
repo=os.environ['GITHUB_REPOSITORY'];token=os.environ['GH_TOKEN'];root=Path(__file__).resolve().parents[1];version=(root/'profile/VERSION').read_text().strip();tag='teo-xiaozhi-vn-v'+version+'-testing'
def request(url,data=None,content_type='application/json'):
 req=urllib.request.Request(url,data=data,headers={'Authorization':'Bearer '+token,'Accept':'application/vnd.github+json','Content-Type':content_type,'X-GitHub-Api-Version':'2022-11-28'})
 with urllib.request.urlopen(req,timeout=120) as res:return json.load(res)
# Preserve an earlier Testing candidate if its publish job already finished.
try:
 request('https://api.github.com/repos/'+repo+'/releases/tags/'+tag)
except urllib.error.HTTPError as err:
 if err.code != 404:
  raise
else:
 tag += '-memory'
payload={'tag_name':tag,'target_commitish':os.environ['GITHUB_SHA'],'name':'TÈO — Xiaozhi Việt Nam '+version+' Public OTA','body':(root/'docs/RELEASE-NOTES.md').read_text(),'draft':True,'prerelease':False}
if os.environ.get('TEO_USB_PRERELEASE') == '1':
 payload.update(name='TÈO — Xiaozhi Việt Nam '+version+' – Testing', prerelease=True)
r=request('https://api.github.com/repos/'+repo+'/releases',json.dumps(payload).encode())
for p in sorted((root/'dist').iterdir()):
 if p.is_file():
  from urllib.parse import quote
  request(r['upload_url'].split('{')[0]+'?name='+quote(p.name),p.read_bytes(),'application/octet-stream')
if os.environ.get('TEO_RELEASE_DRAFT_ONLY') == '1':
 print(r['html_url'])
 raise SystemExit(0)
req=urllib.request.Request('https://api.github.com/repos/'+repo+'/releases/'+str(r['id']),data=b'{"draft":false}',method='PATCH',headers={'Authorization':'Bearer '+token,'Content-Type':'application/json','Accept':'application/vnd.github+json'})
with urllib.request.urlopen(req) as res:print(json.load(res)['html_url'])

