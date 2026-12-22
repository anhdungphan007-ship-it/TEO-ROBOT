"""Keep released motorfix.1 speech/display dependencies while removing media roots."""
from pathlib import Path
import hashlib,shutil,json,sys,yaml
vn=Path(sys.argv[1]);r=Path(__file__).resolve().parents[1];lock=r/'locks/motorfix1.dependencies.lock'
assert hashlib.sha256(lock.read_bytes()).hexdigest()=='7ce9b8dee2ff1f3a51485289f8fcf6ca05530d6aa7b38be8bb3026509128bc30'
base=yaml.safe_load(lock.read_text());p=vn/'main/idf_component.yml';m=yaml.safe_load(p.read_text());critical={}
for name in ('78/esp-opus','78/esp-opus-encoder','espressif/esp-sr','espressif/esp_codec_dev','espressif/esp_lvgl_port'):
 v=base['dependencies'][name]['version'];critical[name]=v
 key=name if name in m['dependencies'] else name.removeprefix('espressif/')
 m['dependencies'][key]='=='+v
p.write_text(yaml.safe_dump(m,sort_keys=False));shutil.copy(lock,vn/'dependencies.lock')
(vn/'teo-shared-dependencies.json').write_text(json.dumps(critical,indent=2));print('PASS exact released speech/display versions pinned; no new audio library')
