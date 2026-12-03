#!/usr/bin/env python3
"""Package hardware test while retaining v3-compatible signed numeric manifest."""
import hashlib,json,pathlib,shutil,subprocess,os,tempfile
root=pathlib.Path(__file__).resolve().parents[1];out=root/'dist';out.mkdir(exist_ok=True)
build=root/'build';app=build/'teo-robot-n16r8.bin';size=app.stat().st_size
assert size<=0x600000
stem='teo-robot-v0.4.0-test.1'
for src,name in [(app,stem+'-ota.bin'),(build/'bootloader/bootloader.bin','bootloader.bin'),(build/'partition_table/partition-table.bin','partition-table.bin'),(build/'ota_data_initial.bin','ota_data_initial.bin')]:shutil.copy(src,out/name)
args=json.loads((build/'flasher_args.json').read_text());parts=[]
for offset,file in args['flash_files'].items():parts += [offset,str(build/file)]
subprocess.run(['python',os.environ['IDF_PATH']+'/components/esptool_py/esptool/esptool.py','--chip','esp32s3','merge_bin','-o',str(out/(stem+'-merged.bin')),'--flash_mode','dio','--flash_size','16MB',*parts],check=True)
sha=hashlib.sha256(app.read_bytes()).hexdigest()
m=dict(board='esp32s3-n16r8',version='0.4.0',release='v0.4.0-test.1',size=size,sha256=sha,changes='Hardware test: 4WD leftGPIO4/5 rightGPIO6/7; ST7735 SPI12/11/10/9/14; INMP441 I2S15/16/17 real RMS/WAV; Xiaozhi Opus/WSS ASR test; speaker/sensors disabled. Hardware unverified.')
payload=f"{m['board']}|{m['version']}|{size}|{sha}".encode()
with tempfile.TemporaryDirectory() as tmp:
 key=pathlib.Path(tmp)/'key';key.write_text(os.environ['TEO_OTA_SIGNING_KEY']);key.chmod(0o600)
 pub=subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout']);assert pub.strip()==(root/'main/ota_public.pem').read_bytes().strip()
 p=pathlib.Path(tmp)/'payload';p.write_bytes(payload);sig=subprocess.check_output(['openssl','dgst','-sha256','-sign',str(key),str(p)]);assert len(sig)==256
 m['signature']=sig.hex()
(out/'manifest.json').write_text(json.dumps(m,ensure_ascii=False,indent=2))
for src,name in [(root/'partitions.csv','partitions.csv'),(root/'docs/V040.md','README.md'),(root/'docs/V040.md','RELEASE-NOTES.md'),(root/'vendor/opus/COPYING','OPUS-LICENSE.txt'),(root/'vendor/esp-protocols/components/esp_websocket_client/LICENSE','ESP-PROTOCOLS-LICENSE.txt')]:shutil.copy(src,out/name)
(out/'FLASH-OFFSETS.json').write_text(json.dumps({'board':'esp32s3-n16r8','preserve_nvs':True,'files':{'bootloader.bin':'0x0','partition-table.bin':'0x8000','ota_data_initial.bin':'0xF000',stem+'-ota.bin':'0x20000'},'merged':{stem+'-merged.bin':'0x0'},'warning':'merged overwrites NVS gaps; OTA is preferred; see Vietnamese README'},indent=2))
report=f'''Release v0.4.0-test.1; image/manifest0.4.0 for old numeric OTA validator
Application {size} / 6291456 bytes
Flash16MB DIO; PSRAM8MB Octal80MHz expected (runtime reports actual)
Fixed GPIO left4/5 right6/7 TFT12/11/10/9/14 I2S15/16/17
Peripheral errors bounded; no speaker/servo/range/line sensor initialization
Tests: host safety/differential/contract and Dashboard JS; real image verification follows
Xiaozhi: real I2S recording -> pinned Opus -> WSS protocol1; account/live test NOT PERFORMED
Hardware tests: NOT PERFORMED
Source {os.environ.get('GITHUB_SHA','unknown')}
'''
(out/'BUILD-REPORT.txt').write_text(report)
(out/'SHA256SUMS.txt').write_text(''.join(f'{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n' for p in sorted(out.iterdir())if p.is_file()and p.name!='SHA256SUMS.txt'))
print(report)
