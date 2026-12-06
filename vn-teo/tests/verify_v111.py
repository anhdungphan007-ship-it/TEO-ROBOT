from pathlib import Path
import base64,copy,json,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1]).resolve();sys.path.insert(0,str(root/'scripts'))
from manifest_native import canonical,sign,verify,FIELDS
# Existing motor/boot/STOP/timeout/replay tests remain mandatory.
subprocess.run([sys.executable,str(root/'tests/verify_v11.py'),str(vn)],check=True)
subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Werror',str(root/'tests/audio_ota_test.cpp'),'-o','/tmp/teo-audio-ota-test'],check=True)
output=subprocess.check_output(['/tmp/teo-audio-ota-test'],text=True)
wire=next(line[len('CANONICAL:'):]for line in output.splitlines()if line.startswith('CANONICAL:'))
parts=wire.split('|');assert parts[0]=='teo-native-ota-v3';cross=dict(zip(FIELDS,parts[1:]));assert len(cross)==len(FIELDS)
for f in ('size','assets_size','flash_bytes','psram_bytes'):cross[f]=int(cross[f])
cross['deploy']=cross['deploy']=='true';assert canonical(cross).decode()==wire
print(next(line for line in output.splitlines()if line.startswith('PASS')))
with tempfile.TemporaryDirectory()as d:
 p=Path(d);key=p/'key.pem';pub=p/'pub.pem'
 subprocess.run(['openssl','genpkey','-algorithm','RSA','-pkeyopt','rsa_keygen_bits:2048','-out',str(key)],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,check=True)
 pub.write_bytes(subprocess.check_output(['openssl','pkey','-in',str(key),'-pubout'],stderr=subprocess.DEVNULL))
 m=dict.fromkeys(FIELDS,'field');m.update(size=123,assets_size=322459,flash_bytes=16777216,psram_bytes=8388608,deploy=True,version='1.1.2')
 signed=sign(m,pub,key.read_text());assert verify(signed,pub)
 for f in FIELDS:
  tampered=copy.deepcopy(signed)
  if type(tampered[f])is bool:tampered[f]=False
  elif type(tampered[f])is int:tampered[f]+=1
  else:tampered[f]+='x'
  assert not verify(tampered,pub),f
 bad=dict(signed,signature=base64.b64encode(bytes(256)).decode());assert not verify(bad,pub)
 bad=dict(signed,signature='invalid!');assert not verify(bad,pub)
 for f in FIELDS:
  bad=dict(signed);del bad[f];assert not verify(bad,pub)
 # No keys survive this temporary directory and no private values are printed.

app=(vn/'main/application.cc').read_text();codec=(vn/'main/audio/codecs/no_audio_codec.cc').read_text();ota=(vn/'main/boards/bread-compact-wifi-lcd/teo_ota.cc').read_text();audio=(vn/'main/boards/bread-compact-wifi-lcd/teo_audio.cc').read_text()
# C++ formatting must not weaken semantic contract checks.
compact_ota=''.join(ota.split());compact_audio=''.join(audio.split())
for t in ['TeoAudio::Input(dest+done','teo_audio::Dac','static std::array<int32_t,512>','TeoAudio::Output'] :assert t in codec,t
assert ' >> 12' not in codec
for t in ['mbedtls_pk_verify','mbedtls_sha256','esp_ota_abort','transfer.Done','esp_ota_set_boot_partition','esp_ota_mark_app_valid_cancel_rollback','esp_ota_mark_app_invalid_rollback_and_reboot','TEO_BOOT_SHA','FlashHash(0x8000,3072)','disable_auto_redirect=true','crt_bundle_attach=esp_crt_bundle_attach','1800000000LL','power_until','TeoMotor::BeginMaintenance(3)']:assert ''.join(t.split()) in compact_ota,t
assert ota.index('transfer.Done')<ota.index('esp_ota_set_boot_partition')
assert 'esp_flash_write' not in ota and 'nvs_flash_erase' not in ota
for t in ['PauseForMaintenance','!TeoAudio::Busy() && !TeoOta::Busy()','TeoOta::Init()']:assert t in app,t
for t in ['MALLOC_CAP_SPIRAM','teo_audio::WavHeader','X-TEO-Diagnostic','expires','clip=','noise_est=']:assert ''.join(t.split()) in compact_audio,t
results=json.loads((root/'test-results.json').read_text());results.update(audio_pcm_gain_clip_wav=True,native_ota_policy=True,rsa_signature_tamper_all_fields=True,sha_size_interrupt_gates=True,rollback_api_contract=True,rollback_hardware_tested=False,ota_private_distribution_ready=False)
(root/'test-results.json').write_text(json.dumps(results,indent=2));print('PASS v1.1.1 audio + RSA/tamper + compatibility + interrupted transaction gates. Hardware/relay deployment NOT tested.')

# Exercise private relay route/auth policy without starting a server or using credentials.
import types,runpy,io
stub=types.ModuleType('relay');stub.Handler=type('Base',(),{});stub.DEVICE_KEYS=['test-device-capability'];sys.modules['relay']=stub
adapter=runpy.run_path(str(root.parent/'distribution/native_relay.py'))
assert adapter['compare']('1.10.0','1.9.0')>0
assert adapter['compare']('1.1.2-rc.10','1.1.2-rc.2')>0
assert adapter['allowed']('teo-xiaozhi-vn-v1.1.1','teo-xiaozhi-vn-1.1.1-app.bin')
for path in ['source.zip','../../source','teo-xiaozhi-vn-1.1.0-app.bin','manifest.json?secret=1']:assert not adapter['allowed']('teo-xiaozhi-vn-v1.1.1',path)
Handler=adapter['Handler'];h=object.__new__(Handler);h.headers={};h.path='/native/testing/manifest.json';errors=[];h.send_error=lambda code,*a:errors.append(code);h.do_GET();assert errors==[401]
h.headers={'X-TEO-OTA-Key':'test-device-capability'};h.path='/assets/../../secret';errors.clear();h.do_GET();assert errors==[404]
print('PASS private relay authentication, version selection policy and asset allowlist; no deployment performed')
