import json,re,collections
import lt_dump as L
B=L.B; R='E:/DemonsSouls/source/nexus_ue/'; L.CUT=4000
J=json.load(open(R+'export_bol/brk/brk.json',encoding='utf8')); PL=J['places']; out=[None]*len(PL); st=collections.Counter(); ex={}
def part(d):
    m=re.search(r'\*\*\*\*/(\w+)\.cprt',json.dumps(d,default=str)); return m and m[1]
for room in sorted({p['r'] for p in PL}):
    T=B.tree(L.files('worlds/m02_00_00_00/**/%s.cgpr'%room)[0])
    AT=collections.defaultdict(list)
    for x in T:
        try: t,_=B.xform(x)
        except Exception: t=None
        if t is None: continue
        for c in x.c:
            a,b,d=L.comp(c)
            if a in('Model','Asset','Physics','Destruction','Breakable') or 'cmdl' in json.dumps(d,default=str):
                for m in set(re.findall(r'(\w+)\.cmdl',json.dumps(d,default=str))): AT[m].append((t[9:12],x.i))
    def find(m,t):
        c=[(sum(abs(a-b) for a,b in zip(p_,t)),i) for p_,i in AT.get(m,[])]; return min(c) if c else (9e9,None)
    def kids(i):
        for k in T[i].ch: yield k; yield from kids(k)
    for q,p in enumerate(PL):
        if p['r']!=room: continue
        dd,i=min(find(p['b'],p['t'][9:12]),find(p['w'],p['t'][9:12]),key=lambda q:q[0])
        if dd>.05: st['no entity']+=1; ex.setdefault('no entity',(room,p['b'],p['w'],dd)); out[q]={}; continue
        path=[i]
        while T[path[-1]].p>=0: path.append(T[path[-1]].p)
        fire=magic=brk=None; bt=None; own=None
        for j in path:
            for k in [j,*kids(j)]:
                e=T[k]
                for c in e.c:
                    a,b,d=L.comp(c); s=json.dumps(d,default=str)
                    if a=='ParticleInstance':
                        f=part(d); row=(f,k,d)
                        if 'Fire Burn' in e.n: fire=fire or row
                        elif 'Magic Burn' in e.n: magic=magic or row
                        elif 'Destruction' in e.n: brk=brk or row
                        else: st['other '+e.n+' '+str(f)]+=1
            if fire or magic or brk: own=j; break
            if len([k for k in kids(j)])>40: break
        def c0(r):
            if not r: return None
            t,s=B.xform(T[r[1]]); return [r[0],[round(x,4) for x in t],[round(x,3) for x in s] if s else None]
        o=dict(fire=c0(fire),magic=c0(magic),brk=c0(brk)); out[q]=o; key=tuple((a,(o[a] or [None])[0]) for a in o); st[key]+=1; ex.setdefault(key,(room,q,path[:4],[T[k].n for k in path[:4]],own))
json.dump(dict(_notes='index = place of brk.json / brk_Boletaria.json; fire, magic, brk: effect, matrix (file axes, metres), scale',places=out),open(R+'export_fx2/scene_break.json','w'),separators=(',',':'))
for k,v in st.most_common(60): print(v,k,ex.get(k))
