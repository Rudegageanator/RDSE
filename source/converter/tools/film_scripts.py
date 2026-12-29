import sys,os,json,shutil,glob
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']; os.chdir(R+'out'); import fx2_esm as S
SC='E:/DemonsSouls/data/other/scripts/cp11/characters/_cmn/'; DATA=R+'NexusUE/Content/Ds/Data/film.json'
def spawns(name):
    T,SU,V=S.graph(SC+name+'.cesm'); out=[]
    def on(x): return any(c[1]=='BaseState' and c[2].get('#9524daff')==1 for c in x.d) or any(c[1]=='BaseSwitch' for c in x.d)
    def walk(i,cond,seen):
        x=T[i]
        if i in seen or not on(x) and x.n!='null': return
        seen=seen|{i}
        for a in S.assets(x):
            if any(c[1]=='SpawnGameObject' for c in x.d): out.append((a.split('/')[-1].rsplit('.',1)[0],a.rsplit('.',1)[1],cond))
        sw=next((c[2]['Name'] for c in x.d if c[1]=='BaseSwitch'),None)
        for j,v in zip(SU[i],V[i]):
            if sw: walk(j,(sw.replace('character_part_',''),v),seen)
            else: walk(j,cond,seen)
    st=next(x.i for x in T if x.n=='Start'); walk(st,None,frozenset()); M={}
    for f,ext,c in out:
        k=(f,ext,c[0] if c else None); M.setdefault(k,[]).append(c[1] if c else None)
    return [(f,ext,(p,sorted(v)) if p else None) for (f,ext,p),v in M.items()]
def boxes(name):
    import struct; T=S.load(glob.glob('E:/DemonsSouls/data/other/particles/**/%s.cgpr'%name,recursive=True)[0]); out=[]
    U=lambda v:[v[0],v[2],v[1]]
    for x in T:
        g=next((c[2]['#f7642d1d'] for c in x.d if c[1]=='BaseGameProperties'),None); d=next((c[2] for c in x.d if c[1]=='BoxProjector'),None)
        if not g or not d: continue
        t=struct.unpack('<12f',bytes.fromhex(g['Transform'][4:])); s=g.get('Scale') or [1,1,1]; Z=t[6:9]
        c=[100*(t[9+i]-0.5*s[2]*Z[i]) for i in range(3)]
        out.append([os.path.basename(d['#e211bce2']['Material']).rsplit('.',1)[0],*s,*U(t[0:3]),*U(t[3:6]),*U(Z),*[round(v,3) for v in U(c)]])
    return out
if __name__=='__main__':
    if not os.path.exists(DATA+'.before_scripts'): shutil.copy(DATA,DATA+'.before_scripts')
    J=json.load(open(DATA,encoding='utf8')); n=0
    for k,f in J.items():
        if not isinstance(f,dict) or not f.get('fx'): continue
        new=[]
        for e in f['fx']:
            if not os.path.exists(SC+e[1]+'.cesm'): new.append(e); continue
            for g,ext,c in spawns(e[1]):
                q=list(e); q[1]=g if ext=='cprt' else 'decal:'+g; q[7]=[c[0],c[1]] if c else None; n+=1
                if ext=='cgpr': q=q[:15]+[boxes(g)]
                new.append(q)
                print(k,e[1],'->',q[1],c[0] if c else 'always',len(c[1]) if c else '')
        f['fx']=new
    json.dump(J,open(DATA+'.new','w'),separators=(',',':')); os.replace(DATA+'.new',DATA); print('lines',n)
