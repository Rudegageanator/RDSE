import sys,os,re,glob,shutil,functools
os.environ['DRAGON']='blue'
import ds_fx as F
R=F.R; D=F.D; X=F.X; O=F.O; T=O+'blue/'
FILES=('fxg.txt','fxtwo.txt','fxlit.txt','fxturn.txt','fxframe.txt','fxwind.txt'); MARK='# >>> blue dragon','# <<< blue dragon'; LAMPS=('fxtwo.txt','fxlit.txt','fxturn.txt','fxwind.txt')
hx=lambda t: functools.reduce(lambda a,c:((a^c)*0x100000001b3)&0xffffffffffffffff,t.encode('utf8'),0xcbf29ce484222325)
key=lambda c,w:'%016x'%hx('|'.join([c,w[1],w[8],w[9],','.join(w[10:16]),','.join(w[44:47])]))
rd=lambda p:open(p,encoding='utf8').read().split('\n') if os.path.exists(p) else []
def wr(p,L):
    L=list(L)
    while L and not L[-1].strip(): L.pop()
    open(p,'w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n')
def blocks(L):
    B={}; c=None
    for l in L:
        if l[:2] in('C ','K ','F '): c=l; B[c]=[]
        elif c is not None and l.strip(): B[c].append(l)
    return B
def layers(B):
    o=[]
    for l in B: (o.append([l]) if l[:2]=='E ' else o[-1].append(l) if o else None)
    return o
def stream(FI):
    import json; J=F.load(X+'gameplay_fx.json')['effects']; s=F.text_of('scene_export'); g={'__name__':'x'}; exec('import json,re,sys,os',g); g['cp']=lambda x:json.loads(json.dumps(x)); a=s.index('def steady('); exec(s[a:s.index('for f,v in DR.items():',a)],g); E={}
    for f in FI:
        v=json.loads(json.dumps(J[f])); [F.sane(o,__import__('collections').Counter()) for o in v['emitters'].values()]; v['emitters']={n:o for n,o in v['emitters'].items() if o.get('life_s') and not o.get('sim_error')}; E['scene_'+f]=g['steady'](v)
    q=F.text_of('fxg_export'); n={'__file__':R+'tools/fxg_export.py','__name__':'x'}; exec(q[:q.index('UNMEASURED_=0')],n); n['J']={'effects':E}; a=q.index("for e,f in J['effects'].items():"); exec(q[a:q.index('KITS_=0')],n); wr(T+'fxg_scene.txt',n['out']); print('stream',{f:sum(l[:2]=='E ' for l in b) for f,b in blocks(n['out']).items()})
def ground(DR):
    for f in DR.IM:
        i=next(e['i'] for e in DR.emitters(f) if e['name'].strip()=='distortion'); q=F._dragon((f,i)); print('shimmer',f,q[2] and q[2].get('samples'),q[3])
        if q[2] and (q[2].get('samples') or [0,0])[1]: break
    assert q[2] and (q[2].get('samples') or [0,0])[1],q[3]; q[2].pop('index',None); q[2].pop('parents',None); F.keep(X+'dragon_real.json',{'red_dragon_impact_resting':dict(emitters=dict(distortion=F.slim(q[2])))}); F.impact()
def like(c): return re.sub(r'^C g:(scene_)?blue_dragon_(fire|impact)_.*?(_live|_blaze)?$',lambda m:'C g:%sred_dragon_%s%s'%(m[1] or '',{'fire':'fire_resting_mid','impact':'impact_resting'}[m[2]],m[3] or ''),c.strip())
def reach(f):
    import struct, fx2_place as FP; e=next(x for x in FP.emitters(f) if x['name'].strip()=='center_fill'); far,start,speed=(struct.unpack_from('<f',e['raw'],k)[0] for k in(88,104,180)); assert 40<speed<80 and 5<far<80,(f,far,speed); return speed*100,(far-start)/speed
def flown(w,v,l):
    for k in range(int(w[39])): w[48+10*k]='%.4g'%(v*.95*l*float(w[40+10*k]))
    w[18]=w[19]='%g'%v; return w
def carried(x,y,f):
    a,b=x[0].split(' '),y[0].split(' '); v,l=reach(f); a[7]='%d'%__import__('math').ceil(float(a[7])/float(a[8])*.9*l); a[8],a[9]='%.4g'%(.9*l),'%.4g'%l; a[10:16]=b[10:16]; return [' '.join(flown(a,v,l)),*x[1:]]
STREAM=('smoke_wispy','fire_smoke_burst')
def places():
    os.chdir(R+'out'); import numpy as np, clip_links as CL, char_skel as K, fx2_dragon as Q; S=K.load(glob.glob(Q.D+'_cmn/*.cskl')[0]); H=K.world(K.mats(S['scale'][None],S['quat'][None],S['trans'][None]),S['parent'])[0][S['name'].index('c5120_head')]; L=[]
    for b in CL.fires('c5120_bluedragon'):
        c=b['clip']; (t0,l),(l0,ll),(d0,dl)=b['breath'],b['light'],b['hurt']; h,w,li=Q.poses(str(c)); r=[]
        for t in np.arange(t0,max(t0+l,l0+ll,d0+dl)+.1,.1):
            i=min(len(h)-1,int(round(t*30))); M=H@np.linalg.inv(h[i]); u=lambda p:(M@np.append(np.asarray(p)[:3],1))[:3]; a=u(h[i][:3,3]); y=u(li[i]@np.array([0,0,-16.,1]))-a; y/=np.linalg.norm(y); V=lambda v:'%.4g %.4g %.4g'%(v[0],v[2],v[1]); r.append('%.4g %s %s %s'%(t,V(y),V(u(li[i][:3,3])*100),V(u(w[i][:3,3])*100)))
        L.append('A c5120 %s %.4g %.4g %s %.4g %.4g %.4g %.4g %s %d '%(c,t0,l,'scene_'+b['fx'],l0,ll,d0,dl,'%.4g %.4g %.4g'%(H[0,3]*100,H[2,3]*100,H[1,3]*100),len(r))+' '.join(r))
    for k,(f,(room,_)) in enumerate(Q.IM.items()):
        W=CL.Rooms('%s_00_00/%s/_cmn/%s.cgpr'%(room[:6],room,room)); L+=['I %d %.1f %.1f %.1f'%(5120+k,t[9]*100,t[11]*100,t[10]*100) for T_ in W.T.values() for x in T_ if W.fx(x)==f for t in [W.place(x)[0]]]
    f=D+'scene_Boletaria.txt'; A=rd(f); n=A.index(MARK[0]) if MARK[0] in A else len(A); z=A.index(MARK[1])+1 if MARK[1] in A else len(A); wr(f,[*[l for l in A[:n] if l.strip()],MARK[0],*L,MARK[1],*[l for l in A[z:] if l.strip()]]); print('breaths',sum(l[0]=='A' for l in L),'burning spots',sum(l[0]=='I' for l in L))
def fresh():
    K=set()
    for f in('fxg_scene.txt','fxg_impact.txt'):
        for c,b in blocks(rd(D+f)).items():
            if 'blue_dragon' in c: K|={key(c.split(' ')[1],y[0].split(' ')) for y in layers(b)}
    for t in LAMPS:
        L=rd(D+t); q=[l for l in L if l.split(' ')[1:2]==[] or l.split(' ')[1] not in K]
        if len(q)<len(L): wr(D+t,q)
def main():
    shutil.rmtree(T,ignore_errors=True); os.makedirs(T); V,DR=F._ondragon(); assert len(DR.FI)==6 and len(DR.IM)==2; W=[*DR.FI,*DR.IM]; old={}
    for f in('gameplay_fx.json','axes.json','follow.json','models.json','dragon_real.json','dragon_ground.json'): old[f]=open(X+f,'rb').read() if os.path.exists(X+f) else None
    fresh()
    for f in FILES: shutil.copyfile(D+f,T+f)
    os.path.exists(X+'drawn_share.json') or F.keep(X+'drawn_share.json',{}); os.path.exists(X+'used_tex.json') or F.keep(X+'used_tex.json',[]); F.sim(*W); F.D=T; stream(DR.FI); ground(DR); F.blaze(); F.D=D
    for f,b in old.items():
        if b is not None: open(X+f,'wb').write(b)
    red={**blocks(rd(D+'fxg_scene.txt')),**blocks(rd(D+'fxg_impact.txt'))}; rows={f:{l.split(' ')[1]:l for l in rd(D+f) if len(l.split(' '))>2} for f in LAMPS}; got={f:{l.split(' ')[1]:l for l in rd(T+f) if len(l.split(' '))>2} for f in LAMPS}; add={f:{} for f in LAMPS}; n=0
    for f in('fxg_scene.txt','fxg_impact.txt'):
        out=[]
        for c,b in blocks(rd(T+f)).items():
            if 'blue_dragon' not in c: continue
            a=like(c); A=layers(next(v for k,v in red.items() if k.split(' ')[1]==a.split(' ')[1])); B=layers(b); assert [x[0].split(' ')[1] for x in A]==[x[0].split(' ')[1] for x in B],(c,[x[0].split(' ')[1] for x in A],[x[0].split(' ')[1] for x in B]); out.append(c)
            for x,y in zip(A,B):
                if f=='fxg_scene.txt' and x[0].split(' ')[1].startswith(STREAM): y=carried(x,y,c.split(':scene_')[1].split(' ')[0])
                own={l.split(' ')[0]:l for l in y[1:]}; y=[y[0]]+[own.pop(l.split(' ')[0],l) for l in x[1:]]+[l for l in y[1:] if l.split(' ')[0] in own]
                out+=y; p,q=key(a.split(' ')[1],x[0].split(' ')),key(c.split(' ')[1],y[0].split(' ')); n+=1
                for t in LAMPS:
                    v=got[t].get(q) if q in got[t] and q not in rows[t] else None
                    if v is None and p in rows[t]: v=rows[t][p].split(' '); v[1]=q; v=' '.join(v)
                    if v: add[t][q]=v
        K=[]; on=True
        for l in rd(D+f):
            if l[:2] in('C ','K ','F '): on='blue_dragon' not in l
            if on: K.append(l)
        if f=='fxg_impact.txt': K=F._passing(K)
        else:
            c=''
            for i,l in enumerate(K):
                w=l.split(' ')
                if w[0]=='C': c=w[1]
                elif w[0]=='E' and c.startswith('g:scene_red_dragon_fire_') and w[1].startswith(STREAM): K[i]=' '.join(flown(w,*reach(c[8:])))
        while K and not K[-1].strip(): K.pop()
        wr(D+f,K+out)
    for t in LAMPS: wr(D+t,[l for l in rd(D+t) if l.split(' ')[1:2]==[] or l.split(' ')[1] not in add[t]]+list(add[t].values()))
    wr(D+'fxframe.txt',[l for l in rd(D+'fxframe.txt') if not l.startswith('W blue_dragon_fire_')]+[l for l in rd(T+'fxframe.txt') if l.startswith('W blue_dragon_fire_')]); places()
    for f in('fxmore.txt','fxg_all.txt'):
        L=rd(D+f); q=[l for l in L if not re.match(r'gen \S+ blue_dragon_breath_.* blue_dragon_fire_\w+$',l)]
        if len(q)<len(L): open(D+f,'w',encoding='utf8',newline='\n').write('\n'.join(q)); print('fires of the head taken out of',f,len(L)-len(q))
    shutil.rmtree(T,ignore_errors=True); print('layers',n,{t:len(v) for t,v in add.items()})
if __name__=='__main__': main()
