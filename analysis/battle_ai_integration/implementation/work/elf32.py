"""Minimal little-endian ELF32 reader; no additional dependency."""
import struct
from pathlib import Path
class ELF:
    def __init__(self,path):
        self.data=Path(path).read_bytes();b=self.data
        assert b[:6]==b'\x7fELF\x01\x01'
        e=struct.unpack_from('<16sHHIIIIIHHHHHH',b)
        self.sections=[]
        raw=[struct.unpack_from('<10I',b,e[6]+i*e[11]) for i in range(e[12])]
        ns=raw[e[13]];names=b[ns[4]:ns[4]+ns[5]]
        for h in raw:
            name=names[h[0]:].split(b'\0',1)[0].decode()
            self.sections.append(dict(name=name,type=h[1],flags=h[2],addr=h[3],offset=h[4],size=h[5],link=h[6],entsize=h[9],data=b[h[4]:h[4]+h[5]] if h[1]!=8 else bytes(h[5])))
        self.symbols={}
        for s in self.sections:
            if s['type']!=2:continue
            names=self.sections[s['link']]['data']
            for o in range(0,s['size'],s['entsize']):
                n,v,z,info,other,idx=struct.unpack_from('<IIIBBH',s['data'],o)
                name=names[n:].split(b'\0',1)[0].decode()
                if name:self.symbols[name]=dict(addr=v,size=z,info=info,section=idx)
    def section(self,name):return next(s for s in self.sections if s['name']==name)
