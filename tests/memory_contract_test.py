"""Prevent returning the observed stale-connect state / internal TLS queue regression."""
from pathlib import Path
import re
r=Path(__file__).resolve().parents[1]
s=(r/'main/xiaozhi_test.cpp').read_text()
for needle in ['msg="Task AI chưa sẵn sàng:', 'msg="Không tạo được task cấp phát:', 'msg="Thiếu PSRAM để sao chép bản ghi']:
 start=s.index(needle);tail=s[start:s.index('return false;',start)]
 assert 'message(msg)' in tail,needle
assert 'CONFIG_MBEDTLS_DEFAULT_MEM_ALLOC=y' in (r/'sdkconfig.defaults').read_text()
q=(r/'main/speaker.cpp').read_text()
assert 'xQueueCreate(32,sizeof(Packet*))' in q
assert 'xQueueCreateStatic' not in q
assert 'MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT' in q
assert 'heap_caps_free(packet)' in q
assert 'skip_cert_common_name_check=true' not in s
print('PASS internal pointer queue/PSRAM packets outside queue copy, TLS default/fallback, truthful allocation errors and verified WSS')

m=(r/'main/main.cpp').read_text()
assert m.index('xiaozhi_reserve_stack();')<m.index('network_start();')
assert 'xTaskCreate(worker,' not in s
assert 'xTaskCreateStatic(worker,' in s and 'xTaskNotifyGive(ai_task)' in s
session=s[s.index('void run_session()'):s.index('void worker(void*)')]
assert 'vTaskDelete' not in session, 'persistent AI worker must not delete its own stack/control'
assert 'MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT' in s
print('PASS early internal stack reservation, persistent notified task, no per-turn 32KB allocation')
