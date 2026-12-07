from pathlib import Path
import subprocess,sys,json,hashlib,struct
r=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1])
subprocess.run([sys.executable,str(r/'tests/verify_v113.py'),str(vn)],check=True)
subprocess.run(['c++','-std=c++17','-Wall','-Wextra',str(r/'tests/full_policy_test.cpp'),'-o','/tmp/teo-full-test'],check=True)
subprocess.run(['/tmp/teo-full-test'],check=True)
a=(vn/'main/teo_assets.bin').read_bytes();assert len(a)==322459 and hashlib.sha256(a).hexdigest()=='45e97ec886ceedde7666dd1c266f5417feef63083c7273852f02592253e84e2d'
n,checksum,size=struct.unpack_from('<III',a);assert size==len(a)-12 and sum(a[12:])&65535==checksum
for i in range(n):
 name,length,offset,w,h=struct.unpack_from('<32sIIHH',a,12+i*44);start=12+n*44+offset
 assert start+length+2<=len(a) and a[start:start+2]==b'ZZ',name
app=(vn/'main/application.cc').read_text();audio=(vn/'main/audio/audio_service.cc').read_text();mcp=(vn/'main/mcp_server.cc').read_text();assets=(vn/'main/assets.cc').read_text()
assert 'audio_service_.PushMediaPcm(packet.payload,packet.sample_rate)' in app
assert 'teo_media_resampler_.Process' in audio and 'TeoFull::MediaWritten' in audio
assert 'TeoFull::Request("url",url)' in mcp and 'const bool teo_movement = false;' in mcp
assert 'Assets::GetInstance().Apply();' in app
assert 'mmap_root_=teo_assets_start' in assets and 'return false; // App-only' in assets
p=(r/'profile/partitions.csv').read_text();assert '0x600000' in p and 'assets' not in p and '0xa20000' not in p.lower()
report=json.loads((r/'test-results.json').read_text());report.update(embedded_assets_parser_bounds_tested=True,ota_6mb_required=True,button_servo_range_host_tested=True,hls_ts_demux_host_tested=True,unified_pcm_transport=True,media_actual_pcm_counter=True,aec_enabled=False,vietnamese_offline_wakeword=False,hardware_tested=False)
(r/'test-results.json').write_text(json.dumps(report,indent=2));print('PASS v1.1.4 software contracts. AEC/Vietnamese offline wakeword NOT implemented; hardware NOT tested.')
