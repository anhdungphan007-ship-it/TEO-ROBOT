"""Compare actual old release images on the authenticated runner; never send auth across redirect hosts."""
import os,json,urllib.request,urllib.error,hashlib,struct,pathlib
root=pathlib.Path(__file__).resolve().parents[1]
api='https://api.github.com/repos/'+os.environ['GITHUB_REPOSITORY']
auth={'Authorization':'Bearer '+os.environ['GH_TOKEN']}
class NoRedirect(urllib.request.HTTPRedirectHandler):
 def redirect_request(self,*args):return None
opener=urllib.request.build_opener(NoRedirect)
def read(url,headers):
 try:
  with opener.open(urllib.request.Request(url,headers=headers),timeout=90)as r:return r.read()
 except urllib.error.HTTPError as e:
  if e.code not in (301,302,303,307,308):raise
  target=e.headers['Location'];assert target.startswith('https://')
  with urllib.request.urlopen(urllib.request.Request(target),timeout=90)as r:return r.read()
def header(b):
 assert b[0]==0xe9 and len(b)>24
 return dict(magic=b[0],segments=b[1],mode=b[2],size_freq=b[3],entry=hex(struct.unpack_from('<I',b,4)[0]),chip=struct.unpack_from('<H',b,12)[0],hash_appended=b[23])
report={}
for tag in ['v0.4.0-test.3','v0.4.0-test.4']:
 release=json.loads(read(api+'/releases/tags/'+tag,{**auth,'Accept':'application/vnd.github+json'}))
 assets={a['name']:a for a in release['assets']};row={}
 for name in ['bootloader.bin','partition-table.bin','ota_data_initial.bin',f'teo-robot-{tag}-ota.bin']:
  a=assets[name];b=read(a['url'],{**auth,'Accept':'application/octet-stream'});digest=hashlib.sha256(b).hexdigest()
  assert a['digest']=='sha256:'+digest and len(b)==a['size'];row[name]={'sha256':digest,'size':len(b)}
  if name=='bootloader.bin' or name.endswith('-ota.bin'):
   h=header(b);row[name]['header']=h;assert h['mode']==2 and h['size_freq']>>4==4 and h['chip']==9
  if tag.endswith('3') and name=='bootloader.bin':
   (root/'reference-bootloader-test3.bin').write_bytes(b)
 report[tag]=row
for name in ['partition-table.bin','ota_data_initial.bin']:
 assert report['v0.4.0-test.3'][name]['sha256']==report['v0.4.0-test.4'][name]['sha256']
# Actual new build compatibility, offsets, app header + safe sparse package intervals.
args=json.loads((root/'build/flasher_args.json').read_text());files=args['flash_files']
assert files.get('0x20000')=='teo-robot-n16r8.bin'
new=header((root/'build/teo-robot-n16r8.bin').read_bytes());assert new['mode']==2 and new['size_freq']>>4==4 and new['chip']==9
old=report['v0.4.0-test.3']['bootloader.bin']['header'];newboot=header((root/'build/bootloader/bootloader.bin').read_bytes())
assert {k:old[k]for k in ['mode','size_freq','chip']}=={k:newboot[k]for k in ['mode','size_freq','chip']},'bootloader flash/chip header differs from tested baseline'
assert 0x40370000<=int(newboot['entry'],16)<0x40400000, 'ESP32S3 IRAM entry'
report['test5']={'app_header':new,'bootloader_header':newboot,'flash_files':files,'default_recovery':['ota_data_initial.bin','teo-robot-v0.4.0-test.5-ota.bin'],'bootloader_required':False,'rom_reset_root_cause':'Not established from truncated ROM reset trace; Saved PC is ROM, not application ELF. Matching MD5 proves bytes written, not successful boot.'}
(root/'COMPATIBILITY-REPORT.json').write_text(json.dumps(report,indent=2))
print('PASS actual TEST3/TEST4 release SHA/header chip/DIO/16MB and unchanged partition/otadata; TEST5 boot header/entry compatible; no mandatory bootloader replacement')
