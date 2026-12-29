import os,re,sys,glob,struct,collections
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'tools',R+'out']; D=R+'NexusUE/Content/Ds/Data/'; BANKS='E:/DemonsSouls/data/sound/sound/banks/vibration/'
import numpy as np
RATE=50; NAME=re.compile(rb'\x1c\xb7\xc7\x2f(.)',re.S); CLIP=re.compile(r'a(\d\d)_(\d{4})$'); PAIR=re.compile(r'bp(\d\d)_(3201|4201|3400|4400|2020|2021|2420|2421|2601|2606|2201|2206|6010|6011)(?:_|$)'); BONE=re.compile(rb'\xf4\xea\x7e\x49.(.)',re.S)
def curves(a,sr,g):
    a=np.asarray(a,np.float64)*g; n=len(a); H=np.fft.rfft(a,axis=0); f=np.fft.rfftfreq(n,1/sr); lo=np.fft.irfft(H*(f<90)[:,None],n,axis=0); hi=a-lo; w=max(1,int(sr/RATE)); k=(n+w-1)//w; O=np.zeros((k,2),np.uint8)
    for c,x in enumerate((lo,hi)):
        p=np.zeros((k*w,x.shape[1])); p[:n]=x; r=np.sqrt((p.reshape(k,w,-1)**2).mean(1)).max(1)*1.4142; O[:,c]=np.clip(np.round(r*255),0,255)
    while len(O)>1 and O[-1].max()<2: O=O[:-1]
    return O
def main():
    os.chdir(R+'out'); import snd_build as S, caws_events as AN
    S.O=S.Out(); S.MUTE=('pad_',); S.REG.clear(); S.REG.update({-33:2,-34:2}); B={}
    for f in sorted(glob.glob(BANKS+'*.bnk')):
        b=S.Bank(f)
        for n,i in b.N.items(): B.setdefault(n.lower(),(b,i,n))
    assert len(B)>1000,'the vibration banks could not be read'
    rows=[]; use=collections.Counter(); W='E:/DemonsSouls/data/characters/'
    dirs=sorted({os.path.basename(d) for r in(W,'E:/DemonsSouls/data/other/characters/','E:/DemonsSouls/data/models/characters/') if os.path.isdir(r) for d in glob.glob(r+'c[0-9]*')})
    for ch in dirs:
        try: w,_,E=AN.events(ch)
        except Exception as x: print('no clips read of',ch,repr(x)[:90]); continue
        who='knight' if ch[:5]=='c0000' else ch[:5]
        new={int(z[1])*10000+int(z[2]) for cf,_ in E for z in [PAIR.match(cf)] if z and int(z[1])}
        for (cf,st),evs in sorted(E.items()):
            old=CLIP.match(cf); z=old or PAIR.match(cf)
            if not z or not old and not int(z[1]): continue
            key=int(z[1])*10000+int(z[2])
            if old and key in new: continue
            for t,en,a,x in evs:
                for o in x['objects']:
                    q=w.ob(o)
                    if q[0]!='7426bc6e': continue
                    raw=b''.join(q[1].values()); m=NAME.search(raw)
                    if not m: continue
                    s=raw[m.end()+0:m.end()+m[1][0]]
                    s=s[1:1+s[0]] if s and s[0]==len(s)-1 else s
                    s=s.decode('latin1').strip('\0').lower()
                    if s not in B: use['?'+s]+=1; continue
                    y=BONE.search(raw); bo=raw[y.end():y.end()+y[1][0]].decode('latin1') if y else ''; r='M %s %d %g %s %s'%(who,key,t,s,bo if re.fullmatch(r'\w+',bo or '') else '-')
                    if r not in rows: rows.append(r); use[s]+=1
    head=[]; silent=[]
    for s in sorted(k for k in use if k[0]!='?'):
        b,i,n=B[s]; T=[]; far=0; near=0; loop=0; k=0; many=1
        while k<min(4,many):
            r,info=S.run(b,i,k,dict(HapticsEnable=2.)); v=[x for q in r for x in q['v']]; many=max(many,info['choices']); k+=1
            if not v and s+'_child' in B: b2,i2,_=B[s+'_child']; r,info=S.run(b2,i2,k-1,dict(HapticsEnable=2.)); v=[x for q in r for x in q['v']]; many=max(many,info['choices'])
            if not v: break
            try: a,sr,g=S.mix(v,False)
            except Exception as x: print('not mixed',s,repr(x)[:80]); break
            c=curves(a[:sr*12],sr,g); near=max(near,max(x[8] for x in v)); far=max(far,max(x[9] for x in v)); loop|=any(x[4] for x in v)
            if c.max()>1: T.append(c)
        if not T: silent.append(s); continue
        head.append('S %s %g %g %d'%(s,near,far,loop)); head+=['T '+c.tobytes().hex() for c in T]
    assert len(rows)>300 and len(head)>200,'the vibration of the moves could not be read (%d, %d)'%(len(rows),len(head))
    open(D+'hap.txt','w',encoding='utf8',newline='\n').write('\n'.join(head+rows)+'\n'); print('vibrations',sum(h[0]=='S' for h in head),'curves',sum(h[0]=='T' for h in head),'marks in the moves',len(rows),'silent',len(silent),silent[:12],'unknown',[k for k in use if k[0]=='?'][:12])
if __name__=='__main__': main()
