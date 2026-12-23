"""Measured ELF section sizes; runtime heap figures intentionally require the device."""
from pathlib import Path
import io,json,os,struct,urllib.request,zipfile,hashlib
BASE='7862a440b55951b8343af947de3edf6d0620bcf3'
def sections(blob):
 assert len(blob)>=52 and blob[:6]==b'\x7fELF\x01\x01','Expected little-endian ELF32'
 offset=struct.unpack_from('<I',blob,32)[0];stride,count,names=struct.unpack_from('<HHH',blob,46)
 assert stride==40 and 0<count<4096 and names<count and offset+stride*count<=len(blob)
 headers=[struct.unpack_from('<IIIIIIIIII',blob,offset+i*stride)for i in range(count)]
 n=headers[names];assert n[4]+n[5]<=len(blob);table=blob[n[4]:n[4]+n[5]]
 out={}
 for row in headers:
  assert row[0]<len(table);name=table[row[0]:].split(b'\0',1)[0].decode();
  if name and row[2]&2:out[name]={'bytes':row[5],'address':hex(row[3])}
 return out

def totals(s):
 dram=sum(x['bytes']for k,x in s.items()if k.startswith('.dram')or k=='.noinit')
 iram=sum(x['bytes']for k,x in s.items()if k.startswith('.iram'))
 psram=sum(x['bytes']for k,x in s.items()if k.startswith('.ext_ram'))
 assert dram>0 and iram>0
 return {'dram_static_bytes':dram,'iram_static_bytes':iram,'psram_static_bytes':psram}

def create(out,elf,baseline_release,version):
 assert baseline_release['target_commitish']==BASE
 asset=next(x for x in baseline_release['assets']if x['name']=='teo-xiaozhi-vn-2.0.1-debug-elf.zip')
 req=urllib.request.Request(asset['browser_download_url'],headers={'User-Agent':'TEO-memory-comparison'})
 with urllib.request.urlopen(req,timeout=90)as f:packed=f.read(64*1024*1024+1)
 assert len(packed)<=64*1024*1024
 if asset.get('digest'):assert 'sha256:'+hashlib.sha256(packed).hexdigest()==asset['digest']
 with zipfile.ZipFile(io.BytesIO(packed))as z:
  item=next(x for x in z.infolist()if x.filename.endswith('xiaozhi_vn.elf'));assert item.file_size<=128*1024*1024
  before=sections(z.read(item))
 after=sections(elf.read_bytes());a=totals(before);b=totals(after)
 report={'baseline_commit':BASE,'baseline_version':'2.0.1','target_version':version,'method':'Actual released ELF and newly linked ELF SHF_ALLOC section sizes; not runtime heap','before':a,'after':b,'delta':{k:b[k]-a[k]for k in a},'sections_before':before,'sections_after':after,'runtime_internal_free_before':None,'runtime_internal_free_after':None,'runtime_psram_free_before':None,'runtime_psram_free_after':None,'runtime_measurement':'Not measured on the robot. Use TEO_RAM_STATUS/TEO_TASK_STATUS under identical network/AI load.','source_budget_changes':{'new_persistent_tasks':0,'on_demand_http_task':1,'runtime_heap_not_measured':True},'hardware_tested':False}
 (out/'MEMORY-COMPARISON.json').write_text(json.dumps(report,indent=2))
 rows='\n'.join('| '+k+' | '+str(a[k])+' | '+str(b[k])+' | '+str(b[k]-a[k])+' |'for k in a)
 (out/'RAM-BEFORE-AFTER.md').write_text('# Bộ nhớ v2.0.1 → v2.0.2\n\nĐo section ELF thật của bản nền và bản mới, đơn vị byte. Không đồng nghĩa heap trống lúc hội thoại.\n\n| Chỉ số tĩnh | Trước | Sau | Chênh lệch |\n|---|---:|---:|---:|\n'+rows+'\n\nRAM/PSRAM runtime trước/sau: **chưa đo trên robot**. Dùng TEO_RAM_STATUS, TEO_TASK_STATUS cùng điều kiện Wi-Fi/AI, ghi lúc khởi động, sau10phút và30phút hội thoại. Theo dõi free/min/largest, stack_min và lỗi AFE.\n\nMột task HTTP chỉ khi bật Wi-Fi điều khiển. Chi phí thực toàn hệ thống cần phép đo thiết bị.\n')
 return report

