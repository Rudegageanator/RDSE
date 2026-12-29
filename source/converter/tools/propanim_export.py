import sys,os,re,glob,json,struct
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, cgpr, char_skel as K, char_anim as A, char_mesh as C, char_export as X, enemy_export as EX, bol_scene as S
D='E:/DemonsSouls/data/'; R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'export_propanim/'; JS=R+'NexusUE/Content/Ds/Data/prop_anim.json'
ANIM='3e297fd1'; GRAPH='fd89e341'; MESH='fae88582'; T=bytes.fromhex('bbab82ad30')
def idle(clip): n=os.path.basename(clip)[:-5]; return 'idle' in n.lower() or n in('tree_breaking','tree_broken') or n.startswith('vfx_flag') or n.startswith('t2_firebowl_hanging_01_')
def strings(b,p,z,ext): return [m.decode() for m in re.findall(rb'\$/[ -~]*?\.'+ext.encode(),b[p:p+z])]
def caws_clips(path):
    f=D+'other/'+path[2:].replace('/****/','/_cmn/')
    if not os.path.exists(f): return []
    return [x for x in dict.fromkeys(strings(open(f,'rb').read(),0,10**9,'cani'))]
def room_props(f):
    b=open(f,'rb').read()
    if b'.cani' not in b and b'.caws' not in b: return []
    c,e,_=cgpr.entities(b); out=[]
    def xf(i):
        while i>=0:
            for k in e[i][2]:
                h,p,z=c[k]; q=b.find(T,p,p+z)
                if q>=0: return struct.unpack_from('<12f',b,q+5)
            i=e[i][3]
        return None
    for i,(name,fl,ix,par) in enumerate(e):
        cm=None; clips=[]; how=None
        for k in ix:
            h,p,z=c[k]
            if h==MESH: cm=(strings(b,p,z,'cmdl') or [cm])[0]
            elif h==ANIM: clips+=strings(b,p,z,'cani'); how=how or 'clip'
            elif h==GRAPH:
                for g in strings(b,p,z,'caws'): clips+=caws_clips(g); how=how or 'graph'
        clips=[x for x in clips if idle(x)]
        if cm and clips and cm.startswith(('$/props/','$/levels/')): t=xf(i); out.append(dict(entity=name,model=cm,clips=clips,how=how,t=t))
    return out
def stem(p): return re.sub(r'_[0-9a-f]{8}$','',p.split('/')[-1].rsplit('.',1)[0]).lower()
def scenes():
    L=[]
    for f in sorted(glob.glob(R+'export*/scene.json')):
        ex=os.path.basename(os.path.dirname(f)); s=json.load(open(f)); I=s['inst']; I=I if isinstance(I,list) else list(I.values())
        re_=json.load(open(os.path.dirname(f)+'/reused.json')) if os.path.exists(os.path.dirname(f)+'/reused.json') else {}
        for x in I:
            if 'x' in x: continue
            L.append((ex,x['r'],x['m'],x['t'],re_.get('meshes',{}).get(x['m'],x['m']) if x.get('bol') else x['m']))
    return L
def skel(f):
    b=open(f,'rb').read(); n=struct.unpack_from('<H',b,16)[0]; ol,_,oi=struct.unpack_from('<3I',b,0x20)
    L=np.frombuffer(b,'<f4',n*12,ol).reshape(n,12).astype(float); IB=np.frombuffer(b,'<f4',n*12,oi).reshape(n,3,4).astype(float)
    for m in re.finditer(rb'\|[ -~]+?\0',b):
        path=[x.decode('latin1') for x in b[m.start():].split(b'\0')[:n]]
        if all(x.startswith('|') for x in path) and len(path)==n: break
    else: raise ValueError('no bone paths in '+f)
    ix={x:k for k,x in enumerate(path)}; par=[ix.get(x.rsplit('|',1)[0],-1) for x in path]
    if any(p>=k for k,p in enumerate(par)): raise ValueError('bone order '+f)
    return dict(n=n,path=path,name=[x.rsplit('|',1)[1] for x in path],parent=par,scale=L[:,:3],quat=L[:,4:8],trans=L[:,8:11],ibm=IB,raw=b)
def skeleton_for(cm,m,clip):
    d=os.path.dirname(D+'animations/'+cm[2:].replace('/****/','/_cmn/'))
    a=A.load(D+'animations/'+clip[2:].replace('/****/','/_cmn/')); nb=a['quat'].shape[1]; need=int(m['bi'][m['bw']>0].max())+1
    L=[f for f in glob.glob(os.path.dirname(d)+'/**/*.cskl',recursive=True)]
    L.sort(key=lambda f:(os.path.basename(f)[:-5]!=stem(cm),len(f)))
    for f in L:
        try: k=skel(f)
        except Exception: continue
        if k['n']==nb and k['n']>=need: return k,f
    raise ValueError('no skeleton with %d bones for %s'%(nb,cm))
def key_of(cm): return re.sub(r'[^a-z0-9_]','_',stem(cm))
def export(key,cm,clips,want_glb):
    import b12_scene as B12
    f=S.res(cm,'models'); g,mats,_=B12.model(f)
    if not g: raise ValueError('no mesh in '+cm)
    gf=S.res(g,'models'); gf=gf if os.path.exists(gf) else (glob.glob(gf[:-5].replace('_instalod0','')+'*.cmsh') or [gf])[0]
    try: m=C.read(gf)
    except (ValueError,OSError,struct.error):
        alt=re.sub(r'_[0-9a-f]{8}(\.cmsh)$',r'\1',gf); m=C.read(alt); gf=alt
    if 'bi' not in m: raise ValueError('mesh not skinned '+gf)
    for n,*_ in m['subs']:
        if n not in mats: k=[x for x in mats if x.endswith(n) or n.endswith(x)]; mats[n]=mats[k[0]] if k else '$/unknown/'+n+'.cmat'
    SK,sf=skeleton_for(cm,m,clips[0]); X.SK=SK; X.N=SK['name']; X.PAR=SK['parent']; IB=np.zeros((SK['n'],4,4)); IB[:,:3]=SK['ibm']; IB[:,3,3]=1; X.IB=IB
    keep=list(range(SK['n'])); out={}; info=dict(model=cm,mesh=gf[len(D):],skeleton=sf.replace('\\','/')[len(D):],bones=SK['n'],clips={})
    sl={a:X.mname(b) for a,b in mats.items()}
    if want_glb:
        os.makedirs(OUT+key,exist_ok=True); X.build(OUT+key+'/SK_%s.glb'%key,[(key,m,mats,np.zeros(len(m['pos']),bool))],keep)
    for c in dict.fromkeys(clips):
        a=A.load(D+'animations/'+c[2:].replace('/****/','/_cmn/'))
        if a['quat'].shape[1]!=SK['n']: info.setdefault('bad',[]).append('%s: %d tracks'%(c,a['quat'].shape[1])); continue
        n='A_'+re.sub(r'[^A-Za-z0-9_]','_',os.path.basename(c)[:-5])
        if want_glb: EX.build_anim(OUT+key+'/%s.glb'%n,keep,n,a)
        info['clips'][n]=dict(src=c,seconds=round((a['n']-1)/a['fps'],4),frames=a['n'])
    info['slots']=sorted(set(sl.values())); return info
def main(*arg):
    want_glb='list' not in arg; P=[]
    for f in sorted(glob.glob(D+'other/scripts/worlds/*/*/_cmn/*.cgpr')+glob.glob(D+'other/scripts/worlds/*/_cmn/*.cgpr')):
        f=f.replace('\\','/'); r=os.path.basename(f)[:-5]
        try: P+=[dict(x,room=r) for x in room_props(f)]
        except Exception as e: print('  room',r,repr(e)[:100])
    SC=scenes(); by={}
    for ex,r,mn,t,ue in SC: by.setdefault(r,[]).append((ex,mn,t,ue))
    props={}; inst=[]; miss=[]
    for p in P:
        if p['t'] is None: miss.append((p['room'],p['entity'],'no place')); continue
        k=key_of(p['model']); pt=np.array(p['t'][9:12])
        hit=[(np.abs(np.array(t[9:12])-pt).max(),ex,mn,t,ue) for ex,mn,t,ue in by.get(p['room'],[]) if stem(mn)==stem(p['model']) or stem(mn).startswith(stem(p['model']))]
        hit=[h for h in hit if h[0]<0.02]
        if not hit: miss.append((p['room'],p['entity'],stem(p['model']))); continue
        if k not in props: props[k]=dict(model=p['model'],clips=[])
        for c in p['clips']:
            if c not in props[k]['clips']: props[k]['clips'].append(c)
        first='A_'+re.sub(r'[^A-Za-z0-9_]','_',os.path.basename(p['clips'][0])[:-5])
        for d,ex,mn,t,ue in sorted(hit,key=lambda h:h[0])[:1]:
            inst.append([round(t[9]*100,2),round(t[11]*100,2),round(t[10]*100,2),ue,k,first,p['room'],p['how']])
    done={}; bad={}
    for k,v in sorted(props.items()):
        try: done[k]=export(k,v['model'],v['clips'],want_glb); print(k,list(done[k]['clips']),done[k]['bones'],'bones',flush=True)
        except Exception as e: bad[k]=repr(e)[:200]; print('BAD',k,bad[k])
    inst=[x for x in inst if x[4] in done and x[5] in done[x[4]]['clips']]
    J=dict(note=''.split('\n\n')[0],rule='',props={k:dict(mesh='/Game/Ds/prop/%s/SK_%s.SK_%s'%(k,k,k),clips={n:dict(path='/Game/Ds/prop/%s/%s.%s'%(k,n,n),**c) for n,c in v['clips'].items()},
        **{('source_mesh' if a=='mesh' else a):b for a,b in v.items() if a!='clips'}) for k,v in done.items()},inst=inst,bad=bad,not_placed=miss[:400])
    json.dump(J,open(JS,'w',encoding='utf8'),indent=0)
    print(len(P),'animated entities,',len(inst),'placed in the port,',len(miss),'not found,',len(done),'props,',len(bad),'bad')
    import collections; print(collections.Counter(x[4] for x in inst).most_common(40)); print('not found e.g.',collections.Counter(m[2] for m in miss).most_common(20))
if __name__=='__main__': main(*sys.argv[1:])
