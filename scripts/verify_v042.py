#!/usr/bin/env python3
import pathlib,json,hashlib,struct,tempfile,subprocess
root=pathlib.Path(__file__).resolve().parents[1];m=json.loads((root/'dist/manifest.json').read_text());image=(root/'dist/teo-robot-v0.4.0-test.6-ota.bin').read_bytes()
assert m['version']=='0.4.0.6'and m['board']=='esp32s3-n16r8'
assert image[2]==2 and image[3]>>4==4, 'DIO/16MB header'
assert image[0]==0xe9 and struct.unpack_from('<H',image,12)[0]==9
assert struct.unpack_from('<I',image,32)[0]==0xabcd5432
assert image[48:80].split(b'\0')[0]==b'0.4.0.6'
assert image[80:112].split(b'\0')[0]==b'teo-robot-n16r8'
assert len(image)==m['size']<=0x600000 and hashlib.sha256(image).hexdigest()==m['sha256']
assert hashlib.sha256((root/'partitions.csv').read_bytes()).hexdigest()=='a5754310114dcb0c2b46c3a988498d2cb45aca117161b5a1c6660289ec0fbc81'
sdk=(root/'sdkconfig').read_text();assert 'CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y'in sdk and 'CONFIG_SPIRAM_MODE_OCT=y'in sdk and 'CONFIG_SPIRAM_SPEED_80M=y'in sdk and 'CONFIG_ESPTOOLPY_FLASHMODE_DIO=y'in sdk
assert 'CONFIG_MBEDTLS_DEFAULT_MEM_ALLOC=y' in sdk
assert '# CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC is not set' in sdk
with tempfile.TemporaryDirectory() as td:
 p=pathlib.Path(td)/'payload';s=pathlib.Path(td)/'signature';p.write_text(f"{m['board']}|{m['version']}|{m['size']}|{m['sha256']}");sig=bytes.fromhex(m['signature']);s.write_bytes(sig)
 cmd=['openssl','dgst','-sha256','-verify',str(root/'main/ota_public.pem'),'-signature',str(s),str(p)]
 assert subprocess.run(cmd,capture_output=True).returncode==0
 s.write_bytes(bytes([sig[0]^1])+sig[1:]);assert subprocess.run(cmd,capture_output=True).returncode!=0
print('PASS real OTA ESP32-S3 image/version/project/size/SHA/RSA/tamper rejection, unchanged partition map, Flash16MB DIO + PSRAM Octal80MHz')

from ota_manifest import canonical
with tempfile.TemporaryDirectory()as td:
 p=pathlib.Path(td)/'payload';sig=pathlib.Path(td)/'sig';p.write_bytes(canonical(m));sig.write_bytes(bytes.fromhex(m['signature_v2']));cmd=['openssl','dgst','-sha256','-verify',str(root/'main/ota_public.pem'),'-signature',str(sig),str(p)]
 assert subprocess.run(cmd,capture_output=True).returncode==0
 for k,v in [('deploy',not m['deploy']),('url','https://attacker.invalid/fw.bin'),('channel','stable'),('partition_sha256','0'*64),('release','0.4.0-test.999')]:
  modified=dict(m);modified[k]=v;p.write_bytes(canonical(modified));assert subprocess.run(cmd,capture_output=True).returncode!=0,k
print('PASS signed manifest v2 rejects deploy/URL/channel/layout/release tampering')
