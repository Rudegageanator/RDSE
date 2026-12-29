import sys,os,re,glob,json,struct,zlib,base64
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np, char_anim as A, char_skel as K, head_shapes as H
D='E:/DemonsSouls/data/'; AN=D+'animations/characters/'; TX=D+'text/characters/'; R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'NexusUE/Content/Ds/Data/face_anim.json'
def b64(a): return base64.b64encode(zlib.compress(np.ascontiguousarray(a).tobytes(),9)).decode()
def float_names(sk,F):
    b=sk['raw']; i=b.index(sk['path'][0].encode()+b'\0'); t=b[i:].split(b'\0')[sk['n']:]; k=0
    while k<len(t) and not t[k]: k+=1
    nm=[x.decode('latin1') for x in t[k:k+F]]
    if len(nm)!=F or b.find(struct.pack('<%dI'%F,*[H.SH(x) for x in nm]))<0: raise ValueError('float channel names not proven')
    return nm
def mask(path):
    ch=set(); inc=[]; exh=[]; exj=[]
    for l in open(path,encoding='latin1').read().split('\n'):
        p=l.strip().split(',')
        if len(p)<3: continue
        if p[0]=='IncludeUserChannel': ch.add(p[2].split('.',1)[1])
        elif p[0]=='IncludeHierarchy': inc.append(p[2])
        elif p[0]=='ExcludeHierarchy': exh.append(p[2])
        elif p[0]=='ExcludeJoint': exj.append(p[2])
    return dict(ch=ch,inc=inc,exh=exh,exj=exj,file=path[len(D):])
def bones_of(sk,ms):
    low={n.lower():i for i,n in enumerate(sk['name'])}; kids={}
    for i,p in enumerate(sk['parent']): kids.setdefault(p,[]).append(i)
    def tree(i):
        out=[i]
        for c in kids.get(i,[]): out+=tree(c)
        return out
    s=set()
    for m in ms:
        for n in m['inc']:
            if n.lower() in low: s|=set(tree(low[n.lower()]))
        for n in m['exh']:
            if n.lower() in low: s-=set(tree(low[n.lower()]))
        for n in m['exj']:
            if n.lower() in low: s.discard(low[n.lower()])
    return s
def masks_for(c,group):
    f=lambda n:TX+c+'/'+n+'.txt'
    own=[x for x in (f(c+'_emoteface_blendmask_face'),f(c+'_blendmask_face')) if os.path.exists(x)]
    if c=='c0000_main':
        n={'talk':'c0000_main_blendmask_talk_and_face','idle':'c0000_main_blendmask_npc_idle_face'}.get(group,'c0000_main_blendmask_emote_face'); return [mask(f(n))]
    L=[mask(own[0] if own else TX+'common/blendmask_face.txt')]
    if group in('talk','idle') and os.path.exists(f(c+'_blendmask_talk')): L.append(mask(f(c+'_blendmask_talk')))
    if not L[0]['ch']: L.append(dict(mask(TX+'common/blendmask_face.txt'),inc=[],exh=[],exj=[]))
    return L
def main():
    files=sorted(f.replace('\\','/') for f in glob.glob(AN+'*/animation/**/*_face.cani',recursive=True))
    SK={}; out=dict(note=''.split('\n\n')[0],skel={},clips={},voice={},idle={},emote={},dup_voice={},bad=[])
    for f in files:
        rel=f[len(AN):]; c=rel.split('/')[0]; cs=c.split('_')[0]; name=os.path.basename(f)[:-5]; parts=[p for p in rel.split('/')[2:-1] if p!='_cmn']
        group='talk' if parts[:1]==['dialogue'] and re.match(r'v\d{9}',name) else 'idle' if parts[:1]==['dialogue'] else 'emote'
        try:
            if c not in SK:
                sk=K.load(glob.glob(AN+c+'/_cmn/*.cskl')[0]); SK[c]=sk; sk['floats']=None
            sk=SK[c]; a=A.load(f)
            if a['quat'].shape[1]!=sk['n']: raise A.Unknown('tracks %d, skeleton %d'%(a['quat'].shape[1],sk['n']))
            F=a['floats'].shape[1]
            if F and sk['floats'] is None: sk['floats']=float_names(sk,F)
            if F and len(sk['floats'])!=F: raise A.Unknown('float count')
        except Exception as e: out['bad'].append([rel,repr(e)[:120]]); continue
        if cs not in out['skel']:
            out['skel'][cs]=dict(file=glob.glob(AN+c+'/_cmn/*.cskl')[0].replace('\\','/')[len(D):],bones=sk['name'],parent=sk['parent'],
                ref=np.c_[sk['trans'],sk['quat']].round(6).tolist(),floats=sk['floats'] or [])
        ms=masks_for(c,group); chn=set().union(*[m['ch'] for m in ms]); bs=bones_of(sk,ms)
        Fv=a['floats']; ch=[k for k,n in enumerate(sk['floats'] or []) if n in chn and np.abs(Fv[:,k]).max()>1e-4]
        q=a['quat']/np.linalg.norm(a['quat'],axis=2,keepdims=True); t=a['trans']
        for fr in range(1,a['n']):
            flip=(q[fr]*q[fr-1]).sum(1)<0; q[fr,flip]*=-1
        moved=[j for j in sorted(bs) if np.ptp(q[:,j],0).max()>1e-4 or np.ptp(t[:,j],0).max()>1e-5]
        lo=Fv[:,ch].min(0) if ch else np.zeros(0); hi=Fv[:,ch].max(0) if ch else np.zeros(0); sp=np.where(hi-lo>1e-9,hi-lo,1)
        w=np.round((Fv[:,ch]-lo)/sp*255).clip(0,255).astype('<u1') if ch else np.zeros((a['n'],0),'<u1')
        key='%s/%s'%(cs,'/'.join(parts+[name]))
        out['clips'][key]=dict(s=cs,fps=a['fps'],n=a['n'],ch=ch,lo=lo.round(5).tolist(),hi=hi.round(5).tolist(),w=b64(np.diff(w.T,axis=1,prepend=0).astype('<u1')),b=moved,
            q=b64(np.diff(np.round(q[:,moved]*32767).astype('<i2').transpose(1,2,0),axis=2,prepend=0).astype('<i2')),t=b64(t[:,moved].astype('<f4').transpose(1,2,0)),mask=[m['file'] for m in ms],src=rel)
        if group=='talk':
            v=name[:-5]
            if v in out['voice']: out['dup_voice'].setdefault(v,[out['voice'][v]]).append(key)
            else: out['voice'][v]=key
        elif group=='idle': out['idle']['%s/%s'%(cs,'/'.join(parts[1:]) or cs)]=key
        else: out['emote']['%s/%s'%(cs,name[:-5])]=key
    s=json.dumps(out,separators=(',',':')); open(OUT,'w',encoding='utf8').write(s)
    T=json.load(open(R+'NexusUE/Content/Ds/Data/talk.json',encoding='utf8'))['lines']; ws={w[0][:-4] for v in T.values() for w in v['w']}
    print(len(files),'face files,',len(out['clips']),'clips,',len(out['bad']),'bad;',len(out['voice']),'voice faces,',len(out['idle']),'idle,',len(out['emote']),'emote;',len(s)>>20,'MB')
    print('talk.json voices',len(ws),'with a face',len(ws&set(out['voice'])),'without e.g.',sorted(ws-set(out['voice']))[:12])
    print('voice names in two folders',len(out['dup_voice']),list(out['dup_voice'].items())[:3]); print('bad',out['bad'][:10])
    for cs,k in out['skel'].items(): print(' skeleton',cs,len(k['bones']),'bones',len(k['floats']),'channels')
if __name__=='__main__': main()
