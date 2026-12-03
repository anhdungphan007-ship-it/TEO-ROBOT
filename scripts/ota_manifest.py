"""Versioned canonical OTA authorization. Every install decision field is signed."""
FIELDS=('repository','release','version','channel','board','hardware','partition_sha256','size','sha256','url','deploy','flash_bytes','psram_bytes','project','min_bootloader')
def canonical(m):
 values=[]
 for k in FIELDS:
  v=m[k]
  if k in ('size','flash_bytes','psram_bytes'):
   assert type(v)is int and v>0
   v=str(v)
  elif k=='deploy':
   assert type(v)is bool
   v='true'if v else'false'
  assert isinstance(v,str)and v and not any(c in v for c in '|\r\n')
  values.append(v)
 return ('teo-ota-v2|'+'|'.join(values)).encode()
