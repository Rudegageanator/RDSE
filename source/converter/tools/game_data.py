import sys,os,struct,json,re; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from bnd3 import bnd
R='E:/DemonsSouls/data/'; D=R+'other/cp11demonssouls/dvdroot/'; O='E:/DemonsSouls/source/nexus_ue/export_bol/data/'
SZ={'string':8,'u8':1,'s8':1,'dummy8':1,'u16':2,'s16':2,'u32':4,'s32':4,'f32':4}; FM={'string':'8s','u8':'B','s8':'b','dummy8':'B','u16':'<H','s16':'<h','u32':'<I','s32':'<i','f32':'<f'}
cs=lambda b:b.split(b'\0')[0].decode('shift_jis','replace')
def defs():
    o={}
    for k,b in bnd(D+'paramdef/paramdef.paramdefbnd').items():
        n=struct.unpack_from('<H',b,8)[0]; st=0xB0; ty=cs(b[12:44]); F=[]
        for i in range(n):
            p=b[0x30+i*st:]; F.append((cs(p[0x90:0xb0]) or cs(p[:0x40]),cs(p[0x70:0x90]),cs(p[0x40:0x48]),struct.unpack_from('<I',p,0x64)[0]))
        o[ty]=F
    return o
def param(b,df):
    n=struct.unpack_from('<H',b,10)[0]; ty=cs(b[12:44]); F=df[ty]; out=[]
    H=[struct.unpack_from('<III',b,0x30+i*12) for i in range(n)]
    for i,off,no in H:
        r={'id':i,'name':cs(b[no:no+200]) if no else ''}; p=off; bit=0; bt=None
        for nm,it,dt,bc in F:
            m=re.match(r'(.+?):(\d+)',nm)
            if m and dt in SZ:
                w=int(m[2]); sz=SZ[dt]*8
                if bt!=dt or bit+w>sz: p+=SZ[bt] if bt else 0; p+=-(p-off)%SZ[dt]; bit=0; bt=dt
                r[m[1].strip()]=struct.unpack_from(FM[dt],b,p)[0]>>bit&((1<<w)-1); bit+=w; continue
            if bt: p+=SZ[bt]; bt=None; bit=0
            if dt in SZ: p+=-(p-off)%(1 if dt=='dummy8' else SZ[dt])
            m=re.match(r'(.+?)\[(\d+)\]',nm); c=int(m[2]) if m else 1
            if dt in SZ:
                if dt not in('dummy8','string'): v=[struct.unpack_from(FM[dt],b,p+j*SZ[dt])[0] for j in range(c)]; r[m[1] if m else nm]=v if m else v[0]
                p+=SZ[dt]*c
            else: raise Exception((ty,nm,dt))
        if bt: p+=SZ[bt]
        r['_end']=p-off; out.append(r)
    st=H[1][1]-H[0][1] if n>1 else None
    return ty,out,st
def fmg(b):
    le=b[1]==0 and b[0]==0 and b[4]!=0; return b
if __name__=='__main__':
    os.makedirs(O,exist_ok=True); df=defs()
    for k,b in bnd(D+'param/gameparam/gameparamna.parambnd').items():
        try: ty,rows,st=param(b,df)
        except Exception as e: print('FAIL',k,repr(e)[:120]); continue
        e=rows[0]['_end'] if rows else 0
        for r in rows: del r['_end']
        print('%-34s rows %5d fields %3d size %s/%s %s'%(k,len(rows),len(df[ty]),e,st,'' if e==st else '<<<')); json.dump(rows,open(O+k[:-6]+'.json','w',encoding='utf-8'),ensure_ascii=False,indent=0)
    T={}
    for f in('item','menu'):
        for k,b in bnd(R+'text/cp11demonssouls/dvdroot/msg/uk_english/%s.msgbnd'%f).items():
            g,n=struct.unpack_from('<II',b,12); so=struct.unpack_from('<I',b,20)[0]; so=struct.unpack_from('<I',b,24)[0]; d={}
            for i in range(g):
                a,lo,hi=struct.unpack_from('<III',b,0x20+i*12)
                for j in range(hi-lo+1):
                    q=struct.unpack_from('<I',b,so+4*(a+j))[0] if so+4*(a+j)+4<=len(b) else 0
                    if 0<q<len(b)-1:
                        e=q
                        while e+1<len(b) and b[e:e+2]!=b'\0\0': e+=2
                        d[lo+j]=b[q:e].decode('utf-16-le' if b[q+1]==0 else 'utf-16-be','replace')
            T[k[:-4]]=d; print(k,len(d),list(d.items())[:3])
    json.dump(T,open(O+'text.json','w',encoding='utf-8'),ensure_ascii=False,indent=0)
