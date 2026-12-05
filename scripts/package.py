#!/usr/bin/env python3
"""Package hardware test while retaining v3-compatible signed numeric manifest."""
import hashlib,json,pathlib,shutil,subprocess,os,tempfile
root=pathlib.Path(__file__).resolve().parents[1];out=root/'dist';out.mkdir(exist_ok=True)
build=root/'build';app=build/'teo-robot-n16r8.bin';size=app.stat().st_size
assert size<=0x600000
stem='teo-robot-v0.4.0-test.5'
for src,name in [(app,stem+'-ota.bin'),(build/'bootloader/bootloader.bin','bootloader.bin'),(build/'partition_table/partition-table.bin','partition-table.bin'),(build/'ota_data_initial.bin','ota_data_initial.bin')]:shutil.copy(src,out/name)
args=json.loads((build/'flasher_args.json').read_text());parts=[]
for offset,file in args['flash_files'].items():parts += [offset,str(build/file)]
subprocess.run(['python',os.environ['IDF_PATH']+'/components/esptool_py/esptool/esptool.py','--chip','esp32s3','merge_bin','-o',str(out/(stem+'-full.bin')),'--flash_mode','dio','--flash_size','16MB',*parts],check=True)
sha=hashlib.sha256(app.read_bytes()).hexdigest()
m=dict(board='esp32s3-n16r8',version='0.4.0.5',release='0.4.0-test.5',size=size,sha256=sha,changes='Hardware test: 4WD leftGPIO4/5 rightGPIO6/7; ST7735 SPI12/11/10/9/14; INMP441 I2S15/16/17 real RMS/WAV; Xiaozhi Opus/WSS ASR test; PCM5102A I2S1 TTS, Vietnamese TFT, VAD half-duplex, network diagnostics. Hardware unverified.')
m.update(schema=2,repository='anhdungphan007-ship-it/TEO-ROBOT',channel='testing',hardware='4wd-st7735-inmp441-v1',partition_sha256=hashlib.sha256((root/'partitions.csv').read_bytes()).hexdigest(),url=f'https://github.com/anhdungphan007-ship-it/TEO-ROBOT/releases/download/v0.4.0-test.5/{stem}-ota.bin',deploy=os.environ.get('TEO_OTA_DEPLOY','true').lower()=='true',flash_bytes=16777216,psram_bytes=8388608,project='teo-robot-n16r8',min_bootloader='teo-16mb-rollback-v1')
from ota_manifest import canonical
payload=f"{m['board']}|{m['version']}|{size}|{sha}".encode()
with tempfile.TemporaryDirectory() as tmp:
 key=pathlib.Path(tmp)/'key';key.write_text(os.environ['TEO_OTA_SIGNING_KEY']);key.chmod(0o600)
 pub=subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout']);assert pub.strip()==(root/'main/ota_public.pem').read_bytes().strip()
 p=pathlib.Path(tmp)/'payload';p.write_bytes(payload);sig=subprocess.check_output(['openssl','dgst','-sha256','-sign',str(key),str(p)]);assert len(sig)==256
 m['signature']=sig.hex()
 p.write_bytes(canonical(m));sig2=subprocess.check_output(['openssl','dgst','-sha256','-sign',str(key),str(p)]);m['signature_v2']=sig2.hex();(out/'manifest.sig').write_bytes(sig2)
(out/'manifest.json').write_text(json.dumps(m,ensure_ascii=False,indent=2))
for src,name in [(root/'partitions.csv','partitions.csv'),(root/'docs/V045.md','README.md'),(root/'docs/V045.md','RELEASE-NOTES.md'),(root/'vendor/opus/COPYING','OPUS-LICENSE.txt'),(root/'vendor/esp-protocols/components/esp_websocket_client/LICENSE','ESP-PROTOCOLS-LICENSE.txt')]:shutil.copy(src,out/name)
# Use actual flasher_args offsets, not hard-coded guesses.
actual={pathlib.Path(file).name:offset for offset,file in args['flash_files'].items()}
assert actual.get('teo-robot-n16r8.bin')=='0x20000'
(out/'FLASH-INSTRUCTIONS.md').write_text((root/'docs/V045.md').read_text()+'\n\nOffsets from build flasher_args.json:\n```json\n'+json.dumps(args['flash_files'],indent=2)+'\n```\n')
(out/'CHANGELOG.md').write_text((root/'docs/V045.md').read_text())
(out/'HARDWARE-TEST-REPORT.md').write_text((root/'docs/V045.md').read_text()+f"\nApp bytes: {size} / 6291456; SHA256: {sha}\n")
shutil.copy(root/'firmware-size.txt',out/'firmware-size.txt')
shutil.copy(root/'docs/FONT-LICENSE.txt',out/'FONT-LICENSE.txt')
(out/'FLASH-OFFSETS.json').write_text(json.dumps({'board':'esp32s3-n16r8','preserve_nvs':True,'files':{(''+stem+'-ota.bin')if name=='teo-robot-n16r8.bin'else name:offset for name,offset in actual.items()},'merged':{stem+'-full.bin':'0x0'},'warning':'merged overwrites NVS gaps; OTA is preferred; see Vietnamese README'},indent=2))
report=f'''Release v0.4.0-test.5; image/manifest0.4.0.5 for old numeric OTA validator
Application {size} / 6291456 bytes
Flash16MB DIO; PSRAM8MB Octal80MHz expected (runtime reports actual)
Fixed GPIO left4/5 right6/7 TFT12/11/10/9/14 I2S15/16/17
Speaker TX enabled13/18/8; servo/range/line sensors remain disabled
Tests: host safety/differential/contract and Dashboard JS; real image verification follows
Xiaozhi: real I2S recording -> pinned Opus -> WSS protocol1; account/live test NOT PERFORMED
Hardware tests: NOT PERFORMED
Source {os.environ.get('GITHUB_SHA','unknown')}
'''
(out/'BUILD-REPORT.txt').write_text(report)
shutil.copy(root/'COMPATIBILITY-REPORT.json',out/'COMPATIBILITY-REPORT.json')
# Exact known test3 bootloader, verified against release digest. Optional ROM recovery only.
shutil.copy(root/'reference-bootloader-test3.bin',out/'bootloader-test3-reference.bin')
recovery={'erase_all':False,'preserve_nvs':True,'default':[{'file':'ota_data_initial.bin','offset':actual['ota_data_initial.bin']},{'file':stem+'-ota.bin','offset':actual['teo-robot-n16r8.bin']}],'bootloader_optional':{'file':'bootloader-test3-reference.bin','offset':actual['bootloader.bin'],'only_if':'ROM loader still fails and existing bootloader is identified as corrupted/mismatched; reference verified DIO16MB ESP32S3; no default requirement'},'never_write':['nvs','robot_data'],'partition_write_required':False}
for f in recovery['default']:
 start=int(f['offset'],0);end=start+(out/f['file']).stat().st_size
 assert end<=0x620000 and not(start<0xF000 and end>0x9000)and not(start<0x1000000 and end>0xC20000)
(out/'RECOVERY-ESP-TOOL.json').write_text(json.dumps(recovery,indent=2))
import zipfile
with zipfile.ZipFile(out/(stem+'-recovery.zip'),'w',zipfile.ZIP_DEFLATED)as z:
 for name in ['ota_data_initial.bin',stem+'-ota.bin','RECOVERY-ESP-TOOL.json','FLASH-INSTRUCTIONS.md','COMPATIBILITY-REPORT.json']:
  z.write(out/name,name)
(out/'SHA256SUMS.txt').write_text(''.join(f'{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n' for p in sorted(out.iterdir())if p.is_file()and p.name!='SHA256SUMS.txt'))
print(report)
