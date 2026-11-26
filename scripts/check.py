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
 assert not re.search(r'gpio_(set_level|config)|ledc_',p.read_text()),p
html=(root/'main/dashboard.html').read_text(); js=html.split('<script>')[1].split('</script>')[0]
subprocess.run(['node','--check','-'],input=js,text=True,check=True)
print('PASS: 16 MB partition bounds, equal OTA slots, no motor GPIO, Dashboard JavaScript syntax')
