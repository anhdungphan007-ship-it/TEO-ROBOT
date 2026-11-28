import importlib.util,pathlib,unittest,struct,binascii,json,threading,urllib.request,urllib.error
path=pathlib.Path(__file__).resolve().parents[1]/'scripts/asus_bridge.py'
spec=importlib.util.spec_from_file_location('bridge',path);bridge=importlib.util.module_from_spec(spec);spec.loader.exec_module(bridge)
class BridgeTest(unittest.TestCase):
 def test_partition_version_and_crc(self):
  data=bytearray(b'\xff'*(16*1024*1024));data[2]=2
  parts=[('nvs',1,2,0x9000,0x6000),('otadata',1,0,0xf000,0x2000),('ota_0',0,0x10,0x20000,0x600000),('ota_1',0,0x11,0x620000,0x600000),('robot_data',1,2,0xc20000,0x3e0000)]
  for i,(name,kind,sub,offset,size)in enumerate(parts):struct.pack_into('<HBBII16sI',data,0x8000+i*32,0x50aa,kind,sub,offset,size,name.encode(),0)
  for a,version in [(0x20000,b'0.2.1'),(0x620000,b'0.2.0')]:
   data[a]=0xe9;struct.pack_into('<I',data,a+32,0xabcd5432);data[a+48:a+80]=version.ljust(32,b'\0');data[a+80:a+112]=b'teo-robot-n16r8'.ljust(32,b'\0')
  struct.pack_into('<I',data,0xf000,2);struct.pack_into('<II',data,0xf000+24,2,binascii.crc32(struct.pack('<I',2),0xffffffff)&0xffffffff)
  d=bridge.decode_backup(data);self.assertEqual(d['active_slot'],1);self.assertEqual(d['boot_candidate']['version'],'0.2.0');self.assertEqual(d['boot_flash_mode'],'dio')
  data[0xf000+28]^=1;self.assertEqual(bridge.decode_backup(data)['active_slot'],0)
 def test_log_redaction(self):
  s=bridge.clean('ok\nDashboard admin token: secret\npassword secret\nTEO SETUP Wi-Fi: secret\nversion 0.3.0');self.assertNotIn('secret',s);self.assertIn('version',s)
 def test_safety_confirmation(self):
  for d in [{},{'motor_power_disconnected':True},{'wheels_lifted':True}]:
   with self.assertRaises(RuntimeError):bridge.require_power_confirmation(d)
  bridge.require_power_confirmation({'motor_power_disconnected':True,'wheels_lifted':True})
 def test_http_auth_and_origin(self):
  server=bridge.http.server.ThreadingHTTPServer(('127.0.0.1',0),bridge.Handler);thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
  url='http://127.0.0.1:'+str(server.server_port)
  try:
   with self.assertRaises(urllib.error.HTTPError)as error:urllib.request.urlopen(url+'/state')
   self.assertEqual(error.exception.code,403)
   req=urllib.request.Request(url+'/state',headers={'X-Bridge-Token':bridge.AUTH});self.assertEqual(urllib.request.urlopen(req).status,200)
   req=urllib.request.Request(url+'/action',data=b'{"action":"shell"}',headers={'X-Bridge-Token':bridge.AUTH,'Origin':url})
   with self.assertRaises(urllib.error.HTTPError)as error:urllib.request.urlopen(req)
   self.assertEqual(error.exception.code,400)
   req=urllib.request.Request(url+'/action',data=b'{"action":"inspect"}',headers={'X-Bridge-Token':bridge.AUTH,'Origin':'https://evil.invalid'})
   with self.assertRaises(urllib.error.HTTPError)as error:urllib.request.urlopen(req)
   self.assertEqual(error.exception.code,403)
  finally:server.shutdown();server.server_close()
if __name__=='__main__':unittest.main()
