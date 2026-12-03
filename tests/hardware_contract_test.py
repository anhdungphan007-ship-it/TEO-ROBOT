from pathlib import Path
import unittest,re,hashlib
r=Path(__file__).resolve().parents[1]
def compact(name):return re.sub(r'\s+','',(r/name).read_text())
class Contracts(unittest.TestCase):
 def test_profile(self):
  s=compact('main/vehicle_service.cpp');assert 'motor_pins[4]={4,5,6,7}'in s,'fixed motor pin map';assert 'load_data("vehicle_v3"'not in s,'legacy configuration must not restore';assert 'c.light_gpio={-1,-1}'in s,'legacy light conflict'
 def test_i2s_real_capture(self):
  s=compact('main/hardware_test.cpp');assert 'i2s_channel_read(rx,raw,sizeof(raw),&n,100)'in s,'bounded I2S read';assert 'I2S_STD_SLOT_BOTH'in s,'real channel diagnosis';assert 'record_capacity=16000*5'in s,'bounded WAV';assert 'memcpy(recording_data+record_samples,pcm'in s,'real PCM recording'
 def test_no_optional_output(self):
  s=compact('main/hardware_test.cpp');assert 'i2s_channel_write('not in s,'speaker stays disabled';assert 'servo_init('not in s,'servo stays disabled'
 def test_verified_tls(self):
  s=compact('main/xiaozhi_test.cpp');assert 'config.crt_bundle_attach=esp_crt_bundle_attach'in s,'verify CA';assert 'skip_cert_common_name_check=true'not in s,'no TLS bypass'
 def test_partition(self):
  assert hashlib.sha256((r/'partitions.csv').read_bytes()).hexdigest()=='a5754310114dcb0c2b46c3a988498d2cb45aca117161b5a1c6660289ec0fbc81','unchanged partition map'
if __name__=='__main__':unittest.main()
