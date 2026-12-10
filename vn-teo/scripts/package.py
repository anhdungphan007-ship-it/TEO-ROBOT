"""Verify real build configuration and package sparse flash files; never include NVS."""
from pathlib import Path
import json, hashlib, shutil, sys, subprocess, zipfile, struct, os
root=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]).resolve();build=vn/'build';out=root/'dist';out.mkdir(exist_ok=True)
version=(root/'profile/VERSION').read_text().strip()
import re
assert re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+',version)
assert f'set(PROJECT_VER "{version}")' in (vn/'CMakeLists.txt').read_text()
cfg=(vn/'sdkconfig').read_text()
tests=json.loads((root/'test-results.json').read_text());assert tests['passed']

lvgl_sha=subprocess.check_output(['git','-C',str(vn/'components/lvgl__lvgl'),'rev-parse','HEAD'],text=True).strip()
assert lvgl_sha=='c033a98afddd65aaafeebea625382a94020fe4a7'
for line in ['CONFIG_IDF_TARGET="esp32s3"','CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y','CONFIG_ESPTOOLPY_FLASHMODE_DIO=y','CONFIG_SPIRAM_MODE_OCT=y','CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y','CONFIG_LANGUAGE_VI_VN=y','CONFIG_BOARD_TYPE_BREAD_COMPACT_WIFI_LCD=y','CONFIG_FLASH_DEFAULT_ASSETS=y','CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="partitions/teo-vn16m.csv"']:
 assert line in cfg,line
for line in ['CONFIG_USE_WECHAT_MESSAGE_STYLE=y','CONFIG_WEATHER_IDLE_DISPLAY_ENABLE=y','CONFIG_TOUCH_PANEL_ENABLE=y','CONFIG_SD_CARD_ENABLE=y','CONFIG_BOOTLOADER_SKIP_VALIDATE_ALWAYS=y']:
 assert line not in cfg,line
flash=json.loads((build/'flasher_args.json').read_text())['flash_files']
expected={0:'bootloader.bin',0x8000:'partition-table.bin',0xf000:'ota_data_initial.bin',0x20000:f'teo-xiaozhi-vn-{version}-app.bin'}
assert {int(k,0) for k in flash}==set(expected),flash
report={'hardware_tested':False,'lvgl_commit':lvgl_sha,'upstream_commit':'137deb6791a93e4571dc6e183d1c0960ed8b22af','idf_version':subprocess.check_output(['idf.py','--version'],text=True).strip(),'files':[],'nvs_preserved':[{'offset':'0x9000','size':'0x6000'},{'offset':'0xC20000','size':'0x3E0000'}],'old_teo_ota_compatible':False,'motor_tools':True,'native_streaming':True,'software_tests':tests,'version':version,'baseline_commit':'f26c53f96f72eb65a5813ff8fbbf3a34d054245b','max_motor_ms':3000,'default_motor_ms':200,'max_pwm_percent':40,'aec_enabled':False,'ota_client_implemented':True,'public_distribution':True,'public_visibility_requires_security_audit':True,'psram_expected_bytes':8388608,'ram_runtime_metrics':'Boot log and native SystemInfo heap statistics; hardware PSRAM capacity not proven by CI','configuration_namespaces_unchanged_from_native_v1':True}
for offset,path in sorted(flash.items(),key=lambda p:int(p[0],0)):
 addr=int(offset,0);src=build/path;data=src.read_bytes();name=expected[addr]
 if addr==0x20000: assert len(data)<0x600000 and data[0]==0xe9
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
for label,offset,size in [('nvs',0x9000,0x6000),('robot_data',0xc20000,0x3e0000),('ota_0',0x20000,0x600000),('ota_1',0x620000,0x600000)]:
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
# Compare actual table/assets to immutable v1.0 release digests observed via GitHub API.
assert hashlib.sha256((out/'partition-table.bin').read_bytes()).hexdigest()=='e350bc219885248da335e74c9fed6ce36f5eb07f4e6bc8018f43591d38695f6f', 'Required physical6MB partition mismatch'
report['partition_matches_required_6mb']=True
report['assets_pin']=json.loads((vn/'teo-assets-pin.json').read_text())
report['assets_identical_to_v1']=hashlib.sha256((vn/'main/teo_assets.bin').read_bytes()).hexdigest()=='45e97ec886ceedde7666dd1c266f5417feef63083c7273852f02592253e84e2d'
report['app_only_compatible_from_native_v1']=report['assets_identical_to_v1']
report['upgrade_from_v1_native_http_uploader_layout_compatible']=report['app_only_compatible_from_native_v1']
report['http_ota_disabled_after_upgrade']=True
report['ota_hardware_tested']=False
assert report['assets_identical_to_v1'],'App-only signed OTA requires unchanged native assets'
# A new rollback bootloader is necessary, but the native table/assets stay unchanged.
from manifest_native import manifest,sign
import base64
appname=f'teo-xiaozhi-vn-{version}-app.bin'
boot=(out/'bootloader.bin').read_bytes();boot_sha=hashlib.sha256(boot).hexdigest()
header=(vn/'main/boards/bread-compact-wifi-lcd/teo_boot_hash.h').read_text()
assert boot_sha in header and str(len(boot)) in header,'App does not pin packaged rollback bootloader'
report['app_only_compatible_from_native_v1']=False
report['app_layout_compatible_from_v1_1_0']=True
assert boot_sha=='24e49d8d3c86dc61416fcd6eaa6b25324ffdb528966688db85c28b65f8ec0712'
report['usb_rollback_bootloader_required']=False
report['app_ota_compatible_from_v111_if_device_hash_matches']=True
report['rollback_bootloader_sha256']=boot_sha
report['rollback_enabled_in_built_bootloader']=True
report['hardware_tested']=False
report['http_ota_disabled_after_upgrade']=True
report['upgrade_from_v1_native_http_uploader_layout_compatible']=False
report['full_bin_factory_only']=True
report['nvs_preservation_scope']='Sparse USB migration and app OTA only; factory merged BIN overwrites NVS padding'
migration=[{'offset':hex(addr),'file':appname}for addr in [0x20000,0x620000]]
# v1.1.1 rollback bootloader preserved bit-for-bit; no mandatory bootloader write.
if not report['assets_identical_to_v1']:migration.append({'offset':'0xa20000','file':'assets.bin'})
# Migration never writes otadata/partition/NVS. Flash app in both slots if selected slot is unknown.
(out/'FLASH-OFFSETS.json').write_text(json.dumps(migration,indent=2))
(out/'ACTUAL-BUILD-OFFSETS.json').write_text(json.dumps(report['files'],indent=2))
lock={'repository':'anhdungphan007-ship-it/TEO-ROBOT','release':'teo-xiaozhi-vn-v1.1.1','asset':'bootloader.bin','sha256':boot_sha,'bytes':len(boot),'compatibility':'native-v111-rollback'}
(out/'rollback_bootloader.lock.json').write_text(json.dumps(lock,indent=2))
m=sign(manifest(out/appname,out/'partition-table.bin',version=version,channel='stable'),root/'profile/teo_ota_public.pem',os.environ['TEO_OTA_SIGNING_KEY'])
(out/'manifest.json').write_text(json.dumps(m,ensure_ascii=False,indent=2))
(out/'manifest.sig').write_bytes(base64.b64decode(m['signature']))
subprocess.run([sys.executable,str(root/'tests/verify_v114_ota.py'),str(out)],check=True)
shutil.copy(root/'profile/teo_ota_public.pem',out/'OTA-PUBLIC-KEY.pem')
shutil.copy(root/'docs/OTA-PUBLIC.md',out/'OTA-PUBLIC.md')
shutil.copy(root/'tests/security-audit.json',out/'SECURITY-AUDIT.json')
# Emergency recovery: publish APP only, never a table/assets/full image for a
# device reporting the legacy 6MB layout. Keep exact ELF for future backtraces.
report['baseline_commit']='e4084f1aae263236ad1a647e2f23016d09563725'
report['full_bin_factory_only']=False
report['recovery_app_only']=True
report['legacy_6mb_boot_health_supported']=True
report['signed_ota_requires_exact_6mb_embedded_layout']=True
report['physical_runtime_partition']='Required6MB layout; binary table checked in CI; device table must match. No USB/OTA table or assets write.'
report['exact_v112_elf_retained']=False
elf=build/'xiaozhi_vn.elf';mapfile=build/'xiaozhi_vn.map'
assert elf.exists() and mapfile.exists()
report['elf_sha256']=hashlib.sha256(elf.read_bytes()).hexdigest()
with zipfile.ZipFile(out/f'teo-xiaozhi-vn-{version}-debug-elf.zip','w',zipfile.ZIP_DEFLATED) as z:
 z.write(elf,'xiaozhi_vn.elf');z.write(mapfile,'xiaozhi_vn.map')
for name in ('bootloader.bin','partition-table.bin','ota_data_initial.bin','assets.bin'):(out/name).unlink(missing_ok=True)
shutil.copy(root/'docs/BOOTLOOP-REPORT.md',out/'BOOTLOOP-REPORT.md')
for name in ['GPIO.md','HARDWARE-TEST.md','VOV-NETWORK-PROBE.json','STABILITY-REPORT.md','VOICE-COMMANDS.md']:shutil.copy(root/'docs'/name,out/name)
report.update(assets_embedded_in_app=True, assets_write_at_a20000=False, physical_button_offline=True, servo_and_range_opt_in=True, vietnamese_wakeword=False, aec_enabled=False, media_pcm_hardware_tested=False)
(out/'BUILD-REPORT.json').write_text(json.dumps(report,ensure_ascii=False,indent=2))
shutil.copy(root/'tests/network-source-probe.json',out/'NETWORK-SOURCE-PROBE.json')
# USB archive contains only safe sparse migration files and documentation.
exclude={'partition-table.bin','ota_data_initial.bin','assets.bin','bootloader.bin'}
if not report['assets_identical_to_v1']:exclude.remove('assets.bin')
included=[p for p in sorted(out.iterdir())if p.is_file()and p.name not in exclude and p.suffix!='.zip' and not p.name.startswith('SHA256SUMS')]
(out/'SHA256SUMS-USB.txt').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest()+'  '+p.name+'\n'for p in included))
with zipfile.ZipFile(out/f'teo-xiaozhi-vn-{version}-usb.zip','w',zipfile.ZIP_DEFLATED)as z:
 for p in included+[out/'SHA256SUMS-USB.txt']:z.write(p,p.name)
# OTA bundle contains only signed APP payload and matching authentication metadata.
ota_files=[out/appname,out/'manifest.json',out/'manifest.sig',out/'OTA-PUBLIC-KEY.pem',out/'FLASH-INSTRUCTIONS.md',out/'BUILD-REPORT.json']
(out/'SHA256SUMS-OTA.txt').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest()+'  '+p.name+'\n' for p in ota_files))
with zipfile.ZipFile(out/f'teo-xiaozhi-vn-{version}-ota-6mb.zip','w',zipfile.ZIP_DEFLATED) as z:
 for p in ota_files+[out/'SHA256SUMS-OTA.txt']:z.write(p,p.name)
(out/'SHA256SUMS.txt').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest()+'  '+p.name+'\n'for p in sorted(out.iterdir())if p.is_file()and p.name!='SHA256SUMS.txt'))
print(json.dumps(report,ensure_ascii=False,indent=2))
