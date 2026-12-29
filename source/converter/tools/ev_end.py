import sys,os,re,struct,collections; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import snd_build as SB, caws_events as CE
KIND={'bb7ee083':0,'87912ae8':1,'61a5ea15':2}
F={'2d49c7d4':'Duration','3278baae':'MaxLifeTime','4cde7cc5':'MinimumLifetime','9dd94a77':'AutoDestroyLights','dbe38d9f':'Manage'}
def _vals(q): return {F.get(k,k):(round(struct.unpack('<f',v)[0],4) if len(v)==4 else v[0] if len(v)==1 else None) for k,v in q.items()}
def life(w,i):
    h,q=w.ob(i)
    if h=='cee531a3': return _vals(q)
    if h=='7426bc6e':
        for v in q.values():
            if v[:4].hex()=='cee531a3': z,p=SB.vi(v,4); return _vals(SB.props(v[p:p+z]))
    return None
def kind(w,i):
    h,q=w.ob(i)
    if h!='f82bbca4': return None
    d=q.get('054e88a7'); return KIND.get('%08x'%struct.unpack('<I',d)[0],0) if d else 0
def ends(n,M=None,w=None):
    if M is None: w,_,M=CE.events(n)
    r=[]
    for (k,s),v in M.items():
        for t,en,a,x in v:
            if not any(p[0].startswith(('$/particles','id:')) or p[0].endswith(('.cgpr','.cprt')) for p in a): continue
            L=None
            for o in x['objects']: L=L or life(w,o)
            r.append((k,s,t,round(x.get('2d49c7d4') or 0,4),kind(w,x['event']),L or {},a,en))
    return r
if __name__=='__main__':
    for z in sorted(ends(sys.argv[1]),key=lambda z:z[:4]):
        if len(sys.argv)<3 or re.search(sys.argv[2],z[0]+' '+' '.join(p[0] for p in z[6])): print('%-34s %7.3f +%.3f %-5s %s | %s | %s'%(z[0],z[2],z[3],{0:'free',1:'STOP',2:'KILL',None:'old'}[z[4]],' '.join('%s %g'%(k[:4]+k[-4:],v) for k,v in z[5].items() if v is not None and not(k in('Duration','MaxLifeTime') and v==-1) and not(k=='MinimumLifetime' and v==0) and not(k in('Manage','AutoDestroyLights') and v==1)),z[7],' '.join(p[0].split('/')[-1]+'@'+p[1] for p in z[6])))
