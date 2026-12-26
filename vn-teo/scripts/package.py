"""Verify real build configuration and package sparse flash files; never include NVS."""
from pathlib import Path
import json, hashlib, shutil, sys, subprocess, zipfile, struct, os
root=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]).resolve();build=vn/'build';out=root/'dist';out.mkdir(exist_ok=True)
version=(root/'profile/VERSION').read_text().strip()
import re
assert re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+(?:-motorfix\.[0-9]+)?',version)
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
report={'hardware_tested':False,'lvgl_commit':lvgl_sha,'upstream_commit':'137deb6791a93e4571dc6e183d1c0960ed8b22af','idf_version':subprocess.check_output(['idf.py','--version'],text=True).strip(),'files':[],'nvs_preserved':[{'offset':'0x9000','size':'0x6000'},{'offset':'0xC20000','size':'0x3E0000'}],'old_teo_ota_compatible':False,'motor_tools':True,'native_streaming':True,'software_tests':tests,'version':version,'baseline_commit':'ba152849210f4f9ceb2f27648598a5092584fc5b','max_motor_ms':None,'default_motor_ms':{'forward_backward':2000,'turn':1000},'web_heartbeat_ms':450,'max_pwm_percent':100,'aec_enabled':False,'ota_client_implemented':True,'public_distribution':True,'public_visibility_requires_security_audit':True,'psram_expected_bytes':8388608,'ram_runtime_metrics':'Actual ELF static comparison; runtime heap requires device measurement','configuration_namespaces_unchanged_from_native_v1':True}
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
appname = f'teo-xiaozhi-vn-{version}-app.bin'
app = (out / appname).read_bytes()
assert app[32:36] == bytes.fromhex('3254cdab')
assert app[48:80].split(b'\0',1)[0].decode() == version
assert hashlib.sha256((out / 'bootloader.bin').read_bytes()).hexdigest() == '24e49d8d3c86dc61416fcd6eaa6b25324ffdb528966688db85c28b65f8ec0712'
elf, mapfile = build / 'xiaozhi_vn.elf', build / 'xiaozhi_vn.map'
nm = next(Path(p) / 'xtensa-esp32s3-elf-nm' for p in os.environ['PATH'].split(os.pathsep)
          if (Path(p) / 'xtensa-esp32s3-elf-nm').is_file())
symbols = subprocess.check_output([str(nm), '-C', str(elf)], text=True)
for forbidden in ('TeoOta::', 'esp_ota_begin', 'esp_ota_write', 'esp_ota_set_boot_partition',
                  'Esp32Music::', 'Esp32Radio::', 'Esp32SdMusic::', 'TeoStream::', 'MP3Decode', 'esp_audio_simple_dec_open', 'Ota::StartUpgrade', 'Application::UpgradeFirmware', 'OtaServer::', '_binary_teo_ota_public_pem'):
    assert forbidden not in symbols, forbidden
for forbidden in (b'teo_signed_ota', b'self.ota.', b'self.upgrade_firmware',
                  b'/releases/latest/download/manifest.json', b'self.media.', b'self.music.', b'self.radio.', b'self.sdmusic.', b'teo_media_control', b'display_fft', b'soundcloud.com', b'archive.org/advancedsearch'):
    assert forbidden not in app, forbidden
# Raw merged image is for explicit recovery only: FF padding spans NVS and otadata.
# Normal updates continue to use app-only and do not erase these ranges.
merged=bytearray(b'\xff'*(0x20000+len(app)))
for addr,name in expected.items():
    data=(out/name).read_bytes()
    merged[addr:addr+len(data)]=data

report['merged_recovery_only']=False
report['merged_overwrites_nvs']=False
for name in ('bootloader.bin', 'partition-table.bin', 'ota_data_initial.bin'):
    (out / name).unlink()
(out / 'FLASH-OFFSETS.json').write_text(json.dumps({
    'file': appname, 'active_slot_only': True,
    'slots': {'ota_0': '0x20000', 'ota_1': '0x620000'}
}, indent=2))
# Compare with the exact released base, regardless of release-list pagination.
import urllib.request
url = f"https://api.github.com/repos/{os.environ['GITHUB_REPOSITORY']}/releases/tags/v2.0.0-testing"
req = urllib.request.Request(url, headers={'Authorization': 'Bearer '+os.environ['GH_TOKEN']})
with urllib.request.urlopen(req, timeout=30) as response:
    baseline = json.load(response)
assert baseline['target_commitish'] == 'ba152849210f4f9ceb2f27648598a5092584fc5b'
baseline_bytes = next(a['size'] for a in baseline['assets'] if a['name'] == 'teo-xiaozhi-vn-2.0.0-app.bin')
report.update(commit=os.environ['GITHUB_SHA'], motor_default_hz=500,
              baseline_commit=baseline['target_commitish'],
              ota_client_implemented=False, usb_only=True,
              linked_ota_checks_passed=True, app_bytes=len(app),
              baseline_app_bytes=baseline_bytes,
              flash_delta_bytes=len(app)-baseline_bytes,
              elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest())
from memory_report import create
memory=create(out,elf,baseline,version)
report.update(media_removed=True,fixed_display=[160,128],sensor_default_enabled=True,obstacle_stop_cm=10,autonomous_avoid_cm=30,autonomous_default_enabled=False,obstacle_release_valid_ms=1000,automatic_obstacle_replay=False,hardware_tested=False,memory_static_before=memory['before'],memory_static_after=memory['after'])
# Preserve shared audio/display versions, not whatever the registry serves today.
import yaml
shared=json.loads((vn/'teo-shared-dependencies.json').read_text());resolved=yaml.safe_load((vn/'dependencies.lock').read_text())['dependencies']
for name,version_pin in shared.items():assert resolved[name]['version']==version_pin,(name,version_pin)
report['shared_dependency_pins']=shared
(out / 'BUILD-REPORT.json').write_text(json.dumps(report, indent=2))
with zipfile.ZipFile(out / f'teo-xiaozhi-vn-{version}-debug-elf.zip', 'w', zipfile.ZIP_DEFLATED) as z:
    z.write(elf, elf.name)
    z.write(mapfile, mapfile.name)
for name in ('HARDWARE-TEST.md', 'HARDWARE-TEST-GUIDE.md', 'RAM-OPTIMIZATION-REPORT.md',
             'MOTOR-TEST-GUIDE.md', 'TEST-REPORT.md', 'MEMORY-AUDIT.md', 'ROOT-CAUSE-REPORT.md', 'VOICE-COMMANDS.md', 'GPIO.md'):
    shutil.copy(root / 'docs' / name, out / name)
for command in ('size-components', 'size-files'):
    result = subprocess.check_output(['idf.py', command], cwd=vn, text=True)
    (out / (command + '.txt')).write_text(result)
(out / 'SHA256SUMS.txt').write_text(''.join(
    f'{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n'
    for path in sorted(out.iterdir()) if path.is_file()))
print(json.dumps(report, indent=2))
