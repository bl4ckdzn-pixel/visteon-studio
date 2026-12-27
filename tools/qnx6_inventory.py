#!/usr/bin/env python3
"""Read-only QNX6 inventory for a locally provided MIB reference dump.
No mounting, execution, or extraction of private configuration files.
Layout references: Linux include/linux/qnx6_fs.h and fs/qnx6/{inode,dir}.c.
"""
import argparse, json, os, stat, struct, collections
from functools import lru_cache
from pathlib import Path
U32=lambda b,o:struct.unpack_from('<I',b,o)[0]
U64=lambda b,o:struct.unpack_from('<Q',b,o)[0]
class FS:
    def __init__(self,f,start,sectors):
        self.f=f; self.start=start*512; self.end=self.start+sectors*512
        self.f.seek(self.start+8192); sb=self.f.read(512)
        assert U32(sb,0)==0x68191122
        self.bs,self.ninodes,_,self.blocks=struct.unpack_from('<4I',sb,48)
        assert self.bs in (512,1024,2048,4096) and self.blocks*self.bs+12288<=self.end-self.start
        self.base=self.start+12288
        # Prefer the newer valid mirror. Compare identity and bounds before using it.
        f.seek(self.base+self.blocks*self.bs); second=f.read(512)
        if len(second)==512 and U32(second,0)==0x68191122 and second[48:56]==sb[48:56] and U32(second,60)==self.blocks and U64(second,8)>U64(sb,8):
            sb=second
        self.serial=U64(sb,8)
        self.inodes=self.root(sb[72:152]); self.longnames=self.root(sb[232:312])
    def root(self,b):
        return U64(b,0),struct.unpack_from('<16I',b,8),b[72]
    @lru_cache(maxsize=4096)
    def block(self,p):
        if not 0<=p<self.blocks: raise ValueError("pointer out of volume")
        self.f.seek(self.base+p*self.bs)
        b=self.f.read(self.bs)
        if len(b)!=self.bs: raise ValueError("short block")
        return b
    def fileblock(self,rec,idx):
        size,ptrs,depth=rec; fan=self.bs//4
        if depth>5 or idx* self.bs>=size: raise ValueError("fileblock out of range")
        div=fan**depth
        if idx//div>=16: raise ValueError("too many pointers")
        p=ptrs[idx//div]
        for _ in range(depth):
            div//=fan; p=U32(self.block(p),((idx//div)%fan)*4)
        return self.block(p)
    def read(self,rec,offset,n):
        n=min(n,rec[0]-offset)
        if n<0: raise ValueError("invalid read")
        chunks=[]
        while n:
            b=self.fileblock(rec,offset//self.bs); within=offset%self.bs
            t=min(n,self.bs-within); chunks.append(b[within:within+t]); offset+=t;n-=t
        return b''.join(chunks)
    def inode(self,i):
        if not 1<=i<=self.ninodes: raise ValueError("inode bounds")
        b=self.read(self.inodes,(i-1)*128,128)
        return (U64(b,0),struct.unpack_from('<16I',b,36),b[100]),struct.unpack_from('<H',b,32)[0],b[101]
    def walk(self):
        seen=set(); stack=[(1,'/')]; results=[]; errors=[]
        while stack:
            i,path=stack.pop()
            if i in seen: continue
            seen.add(i)
            try:
                rec,mode,status=self.inode(i)
                results.append({'inode':i,'path':path,'size':rec[0],'type':'dir' if stat.S_ISDIR(mode) else 'file' if stat.S_ISREG(mode) else 'other'})
                if not stat.S_ISDIR(mode): continue
                if rec[0]>16*1024*1024: raise ValueError('oversized directory')
                data=self.read(rec,0,rec[0])
                for o in range(0,len(data)-31,32):
                    e=data[o:o+32]; child=U32(e,0); n=e[4]
                    if not child or not n: continue
                    if n<=27: name=e[5:5+n].decode('utf-8','replace')
                    elif n==255:
                        v=self.read(self.longnames,U32(e,8)*self.bs,512)
                        length=struct.unpack_from('<H',v,0)[0]
                        if length>510: raise ValueError('long filename bounds')
                        name=v[2:2+length].decode('utf-8','replace')
                    else: continue
                    if name in ('.','..') or '/' in name or '\x00' in name: continue
                    stack.append((child,path.rstrip('/')+'/'+name))
            except (ValueError,struct.error) as ex: errors.append((path,str(ex)))
        return results,errors
def main():
    ap=argparse.ArgumentParser(); ap.add_argument('image',type=Path); ap.add_argument('output',type=Path); args=ap.parse_args()
    result=[]
    with args.image.open('rb') as f:
        m=f.read(512); assert m[510:512]==b'\x55\xaa'
        for i in range(4):
            p=m[446+i*16:462+i*16]; start,n=struct.unpack_from('<II',p,8)
            if p[4]!=0xb1 or not n:continue
            assert (start+n)*512<=args.image.stat().st_size
            fs=FS(f,start,n); files,errors=fs.walk()
            result.append(dict(partition=i+1,lba=start,blocksize=fs.bs,serial=fs.serial,entries=files,errors=errors))
            print('partition',i+1,'entries',len(files),'errors',len(errors))
            print('extensions',collections.Counter(Path(r['path']).suffix.lower() for r in files if r['type']=='file').most_common(15))
            for r in files:
                name=r['path'].lower()
                if r['type']=='file' and any(t in name for t in ('skin','hmi','texture','carplay','resource','graphics','icon','screen')) and not any(t in name for t in ('log','/lib','/bin')):
                    print(r['size'],r['path'])
    args.output.write_text(json.dumps(result,indent=2,ensure_ascii=False))
if __name__=='__main__':main()
