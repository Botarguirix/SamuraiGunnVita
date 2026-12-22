# Funciones del data.win que el motor no tiene, con su numero de usos: faltan.py data.win carpeta_motor_src
import struct,sys,re,glob,os
b=open(sys.argv[1],'rb').read();u=lambda o:struct.unpack_from('<I',b,o)[0]
src=''.join(open(f,encoding='utf8').read() for f in glob.glob(sys.argv[2]+'/*.cpp'))
tiene=set(re.findall(r'(?:VS_FN|ALIAS|NADA|CERO|VS_ALIAS)\((\w+|@@\w+@@)',src))|set(re.findall(r'VS_FN2\("([^"]+)"',src))|set(re.findall(r'builtinRegistry\(\)\["([^"]+)"\] = ',src))|set(re.findall(r'BuiltinReg \w+\("([^"]+)"',src))
def ch(n):
    o=8
    while o<len(b):
        if b[o:o+4]==n: return o+8,u(o+4)
        o+=8+u(o+4)
o,l=ch(b'SCPT');sc=set()
st=lambda p:b[p:b.index(b'\0',p)].decode()
for i in range(u(o)): sc.add(st(u(u(o+4+4*i))))
o,l=ch(b'FUNC');r=[]
b15=(u(ch(b'GEN8')[0])>>8&255)>=15   # bytecode 13/14: FUNC no lleva cuenta delante
q=o+(4 if b15 else 0);total=u(o) if b15 else l//12
for i in range(total):
    n=st(u(q+12*i))
    if n not in tiene and n not in sc: r.append((u(q+4+12*i),n))
r.sort(reverse=True);print(len(r),'de',total);print(', '.join(f'{n} {c}' for c,n in r))
