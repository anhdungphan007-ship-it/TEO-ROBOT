#!/usr/bin/env python3
"""Verify upgrade compatibility using the actual built image and trusted key."""
import hashlib,json,pathlib,re,struct,subprocess,tempfile
root=pathlib.Path(__file__).resolve().parents[1]
out=root/'dist';m=json.loads((out/'manifest.json').read_text())
image=(out/'teo-robot-v0.3.1-ota.bin').read_bytes()
assert m['version']=='0.3.1' and re.fullmatch(r'[0-9.]+',m['version'])
assert m['board']=='esp32s3-n16r8' and m['size']==len(image)<=0x600000
assert hashlib.sha256(image).hexdigest()==m['sha256']
assert image[0]==0xe9 and struct.unpack_from('<H',image,12)[0]==9
assert struct.unpack_from('<I',image,32)[0]==0xabcd5432
assert image[48:80].split(b'\0')[0]==b'0.3.1'
assert image[80:112].split(b'\0')[0]==b'teo-robot-n16r8'
assert hashlib.sha256((root/'partitions.csv').read_bytes()).hexdigest()=='a5754310114dcb0c2b46c3a988498d2cb45aca117161b5a1c6660289ec0fbc81'
assert (root/'phone/app/src/main/assets/ota_public.pem').read_bytes()==(root/'main/ota_public.pem').read_bytes()
with tempfile.TemporaryDirectory() as tmp:
 p=pathlib.Path(tmp);(p/'payload').write_text(f"{m['board']}|{m['version']}|{m['size']}|{m['sha256']}")
 sig=bytearray.fromhex(m['signature']);(p/'sig').write_bytes(sig)
 cmd=['openssl','dgst','-sha256','-verify',str(root/'main/ota_public.pem'),'-signature',str(p/'sig'),str(p/'payload')]
 subprocess.run(cmd,check=True)
 sig[0]^=1;(p/'sig').write_bytes(sig)
 assert subprocess.run(cmd,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode!=0
print('PASS: real OTA image header/version/board/size/SHA256/signature, bad signature rejected, unchanged NVS/OTA partition map and shared APK public key')
