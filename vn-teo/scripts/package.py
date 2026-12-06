"""Verify real build configuration and package sparse flash files; never include NVS."""
from pathlib import Path
import json, hashlib, shutil, sys, subprocess, zipfile, struct, os
root=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]).resolve();build=vn/'build';out=root/'dist';out.mkdir(exist_ok=True)
cfg=(vn/'sdkconfig').read_text()
lvgl_sha=subprocess.check_output(['git','-C',str(vn/'components/lvgl__lvgl'),'rev-parse','HEAD'],text=True).strip()
assert lvgl_sha=='c033a98afddd65aaafeebea625382a94020fe4a7'
for line in ['CONFIG_IDF_TARGET="esp32s3"','CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y','CONFIG_ESPTOOLPY_FLASHMODE_DIO=y','CONFIG_SPIRAM_MODE_OCT=y','CONFIG_LANGUAGE_VI_VN=y','CONFIG_BOARD_TYPE_BREAD_COMPACT_WIFI_LCD=y','CONFIG_FLASH_DEFAULT_ASSETS=y','CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="partitions/teo-vn16m.csv"']:
 assert line in cfg,line
for line in ['CONFIG_TOUCH_PANEL_ENABLE=y','CONFIG_SD_CARD_ENABLE=y','CONFIG_BOOTLOADER_SKIP_VALIDATE_ALWAYS=y']:
 assert line not in cfg,line
flash=json.loads((build/'flasher_args.json').read_text())['flash_files']
expected={0:'bootloader.bin',0x8000:'partition-table.bin',0xf000:'ota_data_initial.bin',0x20000:'teo-xiaozhi-vn-1.0.0-app.bin',0xa20000:'assets.bin'}
assert {int(k,0) for k in flash}==set(expected),flash
report={'hardware_tested':False,'lvgl_commit':lvgl_sha,'upstream_commit':'137deb6791a93e4571dc6e183d1c0960ed8b22af','idf_version':subprocess.check_output(['idf.py','--version'],text=True).strip(),'files':[],'nvs_preserved':[{'offset':'0x9000','size':'0x6000'},{'offset':'0xC20000','size':'0x3E0000'}],'old_teo_ota_compatible':False,'motor_tools':False,'native_streaming':True}
for offset,path in sorted(flash.items(),key=lambda p:int(p[0],0)):
 addr=int(offset,0);src=build/path;data=src.read_bytes();name=expected[addr]
 if addr==0x20000: assert len(data)<0x400000 and data[0]==0xe9
 if addr==0xa20000: assert len(data)<=0x200000 and len(data)>12
 if addr==0xf000: assert len(data)==0x2000 and set(data)=={255}
 if addr==0: assert len(data)<0x8000 and data[0]==0xe9 and data[2]==2 and (data[3]>>4)==4, 'Bootloader must be DIO 16MB'
 # No component write may overlap existing configuration/data.
 for start,end in [(0x9000,0xf000),(0xc20000,0x1000000)]: assert not(addr<end and addr+len(data)>start)
 (out/name).write_bytes(data)
 report['files'].append({'offset':hex(addr),'file':name,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest()})
# Decode the actual binary table produced by IDF; compare with required data ranges.
partcsv=subprocess.check_output(['python',os.environ['IDF_PATH']+'/components/partition_table/gen_esp32part.py',str(out/'partition-table.bin')],text=True)
(out/'ACTUAL-PARTITIONS.csv').write_text(partcsv)
for label,offset,size in [('nvs',0x9000,0x6000),('robot_data',0xc20000,0x3e0000),('ota_0',0x20000,0x400000),('ota_1',0x620000,0x400000),('assets',0xa20000,0x200000)]:
 raw=(out/'partition-table.bin').read_bytes();found=False
 for idx in range(0,len(raw),32):
  row=raw[idx:idx+32]
  if len(row)<32 or row[:2]!=b'\xaa\x50':continue
  _,_,_,addr,length,name,_=struct.unpack('<HBBII16sI',row)
  if name.rstrip(b'\0').decode()==label: assert (addr,length)==(offset,size);found=True
 assert found,label
shutil.copy(vn/'sdkconfig',out/'sdkconfig')
shutil.copy(vn/'dependencies.lock',out/'dependencies.lock')
shutil.copy(root/'docs/FONT-LICENSE.txt',out/'FONT-LICENSE.txt')
shutil.copy(vn/'LICENSE',out/'UPSTREAM-LICENSE.txt')
shutil.copy(vn/'components/lvgl__lvgl/LICENCE.txt',out/'LVGL-LICENSE.txt')
shutil.copy(root/'docs/FLASH-INSTRUCTIONS.md',out/'FLASH-INSTRUCTIONS.md')
shutil.copy(root/'docs/RELEASE-NOTES.md',out/'RELEASE-NOTES.md')
(out/'BUILD-REPORT.json').write_text(json.dumps(report,ensure_ascii=False,indent=2))
(out/'FLASH-OFFSETS.json').write_text(json.dumps(report['files'],indent=2))
sums=''.join(hashlib.sha256(p.read_bytes()).hexdigest()+'  '+p.name+'\n' for p in sorted(out.iterdir()) if p.is_file())
(out/'SHA256SUMS.txt').write_text(sums)
with zipfile.ZipFile(out/'teo-xiaozhi-vn-1.0.0-usb.zip','w',zipfile.ZIP_DEFLATED) as z:
 for p in sorted(out.iterdir()):
  if p.suffix!='.zip': z.write(p,p.name)
print(json.dumps(report,ensure_ascii=False,indent=2))
