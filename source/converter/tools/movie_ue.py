import sys,os,re,struct,wave; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, film_export as F, snd_build as SB, caws_events as CE
S='E:/DemonsSouls/data/'; ST=S+'sound/sound/streams/'; NAME='the_monumental'; LIVE='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/'
SFX=[(.526,0),(0,.526),(.526,.526),(0,0),(.368,0),(0,.368),(.368,0),(0,.368)]; MUS=[(.737,0),(0,.737),(.421,0),(0,.421)]; VO=[(.534,0),(0,.534),(.526,.526),(0,0),(0,0),(0,0),(.34,0),(0,.34)]
def rd(p):
    w=wave.open(p); n=w.getnchannels(); return np.frombuffer(w.readframes(w.getnframes()),'<i2').astype(float).reshape(-1,n)
def loud(o):
    k=np.minimum(1,31000/np.maximum(np.abs(o).max(1),1)); n=960; m=len(k)//n+1; b=np.array([k[i*n:(i+1)*n].min() if i*n<len(k) else 1 for i in range(m)]); b=np.minimum(b,np.minimum(np.r_[b[1:],1],np.r_[1,b[:-1]]))
    print('turned down in %.2f %% of the time, most to %.2f'%((b<1).mean()*100,b.min())); return o*np.interp(np.arange(len(k)),(np.arange(m)+.5)*n,b)[:,None]
def sound(out):
    t=out+'.part.wav'; o=None
    for f,g in(('05_cutscene_sfx/pr_%s_sfx.at9'%NAME,SFX),('07_cutscene_music/pr_%s_music.at9'%NAME,MUS),('06_cutscene_vo/en/pr_%s_vo.at9'%NAME,VO)):
        if os.path.exists(t): os.remove(t)
        F.sound(ST+f,t); a=rd(t); print(f,a.shape); g=[(.526,.526)] if a.shape[1]==1 else g; a=a[:,:len(g)]
        a=a@np.array(g[:a.shape[1]]); o=a if o is None else o[:len(a)]+a[:len(o)]
    os.remove(t); o=loud(o*2.5)
    with wave.open(out,'wb') as q: q.setnchannels(2); q.setsampwidth(2); q.setframerate(48000); q.writeframes(np.clip(np.round(o),-32768,32767).astype('<i2').tobytes())
    print(out,len(o)/48000,'s, loudest',int(np.abs(o).max()))
class C(SB.Caws):
    def __init__(s,path):
        import builtins; SB.open=lambda f,m='r':builtins.open(path,m)
        try: super().__init__('x')
        finally: del SB.open
def lines(caws,film):
    T={}
    for l in open(S+'text/text/ds/_cmn/movie_subtitle.en-gb.ctxt',encoding='utf-8-sig'):
        m=re.match(r'(\w+):[0-9A-F]+=(.*)',l.rstrip('\n'))
        if m: T[m[1]]=m[2].replace('\\n','|')
    w=C(S+'other/movies/_cmn/%s.caws'%caws); N,_=CE.nodes(w); f=lambda v:struct.unpack('<f',v)[0]; o=[]
    for i,(h,a,p,e) in enumerate(w.o):
        if h!='17f07717': continue
        t,d=w.ob(i)
        for hh,g in w.ref[i]:
            if hh=='d71b3a34' and g in N:
                for x in N[g][1:]:
                    k=SB.st(w.ob(x)[1].get('5d6aefea',b''))
                    if k: o.append((f(d['04e4e4df']),f(d['2d49c7d4']),T[k]))
    return ['%s\t%s\t%s\t%s'%(film,('%.2f'%a).rstrip('0').rstrip('.'),('%.2f'%b).rstrip('0').rstrip('.'),t) for a,b,t in sorted(o) if t]
if __name__=='__main__':
    old=[l for l in open(LIVE+'Ds/Data/subtitles.txt',encoding='utf8',newline='').read().split('\n') if l]
    h=lines('history_of_the_world','history_of_the_world'); q=[l.split('\t') for l in old if l.startswith('history')]; g=[l.split('\t') for l in h]
    print('proof on history_of_the_world: %d lines here, %d in the file, %d with the same text and time'%(len(g),len(q),sum(any(a[3].strip()==b[3].strip() and abs(float(a[1])-float(b[1]))<.02 for b in q) for a in g)))
    if len(sys.argv)<2: sys.exit()
    out=sys.argv[1].rstrip('/')+'/'; os.makedirs(out+'Ds/snd',exist_ok=True); os.makedirs(out+'Ds/Data',exist_ok=True); m=lines('monumental',NAME); print('\n'.join(m))
    open(out+'Ds/Data/subtitles.txt','w',encoding='utf8',newline='').write('\n'.join([l for l in old if not l.startswith(NAME+'\t')]+m)+'\n'); sound(out+'Ds/snd/%s.wav'%NAME)
