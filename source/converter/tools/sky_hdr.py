import sys,numpy as np; sys.path.insert(0,'tools'); import bc6h as B
PART=np.array(B.PART); ANC=np.array(B.ANC); W3=np.array(B.W3,'i8'); W4=np.array(B.W4,'i8')
def blocks(b):
    n=len(b)//16; q=np.frombuffer(b,'<u8').reshape(-1,2); R=np.zeros((n,16,3),'u2')
    def bits(q,p,k=1):
        lo=q[:,p>>6]>>np.uint64(p&63)
        if (p&63)+k>64: lo=lo|(q[:,1]<<np.uint64(64-(p&63)))
        return (lo&np.uint64((1<<k)-1)).astype('i8')
    m2=bits(q,0,2); m5=bits(q,0,5); mode=np.where(m2<2,m2,m5)
    for m,(o,bt,dl,tr,two) in B.PRG.items():
        ix=np.nonzero(mode==m)[0]
        if not len(ix): continue
        v=q[ix]; e=np.zeros((len(ix),12),'i8'); p=2 if m<2 else 5
        for c,x in o: e[:,c]|=bits(v,p)<<x; p+=1
        d=np.zeros(len(ix),'i8')
        if two: d=bits(v,p,5); p+=5
        ne=4 if two else 2; E=np.zeros((len(ix),4,3),'i8')
        for c in range(3):
            E[:,0,c]=e[:,c]
            for j in range(1,ne):
                x=e[:,c+3*j]
                if tr: k=dl[c]; x=(e[:,c]+np.where(x>>(k-1)&1,x-(1<<k),x))&((1<<bt)-1)
                E[:,j,c]=x
        if bt<15: E=np.where(E==0,0,np.where(E==(1<<bt)-1,0xFFFF,((E<<16)+0x8000)>>bt))
        ib=3 if two else 4; wt=W3 if two else W4; a=ANC[d]; pos=np.full(len(ix),p,'i8')
        for i in range(16):
            k=np.full(len(ix),ib,'i8')
            if i==0: k-=1
            elif two: k-=(i==a)
            hi=pos>>6; s=(pos&63).astype('u8'); r=np.arange(len(ix)); x=v[r,hi]>>s; cr=(pos&63)+k>64
            if cr.any(): x[cr]|=v[cr,1]<<(np.uint64(64)-s[cr])
            w=wt[(x&((np.uint64(1)<<k.astype('u8'))-np.uint64(1))).astype('i8')]; pos+=k
            s2=(PART[d]>>i&1)*2 if two else np.zeros(len(ix),'i8'); R[ix,i]=(((E[r,s2]*(64-w)[:,None]+E[r,s2+1]*w[:,None]+32)>>6)*31>>6)
    return R.view('f2').astype('f4')
def run(n,out):
    b=open('E:/DemonsSouls/data/textures_dds/sky/boletaria/textures/_ps5/%s.dds'%n,'rb').read(); S=8192; I=np.zeros((S,S,3),'f4'); row=S//4*16*128
    for y in range(0,S//4,128):
        t=blocks(b[148+y*S//4*16:148+(y+128)*S//4*16]).reshape(128,S//4,4,4,3); I[y*4:y*4+512]=t.transpose(0,2,1,3,4).reshape(512,S,3)
    z=B.face(b,148+(1000*2048+700)*16,4); print('check',abs(I[4000:4004,2800:2804]-z).max()); print(n,I.mean((0,1)),I.max()); B.hdr(out,I)
run('sky_boletarian_01_col','export_light/sky/sky_bol.hdr'); run('sky_tut_boletarian_01_col','export_light/sky/sky_tut.hdr')
