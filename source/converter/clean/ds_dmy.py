import sys,os,json,struct,math
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','tools'))
import numpy as np
import flver_dmy
R='E:/DemonsSouls/source/nexus_ue/'; OUT=R+'NexusUE/Content/Ds/Data/'; CL=os.environ.get('DS_CLEANED',R+'NexusUE/Content/Clean/')
if os.environ.get('DS_PATCH'): CL=os.path.dirname(os.environ['DS_PATCH'].rstrip('/'))+'/Clean/'
def rot(q,v):
    u=q[:3]; return v+2*np.cross(u,np.cross(u,v)+q[3]*v)
def mul(a,b):
    return np.array([*(a[3]*b[:3]+b[3]*a[:3]+np.cross(a[:3],b[:3])),a[3]*b[3]-a[:3]@b[:3]])
def skeleton(c):
    b=open(CL+c+'.dsb','rb').read(1<<20); n=struct.unpack_from('<I',b,4)[0]; o=24; W=[]; N={}
    for i in range(n):
        k=struct.unpack_from('<H',b,o)[0]; name=b[o+2:o+2+k].decode().lower(); v=struct.unpack_from('<i10f',b,o+2+k); o+=2+k+44; q,p=np.array(v[1:5]),np.array(v[5:8])
        if v[0]>=0: P=W[v[0]]; q,p=mul(P[0],q),P[1]+rot(P[0],p)
        W.append((q,p)); N[name]=p
    return N
U=lambda p:np.array([-p[0]*100,p[2]*100,p[1]*100])
def one(c):
    S=skeleton(c); D,old=flver_dmy.load(c); names={k:flver_dmy.bone_name(k,c) for k in old}; O={}; lost=set(); off=[]
    for k,q in names.items():
        q2=next((x for x in (q,c+'_'+q,q.replace('_','')) if x in S),None); names[k]=q2
        if q2: off.append((float(np.abs(S[q2]-U(old[k])).max()),q2))
    for ref,par,at,p in D:
        if ref>=200: continue
        b=at or par; q=names.get(b)
        if not q and names.get(par): b,q=par,names[par]
        if not q: lost.add(b); continue
        w=U(p)+S[q]-U(old[b]); O.setdefault(str(ref),[q]+[round(float(x),1) for x in w])
    off.sort(reverse=True); return O,lost,off
def main():
    G=json.load(open(OUT+'game.json',encoding='utf8')) if os.path.exists(OUT+'game.json') else json.load(open(os.environ['DS_PATCH'].rstrip('/')+'/Data/game.json',encoding='utf8'))
    need={}
    for m in G['maps'].values():
        for e in m['enemies']:
            c=e['n'][:5]; r=G['npc'].get(str(e['npc']))
            if c!='c0000' and r: need.setdefault(c,set()).add(str(r['var']))
    have={}; D={}; n=0
    for f in(OUT+'dmy.json',(os.environ.get('DS_PATCH') or '').rstrip('/')+'/Data/dmy.json'):
        if not have and os.path.exists(f): have=json.load(open(f,encoding='utf8'))
    for c in sorted(need):
        if have.get(c) or not os.path.exists(CL+c+'.dsb'): continue
        try: O,lost,off=one(c)
        except FileNotFoundError: print(c,'no old model'); continue
        if not O: print(c,'no points'); continue
        B={}
        for v in need[c]: B.update(G['nbeh'].get(str(int(v)//1000*1000)) or {}); B.update(G['nbeh'].get(v) or {})
        ask={int(x) for b in B.values() if b[2]==0 for h in (G['atk'].get(str(b[0])) or {}).get('h',[]) for x in h[1:] if x>=0}; miss=sorted(x for x in ask if str(x) not in O)
        D[c]=O; n+=1; print(c,len(O),'points, asked',len(ask),'not there',miss,'lost bones',[ascii(x) for x in sorted(map(str,lost))[:4]],'offset',[(round(a),ascii(b)) for a,b in off[:2]],round(off[len(off)//2][0],1) if off else '')
    json.dump(D,open(OUT+'dmy_more.json','w',encoding='utf8',newline='\n'),separators=(',',':')); print('hit points for %d creatures more'%n)
    if n<20: sys.exit(1)
main()
