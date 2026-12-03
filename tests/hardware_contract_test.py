"""Contracts cover real hardware boundaries; CI is not a hardware test."""
from pathlib import Path
import unittest
r=Path(__file__).resolve().parents[1]
class Contracts(unittest.TestCase):
 def test_profile_does_not_restore_legacy_wiring(self):
  s=(r/'main/vehicle_service.cpp').read_text();self.assertIn('motor_pins[4] = {4,5,6,7}',s);self.assertIn('vehicle_v4',s);self.assertNotIn('load_data("vehicle_v3"',s);self.assertIn('c.light_gpio={-1,-1}',s)
 def test_mic_is_i2s_and_bounded(self):
  s=(r/'main/hardware_test.cpp').read_text();self.assertIn('i2s_channel_read(rx,raw,sizeof(raw),&n,100)',s);self.assertIn('I2S_STD_SLOT_LEFT',s);self.assertIn('record_capacity=16000*5',s);self.assertIn('memcpy(recording_data+record_samples,pcm',s);self.assertIn('audio/wav',s)
 def test_missing_devices_not_initialized(self):
  s=(r/'main/hardware_test.cpp').read_text();self.assertNotIn('i2s_channel_write',s);self.assertNotIn('servo',s);self.assertNotIn('ultrasonic',s)
 def test_ai_uses_real_recording_and_verified_tls(self):
  s=(r/'main/xiaozhi_test.cpp').read_text();self.assertIn('opus_encode(encoder,frame,960',s);self.assertIn('config.crt_bundle_attach=esp_crt_bundle_attach',s);self.assertNotIn('skip_cert_common_name_check=true',s);self.assertIn('WEBSOCKET_EVENT_DATA',s);self.assertIn('stt=value(o,"text")',s);self.assertIn('teo_ai_test',s)
 def test_partition_unchanged(self):
  import hashlib
  self.assertEqual(hashlib.sha256((r/'partitions.csv').read_bytes()).hexdigest(),'a5754310114dcb0c2b46c3a988498d2cb45aca117161b5a1c6660289ec0fbc81')
if __name__=='__main__':unittest.main()
