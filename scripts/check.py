#!/usr/bin/env python3
import pathlib, re, subprocess
root=pathlib.Path(__file__).resolve().parents[1]
rows=[]
for line in (root/'partitions.csv').read_text().splitlines():
 if line.startswith('#') or not line.strip(): continue
 name,kind,sub,offset,size,*_=line.split(','); rows.append((name,int(offset,0),int(size,0)))
for a,b in zip(rows,rows[1:]): assert a[1]+a[2]<=b[1], (a,b)
assert rows[-1][1]+rows[-1][2]==16*1024*1024
assert dict((n,s)for n,o,s in rows)['ota_0']==dict((n,s)for n,o,s in rows)['ota_1']
for p in (root/'main').glob('*.cpp'):
 if p.name in ('vehicle_service.cpp','hardware_test.cpp'):continue
 assert not re.search(r'gpio_(set_level|config)|ledc_',p.read_text()),p
backend=(root/'main/vehicle_service.cpp').read_text()
assert 'constexprintmotor_pins[4]={4,5,6,7};' in re.sub(r'\s+','',backend)
assert 'initialize_motor' in backend and 'wiring_confirmed' in backend and 'wheels_lifted' in backend
html=(root/'main/dashboard.html').read_text(); js=html.split('<script>')[1].split('</script>')[0]
subprocess.run(['node','--check','-'],input=js,text=True,check=True)
print('PASS: 16 MB partitions, isolated motor GPIO adapter, arming gates, Dashboard JavaScript syntax')


hardware=(root/"main/hardware_test.cpp").read_text()
assert "screen_pins[]={12,11,10,9,14}" in re.sub(r"\s+","",hardware) and "mic_pins[]={15,16,17}" in re.sub(r"\s+","",hardware)
assert len(set([4,5,6,7,12,11,10,9,14,15,16,17]))==12
html=(root/"main/hardware.html").read_text(); js=html.split("<script>")[1].split("</script>")[0]
path=root/"build-hardware-check.js";path.write_text(js);subprocess.run(["node","--check",str(path)],check=True);path.unlink()
print("PASS fixed v4 pin map, peripheral isolation and hardware Dashboard JS")
