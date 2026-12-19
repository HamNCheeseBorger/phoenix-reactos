#!/usr/bin/env python3
"""Static PE import inventory for an offline ReactOS build.
No Windows executable is loaded or run. API-set resolution, forwarders,
dynamic GetProcAddress, and behavior are deliberately not claimed."""
import argparse
import mmap
import re
from pathlib import Path
import struct
from collections import Counter

class PE:
    def __init__(self,path):
        self.file=open(path,"rb")
        self.data=mmap.mmap(self.file.fileno(),0,access=mmap.ACCESS_READ)
        try:
            if self.data[:2]!=b'MZ': raise ValueError("Not a DOS image")
            pe=self.u32(0x3c)
            if self.data[pe:pe+4]!=b'PE\0\0': raise ValueError("Not PE")
            self.machine,self.nsec=struct.unpack_from('<HH',self.data,pe+4)
            self.opt=pe+24
            osize=self.u16(pe+20)
            magic=self.u16(self.opt)
            if magic not in (0x10b,0x20b): raise ValueError("Unknown PE optional header")
            self.wide=magic==0x20b
            self.ptr=8 if self.wide else 4
            self.imagebase=self.u64(self.opt+24) if self.wide else self.u32(self.opt+28)
            self.dirs=self.opt+(112 if self.wide else 96)
            self.ndir=self.u32(self.dirs-4)
            self.headers=self.u32(self.opt+60)
            self.sections=[]
            for i in range(self.nsec):
                o=self.opt+osize+i*40
                vs,va,rawsize,raw=struct.unpack_from('<IIII',self.data,o+8)
                self.sections.append((va,max(vs,rawsize),raw,rawsize))
        except Exception:
            self.close();raise
    def close(self): self.data.close();self.file.close()
    def u16(self,o):return struct.unpack_from('<H',self.data,o)[0]
    def u32(self,o):return struct.unpack_from('<I',self.data,o)[0]
    def u64(self,o):return struct.unpack_from('<Q',self.data,o)[0]
    def rva(self,r):
        if r<self.headers and r<len(self.data):return r
        for va,n,raw,rawsize in self.sections:
            if va<=r<va+n and r-va<rawsize and raw+r-va<len(self.data):
                return raw+r-va
        raise ValueError(f"Unmapped RVA {r:#x}")
    def text(self,r):
        o=self.rva(r);e=self.data.find(b'\0',o,min(len(self.data),o+4096))
        if e<0:raise ValueError("Unterminated PE string")
        return self.data[o:e].decode('ascii',errors='replace')
    def directory(self,i):
        if i>=self.ndir:return 0,0
        return struct.unpack_from('<II',self.data,self.dirs+8*i)
    def names(self,thunk):
        if not thunk:return []
        o=self.rva(thunk);m=1<<(8*self.ptr-1);read=self.u64 if self.wide else self.u32
        ans=[]
        for i in range(100000):
            v=read(o+self.ptr*i)
            if not v:return ans
            ans.append("#"+str(v&65535) if v&m else self.text(v+2))
        raise ValueError("Unterminated import thunk")
    def imports(self):
        for index,label,width in ((1,'normal',20),(13,'delay',32)):
            r,size=self.directory(index)
            if not r:continue
            pos=self.rva(r)
            for i in range(10000):
                vals=struct.unpack_from('<'+'I'*(width//4),self.data,pos+i*width)
                if not any(vals):break
                if index==1:
                    thunk,_,_,name,iat=vals
                    thunk=thunk or iat
                else:
                    attr,name,_,iat,thunk,*_=vals
                    if not attr&1:
                        name-=self.imagebase
                        thunk=(thunk or iat)-self.imagebase
                    else:thunk=thunk or iat
                yield label,self.text(name).lower(),self.names(thunk)
            else:raise ValueError("Unterminated import directory")
    def exports(self):
        r,size=self.directory(0)
        if not r:return set()
        o=self.rva(r)
        base,nfunc,nnames,funcs,names,ords=struct.unpack_from('<IIIIII',self.data,o+16)
        if nfunc>100000 or nnames>100000:raise ValueError("Implausible export count")
        result=set()
        if nnames:
            p=self.rva(names)
            for i in range(nnames): result.add(self.text(self.u32(p+4*i)))
        if nfunc:
            p=self.rva(funcs)
            for i in range(nfunc):
                if self.u32(p+4*i):result.add("#"+str(base+i))
        return result

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--graft-list',type=Path,required=True)
    ap.add_argument('--app-dir',type=Path,required=True)
    ap.add_argument('--phoenix-apisets',type=Path,
                    help='Optional exact curated AMD64 contract-to-host include from the source checkout')
    ap.add_argument('images',type=Path,nargs='+')
    args=ap.parse_args()
    mappings={}
    if args.phoenix_apisets:
        for line in args.phoenix_apisets.read_text().splitlines():
            if not line.startswith('PHX_APISET'):
                continue
            match=re.fullmatch(r'PHX_APISET\(L"([a-z0-9-]+)", L"([a-z0-9-]+\.dll)"\)',line)
            if not match:
                ap.error(f"Invalid mapping: {line}")
            contract,host=match.groups()
            if contract+'.dll' in mappings:
                ap.error(f"Duplicate mapping: {contract}")
            mappings[contract+'.dll']=host
    osmods={}
    for line in args.graft_list.read_text().splitlines():
        if '=' not in line:continue
        dst,src=line.split('=',1); dst=dst.lstrip('/')
        if dst.lower().startswith('reactos/system32/') and '/' not in dst[len('reactos/system32/'):]:
            osmods[Path(dst).name.lower()]=Path(src)
    bundle={p.name.lower():p for p in args.app_dir.rglob('*') if p.is_file() and p.suffix.lower()=='.dll'}
    cache={}
    def exports(path):
        if path not in cache:
            p=PE(path)
            try:cache[path]=(p.machine,p.exports())
            finally:p.close()
        return cache[path]
    totals=Counter()
    for image in args.images:
        p=PE(image)
        try:
            print(f"\nIMAGE {image.name} machine=0x{p.machine:04x}")
            count=Counter()
            for kind,dll,names in p.imports():
                display=dll
                if p.machine==0x8664 and dll in mappings:
                    host=mappings[dll]
                    display=f"{dll} -> {host}"
                    path=osmods.get(host)
                    if path is None or not path.is_file():
                        state='APISET_HOST_MISSING';missing=names
                    else:
                        mach,ex=exports(path)
                        if mach!=p.machine:
                            state='APISET_HOST_ARCH_MISMATCH';missing=names
                        else:
                            state='APISET_MAPPED'
                            missing=[n for n in names if n not in ex]
                            count['APISET_MAPPED_MISSING_EXPORT']+=len(missing)
                elif dll.startswith(('api-ms-win-','ext-ms-win-')):
                    state='APISET_UNRESOLVED';missing=names
                elif dll in bundle or dll in osmods:
                    isbundle=dll in bundle
                    path=bundle[dll] if isbundle else osmods[dll]
                    if not path.is_file():
                        state='MODULE_NOT_BUILT';missing=names
                    else:
                        mach,ex=exports(path)
                        if mach!=p.machine:state='ARCH_MISMATCH';missing=names
                        else:
                            missing=[n for n in names if n not in ex]
                            state='BUNDLED' if isbundle else 'OS'
                    count[state]+=len(names)
                    if state in ('BUNDLED','OS'):
                        count[state+'_MISSING_EXPORT']+=len(missing)
                else:
                    state='MISSING_MODULE';missing=names
                if state not in ('OS','BUNDLED','MODULE_NOT_BUILT','ARCH_MISMATCH'):
                    count[state]+=len(names)
                if kind=='delay':count['DELAY_IMPORTS']+=len(names)
                print(f"  {kind:6} {display:40} {state:21} imports={len(names):4} unresolved={len(missing):4}")
                for name in missing:print(f"    {name}")
            print('SUMMARY',dict(sorted(count.items())))
            totals.update(count)
        finally:p.close()
    print('\nTOTAL IMPORT REFERENCES (not unique APIs)',dict(sorted(totals.items())))
    print('Export presence only: contract mappings, forwarded exports, dynamic imports and behavior require runtime validation.')

if __name__=='__main__':main()
