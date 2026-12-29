import struct,glob,os,sys
D='E:/DemonsSouls/data/other/scripts/cp11/characters/_cmn/'; KEY=bytes.fromhex('a58eb4e0'); N=dict(ao=0xc2ff1d36,blend=0x4ef192e9,alpha=0x7886a3b8,col=0xbafa7731,nrm=0x28b6f147,fre=0xb7e0d5bf,more=0xe72d75ce)
N={k:int.from_bytes(v.to_bytes(4,'big'),'little') if False else v for k,v in N.items()}
def forms(path):
    b=open(path,'rb').read(); first=struct.pack('<HI',14,0x18c23194); i=b.find(first)
    if i<2: return None
    n,=struct.unpack_from('<H',b,i-2); p=i; R=[]
    for r in range(n):
        m,=struct.unpack_from('<H',b,p); p+=2; q={}
        for j in range(m):
            h,=struct.unpack_from('<I',b,p); s=b[p+4]; q[h]=b[p+5:p+5+s]; p+=5+s
        f=lambda h:struct.unpack('<%df'%(len(q[h])//4),q[h]) if h in q else ()
        R.append(dict(ao=f(0xc2ff1d36)[0],blend=f(0x4ef192e9)[0],alpha=f(0x7886a3b8)[0],col=f(0xbafa7731)[:3],nrm=f(0x28b6f147),fre=f(0xb7e0d5bf),more=f(0xe72d75ce)[0]))
    return R
if __name__=='__main__':
    T={}
    for f in sorted(sys.argv[1:] or glob.glob(D+'*.cgpr')):
        try: r=forms(f)
        except (struct.error,IndexError,KeyError) as e: r='unreadable %r'%e
        T.setdefault(repr(r),[]).append(os.path.basename(f)[:-5])
    for r,F in sorted(T.items(),key=lambda x:-len(x[1])):
        print(len(F),'prefabs:',' '.join(F[:14])); 
        if r!='None': [print('    ',i,x) for i,x in enumerate(eval(r) if not r.startswith("'") else [r])]
