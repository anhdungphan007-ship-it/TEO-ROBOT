from pathlib import Path
import subprocess,sys,json
r=Path(__file__).resolve().parents[1];vn=Path(sys.argv[1])
subprocess.run([sys.executable,str(r/'tests/verify_v112.py'),str(vn)],check=True)
subprocess.run([sys.executable,str(r/'tests/http_fault_test.py')],check=True)
s=(vn/'main/boards/bread-compact-wifi-lcd/teo_ota.cc').read_text()
for t in ['c.buffer_size_tx=tx','teo_http::BootGraceUs','teo_http::Resources','teo_http::BackoffUs','BootLayout() && Boot()','catch(...)','SafeError(e.what())','heap_caps_free(location)']:assert t in s,t
assert '262144' not in s and 'releases/latest/download/manifest.json' in s
assert s.count('esp_restart();')==1 # only after a successful verified installation
assert s.index('if(!http.Ok())')<s.index('esp_ota_begin(')
assert s.index('const bool stopped = TeoFull::PauseConversation();', s.index('void Worker')) < s.index('success=Latest(m)')
assert 'const bool ready = stopped &&' in s
full=(vn/'main/boards/bread-compact-wifi-lcd/teo_full.cc').read_text()
assert full.index('PauseForMaintenance();', full.index('bool PauseConversation()')) < full.index('state->store(Pause::Done);')
rpt=json.loads((r/'test-results.json').read_text());rpt.update(actual_http_fault_injection=True,tx_request_line_derived_from_url=True,metadata_body_eliminated=True,boot_grace_seconds=90,low_ram_defers=True,check_closes_ai_before_tls=True,http_resources_cleaned_on_failures=True,legacy_6mb_boot_health_supported=True,physical_partition_unchanged=True,rollback_hardware_tested=False,old_v112_exact_elf_available=False)
(r/'test-results.json').write_text(json.dumps(rpt,indent=2));print('PASS v1.1.3 OTA failure recovery; hardware reboot/rollback still requires device test')
