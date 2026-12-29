import os,re,glob,struct,sys
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'tools',R+'out']; D=R+'NexusUE/Content/Ds/Data/'; O='E:/DemonsSouls/data/other/scripts/cp11/characters/_cmn/'
def fnv(s,h=0x811c9dc5):
    for c in s.upper().encode(): h=((h^c)*0x01000193)&0xffffffff
    return h
READY=0xa606db74
def curve(pl):
    i=pl.find(b'glowOff'); q=pl[i+7:]; j=q.find(bytes.fromhex('a40dd9a6'))
    if j<0:
        m=q.find(bytes.fromhex('6af947d104')); return (1.,[(0.,struct.unpack_from('<f',q,m+5)[0])]) if m>=0 else None
    j+=4; L=q[j]; j+=1
    if L>127: L=(L&127)|q[j]<<7; j+=1
    n,=struct.unpack_from('<I',q,j+3); o=j+7
    if not 0<n<64 or o+24*n>len(q): return None
    K=[struct.unpack_from('<2f',q,o+24*z) for z in range(n)]; e=q[o+24*n:]; m=e.find(bytes.fromhex('118e522804')); return (struct.unpack_from('<f',e,m+5)[0] if m>=0 else 1.),K
def prefab(f,weapon=False):
    import brk_props as BP
    b=open(f,'rb').read()
    if b'glowOff' not in b: return {}
    T=BP.tree(f); N={}; o={}; sw={}
    for m in re.finditer(rb'[A-Za-z0-9_\-]{5,}',b):
        for i in range(m.start()-1,m.end()-5):
            L=b[i]
            if 4<L<100 and i+1+L<=m.end(): s=b[i+1:i+1+L].decode(); N.setdefault(fnv(s),s)
    for x in T:
        if (x.n=='enemy_weapon')!=weapon: continue
        for k in x.c:
            for part,ev,g,m,pl in k.links():
                if part or b'glowOff' not in pl: continue
                c=curve(pl)
                if not c: continue
                if ev==READY: o['begin']=c
                elif ev in N: o[N[ev]]=c
                else: sw.setdefault(k.g,[]).append(c)
    if sw:
        for x in T:
            for k in x.c:
                for part,ev,g,m,pl in k.links():
                    if part or g not in sw or ev not in N: continue
                    s=N[ev]; up=s.endswith('_start')
                    for c in sw[g]:
                        if (c[1][-1][1]<c[1][0][1])==up: o.setdefault(s,c)
    return o
def main():
    os.chdir(R+'out'); G={}; rows=[]; had=set()
    for f in sorted(glob.glob(O+'c[0-9][0-9][0-9][0-9]_*.cgpr')):
        for e,c in prefab(f).items(): G.setdefault(os.path.basename(f)[:5],{}).setdefault(e,c)
        for e,c in prefab(f,True).items(): G.setdefault(os.path.basename(f)[:5]+':w',{}).setdefault('DeathBegin' if e.endswith('DropWeapon') else e,c)
    for m in sorted(G):
        for e in sorted(G[m]): s,K=G[m][e]; rows.append('glow %s %s %g %s'%(m,e,s,' '.join('%.4g %.4g'%z for z in K)))
    for f in('fxmore.txt','fxg_tk.txt','fxg_all.txt'):
        if os.path.exists(D+f): had|={tuple(l.split()[1:3]+l.split()[5:6]) for l in open(D+f,encoding='utf8',errors='replace') if l[:4]=='say '}
    import caws_events as AN; n=0; W='E:/DemonsSouls/data/characters/'
    dirs=sorted({os.path.basename(d) for r in(W,'E:/DemonsSouls/data/other/characters/','E:/DemonsSouls/data/models/characters/') if os.path.isdir(r) for d in glob.glob(r+'c[0-9]*')})
    for ch in dirs:
        m=ch[:5]; want=(set(G.get(m,{}))|set(G.get(m+':w',{})))-{'begin','StartingOffDead','DeathBegin'}
        if not want: continue
        try: E=AN.events(ch)[2]
        except Exception as x: print('no clips read of',ch,repr(x)[:100]); continue
        for (cf,st),evs in sorted(E.items()):
            z=re.match(r'a(\d\d)_(\d{4})$',cf)
            if not z: continue
            key=int(z[1])*10000+int(z[2])
            for t,en,a,x in evs:
                ms=[q for q in(x.get('msg') or []) if isinstance(q,str)]
                if not ms or not want&set(ms) or (m,str(key),ms[0]) in had: continue
                ln=x.get('2d49c7d4') or 0; r='say %s %d %g %g %s %s'%(m,key,t,ln if len(ms)>1 else 0,ms[0],ms[1] if len(ms)>1 else '-')
                if r not in rows: rows.append(r); n+=1
    assert len([r for r in rows if r[:5]=='glow '])>100,'the glow of the creatures could not be read'
    open(D+'glow.txt','w',encoding='utf8',newline='\n').write('\n'.join(rows)+'\n'); print('creatures',len(G),'calls',sum(map(len,G.values())),'moves that call',n)
if __name__=='__main__': main()
