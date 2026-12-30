# Sonda falsa: habla el protocolo de GDB y ejecuta el chip simulado en cada "continue"
import socket,struct,subprocess,os,sys,random
from comun import SIM, SAL
S=SAL+'/'
port,fli,tag=int(sys.argv[1]),sys.argv[2],sys.argv[3]
flash=bytearray(open(fli,'rb').read()); ram=bytearray(random.randbytes(8192)); regs=[0]*17; conts=0
xml='<?xml version="1.0"?><!DOCTYPE target SYSTEM "gdb-target.dtd"><target><architecture>arm</architecture><feature name="org.gnu.gdb.arm.m-profile">'+''.join(f'<reg name="{n}" bitsize="32"/>' for n in ['r%d'%i for i in range(13)]+['sp','lr','pc','xpsr'])+'</feature></target>'
def mem(a):
    if 0x20000000<=a<0x20002000: return ram,a-0x20000000
    if 0x08000000<=a<0x08010000: return flash,a-0x08000000
    return None,0
def cont():
    global ram,flash,conts; conts+=1
    assert regs[15]==0x20000000 and regs[13]==0x20002000,[hex(x) for x in regs]
    open(S+tag+'.r','wb').write(ram); open(S+tag+'.fl','wb').write(flash)
    os.path.exists(S+tag+'ram.bin') and os.remove(S+tag+'ram.bin'); x=subprocess.run([SIM,S+tag+'.r','20000000',S+tag,'99999999:f'],env={**os.environ,'FLASH':S+tag+'.fl','NOR':S+tag+'.nor'},capture_output=True,text=True); assert 'ALTO' not in x.stdout and 'errores 0' in x.stdout,x.stdout
    ram=bytearray(open(S+tag+'ram.bin','rb').read()); flash=bytearray(open(S+tag+'.fl','rb').read())
def h(p):
    c=p[:1]
    if p.startswith(b'qSupported'): return b'PacketSize=400;qXfer:features:read+'
    if p.startswith(b'qXfer:features:read:target.xml:'):
        o,l=[int(x,16) for x in p.split(b':')[-1].split(b',')]; d=xml.encode()[o:o+l]; return (b'm' if o+l<len(xml) else b'l')+d
    if p.startswith(b'qRcmd') or p in(b'!',) or c in b'HDT': return b'OK'
    if p==b'?': return b'W00'
    if p.startswith(b'vAttach'): return b'T05thread:1;'
    if p==b'qfThreadInfo': return b'm1'
    if p==b'qsThreadInfo': return b'l'
    if p==b'qC': return b'QC1'
    if p.startswith(b'qAttached'): return b'1'
    if c==b'g': return struct.pack('<17I',*regs).hex().encode()
    if c==b'G': regs[:]=struct.unpack('<17I',bytes.fromhex(p[1:].decode())); return b'OK'
    if c==b'P': n,v=p[1:].split(b'='); regs[int(n,16)]=struct.unpack('<I',bytes.fromhex(v.decode()))[0]; return b'OK'
    if c==b'p': return struct.pack('<I',regs[int(p[1:],16)]).hex().encode()
    if c==b'm': a,l=[int(x,16) for x in p[1:].split(b',')]; b,o=mem(a); return b'E01' if b is None else bytes(b[o:o+l]).hex().encode()
    if c in b'MX':
        i=p.index(b':'); a,l=[int(x,16) for x in p[1:i].split(b',')]; d=bytes.fromhex(p[i+1:].decode()) if c==b'M' else p[i+1:]
        if c==b'X': 
            q=bytearray(); k=0
            while k<len(d):
                if d[k]==0x7d: k+=1; q.append(d[k]^0x20)
                else: q.append(d[k])
                k+=1
            d=bytes(q)
        assert len(d)==l; b,o=mem(a)
        if b is not ram: return b'E01' if l else b'OK'
        ram[o:o+l]=d; return b'OK'
    if c==b'c': cont(); return b'T05thread:1;'
    return b''
s=socket.socket(); s.bind(('127.0.0.1',port)); s.listen(1); s.settimeout(40); k,_=s.accept(); k.settimeout(60); buf=b''
try:
    while True:
        d=k.recv(65536)
        if not d: break
        buf+=d
        while True:
            i=buf.find(b'$')
            if i<0: buf=b''; break
            j=buf.find(b'#',i)
            if j<0 or len(buf)<j+3: break
            p=buf[i+1:j]; buf=buf[j+3:]; r=h(p); k.sendall(b'+$'+r+b'#%02x'%(sum(r)&255))
except (ConnectionError,TimeoutError): pass
open(S+tag+'_final.bin','wb').write(flash); print('continuaciones',conts,'pc final',hex(regs[15]),'sp',hex(regs[13]))
