# bmp2png.py archivo.bmp...  (24 bits, capturas del runner de PC) -> .png al lado
import sys,struct,zlib
for f in sys.argv[1:]:
    b=open(f,'rb').read();o,=struct.unpack_from('<I',b,10);w,h=struct.unpack_from('<ii',b,18);s=(w*3+3)&~3;r=bytearray()
    for y in range(h-1,-1,-1):
        l=bytearray(b[o+y*s:o+y*s+w*3]);l[0::3],l[2::3]=l[2::3],l[0::3];r+=b'\0'+l
    c=lambda t,d:struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
    open(f[:-3]+'png','wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+c(b'IDAT',zlib.compress(bytes(r)))+c(b'IEND',b''))
