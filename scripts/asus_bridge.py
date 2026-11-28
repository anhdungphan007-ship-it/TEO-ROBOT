#!/usr/bin/env python3
"""Local-only ASUS build/probe bridge. No arbitrary commands, no external bind."""
import base64, binascii, hashlib, http.server, json, os, pathlib, re, secrets, shutil, struct, subprocess, sys, threading, time, urllib.parse, webbrowser
ROOT=pathlib.Path(__file__).resolve().parents[1]
def choose_work_dir():
    # Preserve an existing project first; do not assume this PC has drive F:.
    drives=[pathlib.Path(d) for d in ['F:\\','D:\\','C:\\']]
    for drive in drives:
        folder=drive/'APK-Build'/'TEO-ROBOT'
        if folder.is_dir():return folder
    for drive in drives:
        if drive.is_dir():return drive/'APK-Build'/'TEO-ROBOT'
    return pathlib.Path.home()/'TEO-Build'/'TEO-ROBOT'
WORK=choose_work_dir()
AUTH=secrets.token_hex(32)
STATE={'busy':False,'action':'idle','log':[],'inspection':None,'backup':None,'build':None,'serial':None}
LOCK=threading.Lock()
SERVER=None

def clean(text):
    lines=[]
    for line in text.splitlines():
        if re.search(r'token|password|mật khẩu|TEO SETUP Wi-Fi|Authorization:',line,re.I):line='[Đã ẩn dòng có thông tin xác thực]'
        lines.append(line)
    return '\n'.join(lines)

def log(message):
    with LOCK:
        STATE['log']=(STATE['log']+clean(str(message)).splitlines())[-220:]

def existing_idf():
    candidates=[]
    if os.environ.get('IDF_PATH'):candidates.append(pathlib.Path(os.environ['IDF_PATH']))
    bases=[WORK,WORK.parent/'ESP32-Build',WORK.parent/'Espressif',
           pathlib.Path(r'F:\Espressif'),pathlib.Path(r'D:\Espressif'),pathlib.Path(r'C:\Espressif'),
           pathlib.Path.home()/'esp',pathlib.Path.home()/'Espressif']
    if os.environ.get('LOCALAPPDATA'):bases.append(pathlib.Path(os.environ['LOCALAPPDATA'])/'Espressif')
    for base in bases:
        candidates += [base,base/'esp-idf',base/'frameworks'/'esp-idf-v5.4.2',base/'frameworks'/'esp-idf-v5.4.1',base/'frameworks'/'esp-idf-v5.5.1']
        if base.exists():
            candidates += [p.parent for p in base.glob('*/export.bat')]
            candidates += [p.parent for p in base.glob('frameworks/*/export.bat')]
            candidates += [p.parent for p in base.glob('*/esp-idf/export.bat')]
    for p in candidates:
        if (p/'export.bat').is_file() and (p/'tools/idf.py').is_file():return p.resolve()
    return None

ENV_CACHE=None

def idf_env():
    global ENV_CACHE
    if ENV_CACHE:return ENV_CACHE
    idf=existing_idf()
    if not idf:raise RuntimeError('Chưa tìm thấy ESP-IDF hiện có. Chưa tự cài hoặc đổi môi trường EMR.')
    # Export only inside a child process; never set global PATH/JDK/Flutter/SDK.
    script=WORK/'bridge-export.cmd';WORK.mkdir(parents=True,exist_ok=True)
    script.write_text('@echo off\r\ncall "'+str(idf/'export.bat')+'" >nul\r\nif errorlevel 1 exit /b 1\r\npython -c "import os,json; print(json.dumps(dict(os.environ)))"\r\n',encoding='utf-8')
    p=subprocess.run(['cmd','/d','/c',str(script)],capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=120)
    if p.returncode:raise RuntimeError('Không export được ESP-IDF hiện có. Không thay đổi cài đặt toàn máy.')
    # Environment may contain secrets: never log, return or save this dictionary.
    env=json.loads(p.stdout.strip().splitlines()[-1]);ENV_CACHE=(idf,env);return ENV_CACHE

def idf_command(args,cwd=ROOT,timeout=120):
    idf,env=idf_env()
    python=shutil.which('python',path=env.get('PATH'))
    if not python:raise RuntimeError('Không tìm thấy Python trong ESP-IDF đã export')
    argv=[python,*map(str,args)]
    p=subprocess.Popen(argv,cwd=str(cwd),env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,encoding='utf-8',errors='replace')
    log('> python '+' '.join(map(str,args)))
    lines=[]
    def collect():
        for line in p.stdout:lines.append(line);log(line)
    reader=threading.Thread(target=collect,daemon=True);reader.start()
    try:p.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        subprocess.run(['taskkill','/PID',str(p.pid),'/T','/F'],capture_output=True);raise RuntimeError('ESP-IDF/esptool quá thời gian; đã dừng tiến trình con')
    reader.join(3)
    if p.returncode:raise RuntimeError('ESP-IDF/esptool lỗi '+str(p.returncode))
    return ''.join(lines)

def ports():
    try:
        result=idf_command(['-c','import json;from serial.tools import list_ports;print(json.dumps([dict(port=p.device,description=p.description,vid=p.vid,pid=p.pid)for p in list_ports.comports()]))'])
        return json.loads(result.strip().splitlines()[-1])
    except Exception as e:log(e);return []

def local_source_changes():
    baseline=json.loads((ROOT/'scripts/asus_baseline.json').read_text(encoding='utf-8'))
    changed=[]
    for name,expected in baseline['files'].items():
        p=WORK/name
        if not p.is_file():continue
        raw=p.read_bytes();actual=hashlib.sha1(b'blob '+str(len(raw)).encode()+b'\0'+raw).hexdigest()
        # Normalize Windows line endings for comparison, but never overwrite originals.
        normal=raw.replace(b'\r\n',b'\n');normalized=hashlib.sha1(b'blob '+str(len(normal)).encode()+b'\0'+normal).hexdigest()
        if expected not in [actual,normalized]:changed.append({'file':name,'local_sha':actual,'baseline_sha':expected})
    return changed

def inspect():
    idf=existing_idf()
    local=[]
    for file in ['CMakeLists.txt','sdkconfig','sdkconfig.defaults','AGENTS.md']:
        p=WORK/file
        if p.is_file():local.append({'file':file,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()})
    info={'root':str(WORK),'idf':str(idf)if idf else None,'ports':ports(),'source_files':local,'local_source_changes':local_source_changes(),'host':os.environ.get('COMPUTERNAME','unknown'),'firmware_runtime_version':'Chưa đọc từ thiết bị','source_version':'0.3.0-diag1 candidate'}
    with LOCK:STATE['inspection']=info
    log('Đã kiểm tra môi trường; chưa sửa Flash/NVS hoặc chạy motor.')

def decode_backup(data):
    parts=[]
    for offset in range(0x8000,0x8c00,32):
        magic,kind,sub,addr,size,name,flags=struct.unpack_from('<HBBII16sI',data,offset)
        if magic!=0x50aa:break
        parts.append(dict(type=kind,subtype=sub,offset=addr,size=size,name=name.split(b'\0')[0].decode('ascii','replace')))
    apps=[p for p in parts if p['type']==0 and 0x10<=p['subtype']<=0x1f]
    for p in apps:
        a=p['offset'];p['valid_header']=data[a]==0xe9
        if p['valid_header'] and struct.unpack_from('<I',data,a+32)[0]==0xabcd5432:
            p['version']=data[a+48:a+80].split(b'\0')[0].decode('ascii','replace')
            p['project']=data[a+80:a+112].split(b'\0')[0].decode('ascii','replace')
    meta=next((p for p in parts if p['type']==1 and p['subtype']==0),None)
    valid=[]
    if meta:
        for a in [meta['offset'],meta['offset']+4096]:
            seq,=struct.unpack_from('<I',data,a);state,crc=struct.unpack_from('<II',data,a+24)
            if seq not in [0,0xffffffff] and crc==(binascii.crc32(data[a:a+4],0xffffffff)&0xffffffff) and state not in [3,4]:valid.append(seq)
    active=((max(valid)-1)%len(apps))if valid and apps else 0
    selected=next((p for p in apps if p['subtype']==0x10+active),None)
    return {'partitions':parts,'apps':apps,'boot_candidate':selected,'active_slot':active,'boot_flash_mode':{0:'qio',1:'qout',2:'dio',3:'dout'}.get(data[2],'unknown')}

def check_port(data):
    port=data.get('port','')
    if not re.fullmatch(r'COM[1-9][0-9]*',port) or port not in [p['port']for p in ports()]:raise RuntimeError('Chọn đúng cổng COM đang được liệt kê; không tự giả định COM9')
    return port

def esptool(port,args,timeout=120):return idf_command(['-m','esptool','--chip','esp32s3','--port',port,'--baud','460800',*args],timeout=timeout)

def require_power_confirmation(data):
    if data.get('motor_power_disconnected') is not True or data.get('wheels_lifted') is not True:raise RuntimeError('Cần người dùng xác nhận ngắt pin motor/đèn và kê bánh trước thao tác USB')

def backup(data):
    require_power_confirmation(data);port=check_port(data)
    chip=esptool(port,['chip_id']);flash=esptool(port,['flash_id'])
    if 'ESP32-S3' not in chip or not re.search(r'Detected flash size:\s*16\s*MB',flash,re.I):raise RuntimeError('Không xác nhận được ESP32-S3 Flash16MB; dừng')
    mac=re.search(r'MAC:\s*([0-9a-f:]+)',chip,re.I)
    if not mac:raise RuntimeError('Không đọc được MAC để ràng buộc đúng thiết bị')
    folder=WORK/'backups'/time.strftime('%Y%m%d-%H%M%S');folder.mkdir(parents=True,exist_ok=True)
    file=folder/'flash-16mb.bin';esptool(port,['read_flash','0','0x1000000',str(file)],timeout=600)
    raw=file.read_bytes()
    if len(raw)!=16*1024*1024:raise RuntimeError('Backup không đủ 16 MB')
    metadata=decode_backup(raw);metadata.update(path=str(file),sha256=hashlib.sha256(raw).hexdigest(),port=port,mac=mac.group(1).lower())
    (folder/'metadata.json').write_text(json.dumps(metadata,ensure_ascii=False,indent=2),encoding='utf-8')
    with LOCK:STATE['backup']=metadata
    log('Đã sao lưu Flash nguyên vẹn tại ASUS; file có cấu hình riêng nên không upload GitHub.')
    log('Firmware theo phân vùng boot: '+json.dumps(metadata['boot_candidate'],ensure_ascii=False))

def stage_source():
    h=hashlib.sha256()
    files=[ROOT/'CMakeLists.txt',ROOT/'sdkconfig.defaults',ROOT/'partitions.csv']
    for d in ['main','components']:
        files.extend(p for p in (ROOT/d).rglob('*') if p.is_file())
    for p in sorted(files):h.update(str(p.relative_to(ROOT)).encode());h.update(p.read_bytes())
    digest=h.hexdigest()[:12]
    stage=WORK/('v030-staging-'+digest)
    if not stage.exists():shutil.copytree(ROOT,stage,ignore=shutil.ignore_patterns('.git','build','dist','__pycache__','backups','v030-staging-*'))
    return stage

def build():
    with LOCK:backup_info=STATE['backup']
    if not backup_info:raise RuntimeError('Sao lưu/nhận diện firmware trước khi tạo bản build dùng cho thiết bị này')
    active=backup_info['boot_candidate'] or {}
    if active.get('project')!='teo-robot-n16r8':raise RuntimeError('Firmware hiện tại không được nhận diện là TEO-ROBOT. Không thay firmware AI khác trước khi kiểm tra nguồn của nó.')
    changed=[d for d in local_source_changes() if d['file']!='sdkconfig.defaults']
    local_cmake=WORK/'CMakeLists.txt'
    if local_cmake.is_file():
        norm=lambda t:re.sub(r'set\(PROJECT_VER\s+"[^"]+"\)', '',t).replace('\r\n','\n').strip()
        if norm(local_cmake.read_text(encoding='utf-8'))==norm((ROOT/'CMakeLists.txt').read_text(encoding='utf-8')):
            changed=[d for d in changed if d['file']!='CMakeLists.txt']
    if changed:raise RuntimeError('Nguồn local khác baseline GitHub; cần review các sửa lỗi trước khi build: '+', '.join(d['file']for d in changed))
    idf,env=idf_env();stage=stage_source()
    if (WORK/'sdkconfig').is_file():shutil.copy2(WORK/'sdkconfig',stage/'sdkconfig')
    config=stage/'sdkconfig'
    defaults=WORK/'sdkconfig.defaults' if (WORK/'sdkconfig.defaults').is_file() else stage/'sdkconfig.defaults'
    text=config.read_text(encoding='utf-8')if config.exists()else defaults.read_text(encoding='utf-8')
    # Preserve the physically observed bootloader flash mode; do not replace bootloader.
    mode=backup_info['boot_flash_mode']
    if mode not in ['qio','dio']:raise RuntimeError('Flash mode chưa hỗ trợ an toàn; cần kiểm tra trước')
    text=re.sub(r'^CONFIG_ESPTOOLPY_FLASHMODE_\w+=y\s*$','',text,flags=re.M)
    text+='\nCONFIG_ESPTOOLPY_FLASHMODE_'+mode.upper()+'=y\nCONFIG_ESPTOOLPY_FLASHSIZE_16MB=y\n'
    config.write_text(text,encoding='utf-8')
    env['IDF_CCACHE_ENABLE']='1'
    env.setdefault('CCACHE_DIR',str(WORK/'ccache'))
    idf_command([idf/'tools/idf.py','-D','IDF_TARGET=esp32s3','build'],cwd=stage,timeout=1500)
    app=stage/'build/teo-robot-n16r8.bin';raw=app.read_bytes()
    if raw[0]!=0xe9 or struct.unpack_from('<H',raw,12)[0]!=9 or raw[48:80].split(b'\0')[0]!=b'0.3.0-diag1':raise RuntimeError('Binary không đúng S3 v0.3.0-diag1')
    if len(raw)>0x600000:raise RuntimeError('App vượt OTA slot')
    idf_command(['-m','esptool','--chip','esp32s3','image_info',str(app)])
    idf_command([idf/'tools/idf.py','size'],cwd=stage)
    result={'stage':str(stage),'app':str(app),'size':len(raw),'sha256':hashlib.sha256(raw).hexdigest(),'compiled':True,'flashed':False,'hardware_tested':False,'signed_ota_manifest':False}
    (stage/'BUILD-REPORT-local.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
    with LOCK:STATE['build']=result
    log('Build cục bộ đã qua; chưa nạp và chưa ký OTA. Không dùng GitHub-hosted runner.')

def flash(data):
    require_power_confirmation(data)
    with LOCK:b=STATE['build'];old=STATE['backup']
    if not b or not old:raise RuntimeError('Cần backup và build thành công trước')
    port=check_port(data);chip=esptool(port,['chip_id'])
    mac=re.search(r'MAC:\s*([0-9a-f:]+)',chip,re.I)
    if not mac or mac.group(1).lower()!=old['mac']:raise RuntimeError('Thiết bị không khớp bản backup')
    raw=pathlib.Path(b['app']).read_bytes()
    if hashlib.sha256(raw).hexdigest()!=b['sha256']:raise RuntimeError('SHA256 binary đã thay đổi sau build')
    expected={'nvs':(0x9000,0x6000),'otadata':(0xf000,0x2000),'ota_0':(0x20000,0x600000),'ota_1':(0x620000,0x600000),'robot_data':(0xc20000,0x3e0000)}
    actual={p['name']:(p['offset'],p['size'])for p in old['partitions']}
    if any(actual.get(k)!=v for k,v in expected.items()):raise RuntimeError('Sơ đồ phân vùng thiết bị không tương thích; không ghi Flash')
    slot=1-old['active_slot'];name='ota_'+str(slot);offset=expected[name][0]
    # Write application only to inactive slot. Do not erase bootloader, NVS or maps.
    esptool(port,['write_flash',hex(offset),b['app']],timeout=300)
    esptool(port,['verify_flash',hex(offset),b['app']],timeout=180)
    idf,_=idf_env();idf_command([idf/'components/app_update/otatool.py','--port',port,'switch_ota_partition','--slot',str(slot)],timeout=180)
    b['flashed']=True;b['slot']=slot
    log('Đã ghi/verify app và chọn OTA slot '+str(slot)+'. Chưa kết luận đã khởi động thành công; cần Serial.')

def monitor(data):
    port=check_port(data)
    code="import serial,time; s=serial.Serial("+repr(port)+",115200,timeout=.2); end=time.monotonic()+12; "
    code+="\nwhile time.monotonic()<end:\n line=s.readline();\n if line: print(line.decode('utf-8','replace').rstrip(),flush=True)\ns.close()"
    output=idf_command(['-c',code],timeout=20)
    with LOCK:STATE['serial']=clean(output)
    log('Chỉ xác nhận IP/phiên bản từ Serial thực tế; không tự nhận kiểm thử motor hoặc Xiaozhi đã qua.')

def work(action,data):
    try:
        {'inspect':inspect,'backup':lambda:backup(data),'build':build,'flash':lambda:flash(data),'monitor':lambda:monitor(data)}[action]()
        log('Hoàn tất: '+action)
    except Exception as e:log('DỪNG: '+str(e))
    finally:
        with LOCK:STATE['busy']=False

HTML='''<!doctype html><html lang="vi"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>Tèo ASUS Local Build</title><style>body{max-width:850px;margin:auto;padding:24px;background:#102333;color:#edf6ff;font:16px system-ui}button,input,select{font:inherit;padding:12px;margin:5px}pre{white-space:pre-wrap;overflow-wrap:anywhere;background:#081521;padding:16px}label{display:block;margin:12px 0}.danger{background:#b33;color:white}small{color:#9ac4df}</style><h1>TÈO · Build trên ASUS</h1><p>Chỉ chạy trên 127.0.0.1. Không sửa môi trường EMR/Voice Trigger. Không có chức năng chạy lệnh tùy ý.</p><button onclick="run('inspect')">1. Kiểm tra môi trường và COM</button><label>Cổng ESP32 <select id="port"><option>COM9</option></select></label><label><input id="power" type="checkbox">Tôi đã ngắt pin cấp cho motor và đèn</label><label><input id="wheels" type="checkbox">Bánh xe đã kê khỏi sàn</label><button onclick="run('backup')">2. Nhận diện chip và sao lưu 16 MB</button><button onclick="run('build')">3. Build ESP32-S3 tại ổ F:</button><button class="danger" onclick="run('flash')">4. Nạp app vào slot còn lại, giữ NVS</button><button onclick="run('monitor')">5. Đọc Serial 12 giây</button><p>Không tự chạy motor sau khi nạp. Đèn mặc định khóa. Chỉ phát hành sau kiểm thử thực tế.</p><div id="status"></div><pre id="info"></pre><pre id="log"></pre><script>const secret=location.hash.slice(1);history.replaceState(null,'',location.pathname);let busy=false,portLoaded=false;async function req(path,data){let r=await fetch(path,{method:data?'POST':'GET',headers:{'X-Bridge-Token':secret,'Content-Type':'application/json'},body:data?JSON.stringify(data):undefined});if(!r.ok)throw Error(await r.text());return r.json();}async function run(action){try{await req('/action',{action,port:document.querySelector('#port').value,motor_power_disconnected:document.querySelector('#power').checked,wheels_lifted:document.querySelector('#wheels').checked});}catch(e){alert(e.message);}}async function poll(){try{let s=await req('/state');document.querySelector('#status').textContent=s.busy?'Đang chạy: '+s.action:'Sẵn sàng';document.querySelector('#log').textContent=s.log.join('\\n');document.querySelector('#info').textContent=JSON.stringify({inspection:s.inspection,backup:s.backup,build:s.build},null,2);if(s.inspection&&!portLoaded){let select=document.querySelector('#port');select.replaceChildren();for(let p of s.inspection.ports){let o=document.createElement('option');o.value=p.port;o.textContent=p.port+' '+p.description;select.append(o);}portLoaded=true;}}catch(e){document.querySelector('#status').textContent=e.message;}}setInterval(poll,1200);poll();</script></html>'''

class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self,*args):pass
    def valid_host(self):return self.headers.get('Host')=='127.0.0.1:'+str(self.server.server_port)
    def authorized(self):return self.valid_host() and secrets.compare_digest(self.headers.get('X-Bridge-Token','').encode('utf-8'),AUTH.encode())
    def send(self,status,data,kind='application/json'):
        raw=data.encode('utf-8');self.send_response(status);self.send_header('Content-Type',kind);self.send_header('Content-Length',str(len(raw)));self.send_header('Cache-Control','no-store');self.send_header('X-Frame-Options','DENY');self.send_header('Content-Security-Policy',"default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; frame-ancestors 'none'");self.end_headers();self.wfile.write(raw)
    def do_GET(self):
        if not self.valid_host():return self.send(403,'Host denied','text/plain')
        if self.path=='/':return self.send(200,HTML,'text/html; charset=utf-8')
        if not self.authorized():return self.send(403,'Unauthorized','text/plain')
        if self.path!='/state':return self.send(404,'Not found','text/plain')
        with LOCK:state=json.dumps(STATE,ensure_ascii=False)
        return self.send(200,state)
    def do_POST(self):
        origin=self.headers.get('Origin')
        if not self.authorized() or origin!='http://127.0.0.1:'+str(self.server.server_port):return self.send(403,'Unauthorized origin','text/plain')
        try:
            n=int(self.headers.get('Content-Length','0'))
            if self.path!='/action' or n<1 or n>4096:raise ValueError('Invalid request')
            data=json.loads(self.rfile.read(n));action=data.get('action')
            if action not in ['inspect','backup','build','flash','monitor']:raise ValueError('Action not allowed')
            with LOCK:
                if STATE['busy']:return self.send(409,'Another action is running','text/plain')
                STATE['busy']=True;STATE['action']=action
            threading.Thread(target=work,args=(action,data),daemon=True).start();return self.send(202,'{"accepted":true}')
        except Exception as e:return self.send(400,str(e),'text/plain')

def main():
    global SERVER
    if os.name!='nt':raise SystemExit('Chỉ chạy helper này trên ASUS Windows. Host tests không phải build firmware.')
    SERVER=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
    url='http://127.0.0.1:'+str(SERVER.server_port)+'/#'+AUTH
    print('Tèo ASUS helper đã mở trên Chrome. Đóng cửa sổ này để dừng. Không chia sẻ URL có mã phiên.')
    webbrowser.open(url);SERVER.serve_forever()
if __name__=='__main__':main()
