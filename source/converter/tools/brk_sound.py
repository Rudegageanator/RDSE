import sys,os,struct,json,glob,re; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import talk_build as T
OUT='E:/DemonsSouls/source/nexus_ue/export_bol/brk/'
class Bank:
    def __init__(s,f):
        b=open(f,'rb').read(); s.f=f; a=struct.unpack_from('<8I',b,0); s.S=b[a[2]:a[2]+a[3]]; s.W=b[a[4]:a[4]+a[5]]; q=s.q=lambda o:struct.unpack_from('<Q',s.S,o)[0]
        s.sp,s.wt,s.ge,s.sd,s.gr,s.gd=q(0x120),q(0x128),q(0x130),q(0x138),q(0x140),q(0x168); s.N={}
        s.P=[q(i) for i in range(s.sp,s.wt,8)]
        for i,p in enumerate(s.P):
            if p<len(s.S): s.N.setdefault(s.S[p+0xbc:s.S.index(b'\0',p+0xbc)].decode('latin1'),i)
    def name(s,i): p=s.P[i]; return s.S[p+0xbc:s.S.index(b'\0',p+0xbc)].decode('latin1')
    def layers(s,i,g=1.,deep=0):
        p=s.P[i]; n=s.S[p+0x10]; go=s.q(p+0x18); g*=struct.unpack_from('<f',s.S,p+8)[0]; out=[]; cur=None; me=s.name(i)
        if not n and '___'+me in s.N and deep<6: return s.layers(s.N['___'+me],g,deep+1)
        for k in range(n):
            o=s.gr+go+16*k; t=s.S[o+3]; d=s.gd+s.q(o+8)
            if t==0x30: cur=[s.S[d],[]]; out.append(cur)
            elif t==1:
                x=struct.unpack_from('<I',s.S,d+0x54)[0]; w=s.q(s.wt+8*x); v=struct.unpack_from('<f',s.S,d+8)[0]
                if w>=len(s.W): out.append([0,[('?%d'%x,None,0)]]); continue
                if cur is None or len(cur[1])>=cur[0]: cur=[1,[]]; out.append(cur)
                cur[1].append((s.W[w+8:w+80].split(b'\0')[0].decode('latin1')[:-4],w,g*v))
            elif t==5:
                c=struct.unpack_from('<i',s.S,d+12)[0]
                if 0<=c<len(s.P) and s.P[c]<len(s.S) and deep<6: out+=s.layers(c,g,deep+1)
        return out
def main():
    os.makedirs(OUT+'snd',exist_ok=True); J=json.load(open(OUT+'brk.json')); ev=sorted({q for k in J['kinds'] for q in k['sound']}|{'obj_break_burn_effect','obj_break_magic_effect'}); BK=[]
    for f in sorted(glob.glob('E:/DemonsSouls/data/sound/sound/banks/**/*.bnk',recursive=True)):
        d=open(f,'rb').read(0x200000)
        if any(e.encode()+b'\0' in d for e in ev):
            try: BK.append(Bank(f))
            except Exception as x: print('not read',f,repr(x))
    R={}; no=[]; dn={}
    for e in ev:
        b=next((b for b in BK if e in b.N),None)
        if not b: no.append(e); continue
        L=[]
        for _,c in b.layers(b.N[e]):
            z=[]
            for n,w,g in c:
                if w is None: continue
                if n not in dn:
                    r=b.W.index(b'RIFF',w); t=OUT+'snd/_.at9'; open(t,'wb').write(b.W[r:r+8+struct.unpack_from('<I',b.W,r+4)[0]]); dn[n]=T.at9(t,OUT+'snd/'+n+'.wav'); os.remove(t)
                z.append([n,round(g,3)])
            if z: L.append(z)
        R[e]=L
        if not L: no.append(e+' (no waves)')
    json.dump(dict(note='event -> layers played together; of each layer one wave is chosen at random: [file in snd without .wav, volume 0..1]',events=R),open(OUT+'sounds.json','w'),separators=(',',':'))
    print('events',len(R),'waves',len(dn),'seconds %.0f'%sum(x for x in dn.values() if x),'MB %.1f'%(sum(os.path.getsize(f) for f in glob.glob(OUT+'snd/*.wav'))/1e6),'missing',no)
    for e,l in R.items(): print('  ',e,[(len(c),c[0][0],c[0][1]) for c in l])
if __name__=='__main__': main()
