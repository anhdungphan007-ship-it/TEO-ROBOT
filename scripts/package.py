#!/usr/bin/env python3
"""Run after idf.py build; sign metadata with a key supplied via Actions secret."""
import hashlib,json,pathlib,shutil,subprocess,os,tempfile
root=pathlib.Path(__file__).resolve().parents[1]; out=root/'dist';out.mkdir(exist_ok=True)
build=root/'build'; app=build/'teo-robot-n16r8.bin'; size=app.stat().st_size
assert size<=0x600000, 'Application exceeds OTA slot'
for src,dst in [(app,'teo-robot-v0.2.1-rc1-ota.bin'),(build/'bootloader/bootloader.bin','bootloader.bin'),(build/'partition_table/partition-table.bin','partition-table.bin'),(build/'ota_data_initial.bin','ota_data_initial.bin')]:shutil.copy(src,out/dst)
args=json.loads((build/'flasher_args.json').read_text());parts=[]
assert {int(offset, 0) for offset in args['flash_files']} == {0, 0x8000, 0xf000, 0x20000}, args['flash_files']
for offset,file in args['flash_files'].items():parts.extend([offset,str(build/file)])
subprocess.run(['python',os.environ['IDF_PATH']+'/components/esptool_py/esptool/esptool.py','--chip','esp32s3','merge_bin','-o',str(out/'teo-robot-v0.2.1-rc1-merged.bin'),'--flash_mode','dio','--flash_freq','40m','--flash_size','16MB',*parts],check=True)
merged=out/'teo-robot-v0.2.1-rc1-merged.bin'
header=merged.read_bytes()[:4]
assert header == bytes([0xe9, header[1], 2, 0x40]), header.hex()
subprocess.run(['python',os.environ['IDF_PATH']+'/components/esptool_py/esptool/esptool.py','--chip','esp32s3','image_info',str(merged)],check=True)
sha=hashlib.sha256(app.read_bytes()).hexdigest()
manifest=dict(board='esp32s3-n16r8',version='0.2.1-rc1',size=size,sha256=sha,changes='Virtual Hardware Lab preview: 4 motor ảo, sensor scenarios, Simulation/Hybrid/Hardware config, emergency latch; real adapters and Xiaozhi conversation NOT integrated; hardware/Android/Lyli untested.')
payload=f"{manifest['board']}|{manifest['version']}|{size}|{sha}".encode()
with tempfile.TemporaryDirectory() as tmp:
 key=pathlib.Path(tmp)/'key.pem';key.write_text(os.environ['TEO_OTA_SIGNING_KEY']);key.chmod(0o600)
 pub=subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout'])
 assert pub.strip()==(root/'main/ota_public.pem').read_bytes().strip(),'Signing key differs from embedded public key'
 p=pathlib.Path(tmp)/'payload';p.write_bytes(payload)
 signature=subprocess.check_output(['openssl','dgst','-sha256','-sign',str(key),str(p)])
 assert len(signature)==256
 manifest['signature']=signature.hex()
 sig=pathlib.Path(tmp)/'sig';sig.write_bytes(signature)
 subprocess.run(['openssl','dgst','-sha256','-verify',str(root/'main/ota_public.pem'),'-signature',str(sig),str(p)],check=True)
(out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2))
shutil.copy(root/'partitions.csv',out/'partitions.csv')
shutil.copy(root/'README.md',out/'README.md')
shutil.copy(root/'docs/VIRTUAL-LAB.md',out/'VIRTUAL-LAB.md')
info=json.loads((build/'project_description.json').read_text())
report=f"Firmware v0.2.1-rc1\nESP-IDF: {info.get('idf_ver','v5.4.2')}\nBoard: esp32s3-n16r8\nApplication: {size} / {0x600000} bytes ({100*size/0x600000:.2f}%)\nFlash: 16 MB configured; actual capacity reported at runtime\nPSRAM: 8 MB expected, Octal 80 MHz; actual capacity reported at runtime\nLab host tests: PASS in Actions software-check step\nReal adapters: UNAVAILABLE; all motor GPIO locked\nXiaozhi conversation: NOT INTEGRATED\nAndroid audio / Lyli OTG testing: NOT PERFORMED\nHardware testing: NOT PERFORMED\nSource: {os.environ.get('GITHUB_SHA','unknown')}\n"
(out/'BUILD-REPORT.txt').write_text(report)
(out/'SHA256SUMS.txt').write_text(''.join(f'{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n'for p in sorted(out.iterdir())if p.is_file() and p.name!='SHA256SUMS.txt'))
print(report)

