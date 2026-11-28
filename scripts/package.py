#!/usr/bin/env python3
"""Run after idf.py build; sign metadata with a key supplied via Actions secret."""
import hashlib,json,pathlib,shutil,subprocess,os,tempfile
root=pathlib.Path(__file__).resolve().parents[1]; out=root/'dist';out.mkdir(exist_ok=True)
build=root/'build'; app=build/'teo-robot-n16r8.bin'; size=app.stat().st_size
assert size<=0x600000, 'Application exceeds OTA slot'
for src,dst in [(app,'teo-robot-v0.3.1-ota.bin'),(build/'bootloader/bootloader.bin','bootloader.bin'),(build/'partition_table/partition-table.bin','partition-table.bin'),(build/'ota_data_initial.bin','ota_data_initial.bin')]:shutil.copy(src,out/dst)
args=json.loads((build/'flasher_args.json').read_text());parts=[]
for offset,file in args['flash_files'].items():parts.extend([offset,str(build/file)])
subprocess.run(['python',os.environ['IDF_PATH']+'/components/esptool_py/esptool/esptool.py','--chip','esp32s3','merge_bin','-o',str(out/'teo-robot-v0.3.1-merged.bin'),'--flash_mode','dio','--flash_size','16MB',*parts],check=True)
sha=hashlib.sha256(app.read_bytes()).hexdigest()
manifest=dict(board='esp32s3-n16r8',version='0.3.1',size=size,sha256=sha,changes='Tiểu Trí MCP bridge and VAD in phone app; held manual controls; signed Android OTA; Dashboard authentication/session fixes. GPIO1/2 and GPIO10/42 unchanged. Voice front pulse capped200ms; LED locked until confirmed. Hardware and live server tests pending.')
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
shutil.copy(root/'docs/V031.md',out/'README.md')
shutil.copy(root/'docs/V031.md',out/'RELEASE-NOTES.md')
(out/'FLASH-TOOL.txt').write_text("TÈO 0.3.0-diag1 — ESP32-S3 N16R8\nCách ưu tiên cập nhật: Dashboard -> Cập nhật firmware -> chọn manifest.json và teo-robot-v0.3.1-ota.bin. Giữ NVS/Wi-Fi/token; không cần Python trên laptop.\n\nESP Tool qua USB (chỉ cho mạch đang có phân vùng TEO-ROBOT 16 MB cùng layout):\n- Ngắt nguồn motor/đèn.\n- KHÔNG chọn Erase Flash.\n- File ota_data_initial.bin tại 0xF000.\n- File teo-robot-v0.3.1-ota.bin tại 0x20000.\n- Ghi cả hai để chọn lại slot ota_0; giữ bootloader, partition table và NVS hiện có. Kiểm tra layout nvs=0x9000, ota_0=0x20000, ota_1=0x620000, robot_data=0xC20000 trước khi dùng cách này.\n- App-only tại 0x20000 không đảm bảo được chọn chạy nếu OTA metadata trước đó đang chọn slot 1; do đó cần cùng ota_data_initial.bin.\n- Sau nạp, chờ boot 60 giây, kiểm tra phiên bản 0.3.0-diag1 và mục Xe & Đèn.\n\nmerged.bin chỉ dùng lần đầu/khôi phục đầy đủ tại 0x0: sẽ ghi qua khoảng NVS và OTA metadata, có thể mất cấu hình. Không dùng merged để cập nhật thông thường.\n\nMotor không tự chạy sau boot. Test từng motor sau xác nhận dây/kê bánh và mở khóa thủ công. Đèn chưa gán GPIO. Chưa có kiểm thử phần cứng thật.\n",encoding='utf-8')
info=json.loads((build/'project_description.json').read_text())
report=f"Firmware v0.3.1\nESP-IDF: {info.get('idf_ver','v5.4.2')}\nBoard: esp32s3-n16r8\nApplication: {size} / {0x600000} bytes ({100*size/0x600000:.2f}%)\nFlash: DIO mode; 16 MB configured; actual capacity reported at runtime\nPSRAM: 8 MB expected, Octal 80 MHz; actual capacity reported at runtime\nRobot/Lab/Vehicle host tests and bridge tests: PASS in Actions software-check step\nReal motor adapter: GPIO1/2/10/42; disabled at boot until manual arming. LED GPIO unassigned.\nXiaozhi: phone WebSocket MCP bridge and STT compatibility path; live account test NOT PERFORMED\nAndroid audio / Lyli OTG testing: NOT PERFORMED\nHardware testing: NOT PERFORMED\nSource: {os.environ.get('GITHUB_SHA','unknown')}\n"
(out/'BUILD-REPORT.txt').write_text(report)
(out/'SHA256SUMS.txt').write_text(''.join(f'{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n'for p in sorted(out.iterdir())if p.is_file() and p.name!='SHA256SUMS.txt'))
print(report)

