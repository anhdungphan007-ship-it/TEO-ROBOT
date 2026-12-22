import hashlib,re
def body(s,signature):
 a=s.index(signature);start=s.index('{',a);state='code';depth=0;i=start
 while i<len(s):
  c=s[i];n=s[i+1]if i+1<len(s)else''
  if state=='line':
   if c=='\n':state='code'
  elif state=='comment':
   if c=='*'and n=='/':state='code';i+=1
  elif state in ('"',"'"):
   if c=='\\':i+=1
   elif c==state:state='code'
  elif c=='/'and n=='/':state='line';i+=1
  elif c=='/'and n=='*':state='comment';i+=1
  elif c in ('"',"'"):state=c
  elif c=='{':depth+=1
  elif c=='}':
   depth-=1
   if not depth:return s[a:i+1]
  i+=1
 raise AssertionError(signature)
def digest(s):
 # Ignore formatter-only comment wrapping while retaining every code/string token.
 out=[];i=0;state='code'
 while i<len(s):
  c=s[i];n=s[i+1]if i+1<len(s)else''
  if state=='line':
   if c=='\n':state='code'
  elif state=='comment':
   if c=='*'and n=='/':state='code';i+=1
  elif state in ('"',"'"):
   out.append(c)
   if c=='\\'and i+1<len(s):i+=1;out.append(s[i])
   elif c==state:state='code'
  elif c=='/'and n=='/':state='line';i+=1
  elif c=='/'and n=='*':state='comment';i+=1
  else:
   if c in ('"',"'"):state=c
   if not c.isspace():out.append(c)
  i+=1
 return hashlib.sha256(''.join(out).replace('TeoFull::MediaFailure','TeoFull::AudioFailure').encode()).hexdigest()
