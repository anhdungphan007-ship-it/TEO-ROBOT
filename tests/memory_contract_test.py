"""Prevent returning the observed stale-connect state / internal TLS queue regression."""
from pathlib import Path
import re
r=Path(__file__).resolve().parents[1]
s=(r/'main/xiaozhi_test.cpp').read_text()
for needle in ['msg="Không tạo được task AI:', 'msg="Không tạo được task cấp phát:', 'msg="Thiếu PSRAM để sao chép bản ghi']:
 start=s.index(needle);tail=s[start:s.index('return false;',start)]
 assert 'message(msg)' in tail,needle
assert 'CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y' in (r/'sdkconfig.defaults').read_text()
q=(r/'main/speaker.cpp').read_text()
assert 'xQueueCreate(32' not in q
assert 'xQueueCreateStatic(32,sizeof(Packet),storage,control)' in q
assert 'heap_caps_malloc(32*sizeof(Packet),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)' in q
assert 'heap_caps_malloc(sizeof(StaticQueue_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)' in q
assert 'skip_cert_common_name_check=true' not in s
print('PASS static queue payload PSRAM/control internal, TLS PSRAM, truthful allocation errors and verified WSS')
