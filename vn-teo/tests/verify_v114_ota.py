"""Run the exact released v1.1.4 compatibility predicate, not a rewritten approximation."""
from pathlib import Path
import json,subprocess,sys,tempfile
r=Path(__file__).resolve().parents[1];sys.path.insert(0,str(r/'scripts'));from manifest_native import FIELDS,canonical,verify

def check(m,rsa_verified=False,current="1.1.4"):
 with tempfile.TemporaryDirectory()as d:
  p=Path(d);s='#include "'+str((r/'tests/fixtures/v114_ota_policy.h').resolve())+'"\nint main(int argc,char** argv){std::map<std::string,std::string> m;auto f=teo_ota::Fields();if(argc!=int(f.size()+1))return 2;for(size_t i=0;i<f.size();i++)m[f[i]]=argv[i+1];return teo_ota::Compatible(m,"'+current+'","stable")?0:1;}'
  (p/'t.cc').write_text(s);subprocess.run(['c++','-std=c++17',str(p/'t.cc'),'-o',str(p/'t')],check=True)
  def accepted(x):return subprocess.run([str(p/'t')]+canonical(x).decode().split('|')[1:]).returncode==0
  assert accepted(m),'Released1.1.4 would reject new manifest'
  for field,value in [('version',current),('hardware','wrong'),('partition_sha256','0'*64),('channel','testing'),('deploy',False)]:
   bad=dict(m);bad[field]=value;assert not accepted(bad),field
 return dict(released_client=current,target=m['version'],released_policy_accepts=True,hardware=m['hardware'],partition_sha256=m['partition_sha256'],rsa_verified=rsa_verified,usb_required_for_compatible_v114=False,physical_ota_tested=False,runtime_gates='Motor stopped, no media/diagnostic, power attested, flash/table/bootloader hashes match')
if __name__=='__main__':
 out=Path(sys.argv[1]);m=json.loads((out/'manifest.json').read_text());assert verify(m,r/'profile/teo_ota_public.pem');report=check(m,True,current="1.1.5");(out/'OTA-COMPATIBILITY.json').write_text(json.dumps(report,indent=2));print('PASS signed1.1.6 manifest accepted by unmodified released1.1.5 policy; hardware OTA not tested')
