import sys,os,json,shutil,subprocess,collections
T='E:/DemonsSouls/source/nexus_ue/tools/'; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,T)
NAMES=json.load(open(T+'lv_names.json'))
WORLDS=[('Boletaria',['m02_02','m02_03']),('Stonefang',['m06_00','m06_01','m06_02']),('Latria',['m04_00','m04_01','m04_02']),('Storms',['m03_00','m03_01','m03_02','m03_03']),('Valley',['m05_00','m05_01','m05_02'])]
ORDER=[lv for _,l in WORLDS for lv in l]
LIVE=R+'NexusUE/Content/Ds/brk/'
def run(f,*s):
    t=open(T+f,encoding='utf8').read()
    for a,b in s: assert a in t,(f,a); t=t.replace(a,b)
    g={'__name__':f,'__file__':T+f}; exec(compile(t,f,'exec'),g); return g
FIXES=[
 ("o=struct.unpack('<3f',q.get('Offsets','PositionOffset'))","o=struct.unpack('<3f',q.get('Offsets','PositionOffset') or bytes(12))"),
 ("if q.get('Shape')[:4]==","if (q.get('Shape') or b'')[:4]=="),
 ("f=sl.get(q) or next(","f=sl.get(q) or sl.get(q.split(':')[-1]) or next("),
 ("    if used.min()<1 or used.max()>len(H): raise","    if used.max()>len(H): H,con=havok(ALT(a,s))\n    if used.min()<1 or used.max()>len(H): raise"),
]
def alt(a,s):
    import re
    n=re.sub(r'_[0-9a-f]{8}$','',s.split('/')[-1][:-5]); b=a.rsplit('/',1)[0]+'/'+n+'.chkt'; print('   Havok file',a.split('/')[-1],'has fewer bodies than',n,'has pieces -> using',n+'.chkt'); return b
def model_wide(path):
    import re; b=open(path,'rb').read(); mats={}
    for m in re.finditer(rb'\$/[ -~]*?\.cmat',b):
        h=b.rfind(b'\x3b\x12\x9f\x82',0,m.start()+1)
        if h<0 or m.start()-h>8: continue
        for ln in range(1,128):
            if b[h-ln-1]==ln and all(32<=c<127 for c in b[h-ln:h]): mats[b[h-ln:h].decode()]=m.group(0).decode(); break
    meshes=[m.group(0).decode() for m in re.finditer(rb'\$/[ -~]*?\.cmsh',b)]
    g=[x for x in meshes if not re.search('shadow|collision|occluder|proxy',x.split('/')[-1])]
    return (g[0] if g else None),mats,meshes
def earlier_dirs(lv):
    return [R+'export_bol/brk/',R+'export_b12/game/brk/']+[R+'export_%s/game/brk/'%q for q in ORDER[:ORDER.index(lv)]]
def part(lv):
    import bol_scene as B
    B.model=model_wide
    E_=R+'export_'+lv+'/'; OUT=E_+'game/brk/'; KEY=NAMES[lv]
    if os.path.isdir(OUT): shutil.rmtree(OUT)
    os.makedirs(OUT+'snd',exist_ok=True)
    sc=json.load(open(E_+'scene.json'))
    B.W=B.D+'other/scripts/worlds/'+lv+'_00_00/'
    rooms=list(dict.fromkeys(x['r'] for x in sc['inst']))
    B.ROOMS=[r for r in rooms if not r.endswith('_legacy_instances')]
    print(lv,KEY,B.W,'rooms',len(B.ROOMS),'left out',[r for r in rooms if r not in B.ROOMS])
    E=run('brk_export.py',("ROOT='E:/DemonsSouls/source/nexus_ue/export_bol/'; OUT=ROOT+'brk/'","ROOT='%s'; OUT=ROOT+'game/brk/'"%E_),*FIXES)
    E['ALT']=alt
    def names():
        Q=collections.defaultdict(list)
        for k,x in enumerate(E['SC']['inst']):
            if x['m'].startswith('o5165_plank_fence_havok'): continue
            Q[x['r'],x['n'],tuple(round(v,4) for v in x['t'])].append((x['m'],k))
        out={}
        for r in B.ROOMS:
            if not os.path.exists(E['path'](r)): continue
            for i,x in enumerate(E['tree'](E['path'](r))):
                for c in x.c:
                    if c.cls!=0x8285e8fa: continue
                    t,_=E['xform'](x)
                    if t is None: continue
                    q=Q.get((r,x.n,tuple(round(float(v),4) for v in t)))
                    if q: out[r,i]=q.pop(0)
        print('pieces of scene.json without an entity',sum(map(len,Q.values()))); return out
    E['scene_names']=names; E['main']()
    J=json.load(open(OUT+'brk.json'))
    if not J['places']:
        print('NO BREAKABLES',lv); json.dump(dict(kinds=[],models=[],places=[],sounds={}),open(OUT+'brk_%s.json'%KEY,'w')); json.dump([],open(OUT+'brk_tag.json','w')); return
    S=run('brk_sound.py',("export_bol/brk/","export_%s/game/brk/"%lv)); S['main']()
    rep=dict(new=[],same=[],live=[],different=[])
    for n,m in J['models'].items():
        if 'glb' not in m: continue
        f=OUT+m['glb']; src=next((d+m['glb'] for d in earlier_dirs(lv) if os.path.exists(d+m['glb'])),None); live=os.path.exists(LIVE+n+'/SK_'+n+'.uasset')
        if src and open(src,'rb').read()==open(f,'rb').read(): os.remove(f); rep['same'].append(n)
        elif src: rep['different'].append(n)
        elif live: os.remove(f); rep['live'].append(n)
        else: rep['new'].append(n)
    for w in os.listdir(OUT+'snd'):
        if os.path.exists(LIVE+'snd/'+w[:-4]+'.uasset') or any(os.path.exists(d+'snd/'+w) for d in earlier_dirs(lv)): os.remove(OUT+'snd/'+w)
    run('brk_port.py',("export_bol/brk/brk.json","export_%s/game/brk/brk.json"%lv),("export_bol/brk/sounds.json","export_%s/game/brk/sounds.json"%lv),("export_bol/scene.json","export_%s/scene.json"%lv),
        ("NexusUE/Content/Ds/Data/brk_Boletaria.json","export_%s/game/brk/brk_%s.json"%(lv,KEY)),("out/brk_tag.json","export_%s/game/brk/brk_tag.json"%lv))
    RE=json.load(open(E_+'reused.json'))['meshes']; I=sc['inst']; tag=json.load(open(OUT+'brk_tag.json'))
    for row,p in zip(tag,J['places']):
        a=I[p['wi']]; row+= [RE[a['m']].split('/')[-1] if a.get('bol') and a['m'] in RE else a['m'], int(bool(a.get('in11')))]
    json.dump(tag,open(OUT+'brk_tag.json','w'))
    rep.update(places=len(J['places']),kinds=len(J['kinds']),models=len(J['models']),skinned=sum('glb' in m for m in J['models'].values()),sounds_events=len(json.load(open(OUT+'sounds.json'))['events']),
               waves_new=len(os.listdir(OUT+'snd')),in11=sum(r[6] for r in tag),materials_new=J['materials_new'],rooms=sorted({p['r'] for p in J['places']}))
    json.dump(rep,open(OUT+'report.json','w'),indent=1); print('REPORT',lv,json.dumps(rep))
def merge():
    O=R+'out/merged_worlds_brk/'; os.makedirs(O,exist_ok=True); J=lambda p:json.load(open(p,encoding='utf8')); SUM={}
    for W,parts in WORLDS:
        live=R+'NexusUE/Content/Ds/Data/brk_%s.json'%W
        p=J(live) if os.path.exists(live) else dict(kinds=[],models=[],places=[],sounds={})
        SUM[W]=dict(start_places=len(p['places'])); tags=[]
        for lv in parts:
            f=R+'export_%s/game/brk/brk_%s.json'%(lv,NAMES[lv])
            if not os.path.exists(f): SUM[W][lv]='NOT MADE'; continue
            q=J(f); tg=J(R+'export_%s/game/brk/brk_tag.json'%lv)
            keep=[i for i,r in enumerate(tg) if not r[6]]; nw={i:k for k,i in enumerate(keep)}
            nk=len(p['kinds']); off=len(p['places']); ix={m['n']:i for i,m in enumerate(p['models'])}; mp=[]
            for m in q['models']:
                if m['n'] not in ix: ix[m['n']]=len(p['models']); p['models'].append(m)
                mp.append(ix[m['n']])
            p['kinds']+=q['kinds']
            p['places']+=[dict(q['places'][i],k=q['places'][i]['k']+nk,m=mp[q['places'][i]['m']] if q['places'][i]['m']>=0 else -1,l=[nw[v]+off for v in q['places'][i]['l'] if v in nw]) for i in keep]
            for k,v in q['sounds'].items():
                if k in p['sounds'] and p['sounds'][k]!=v: raise SystemExit('CLASH sound %s %s'%(W,k))
                p['sounds'][k]=v
            lvl='/Game/%s/%s'%(NAMES[lv],NAMES[lv]); rows=[[nw[i]+off,*tg[i][1:5],tg[i][5],lvl] for i in keep]; tags+=rows
            json.dump(rows,open(R+'export_%s/game/brk/brk_tag_joined.json'%lv,'w'))
            SUM[W][lv]=dict(offset=off,places=len(keep),in11_left_out=len(tg)-len(keep))
        SUM[W].update(places=len(p['places']),kinds=len(p['kinds']),models=len(p['models']),sounds=len(p['sounds']))
        json.dump(p,open(O+'brk_%s.json'%W,'w',encoding='utf8'),separators=(',',':')); json.dump(tags,open(O+'brk_tag_%s.json'%W,'w'))
    json.dump(SUM,open(O+'summary.json','w'),indent=1); print(json.dumps(SUM,indent=1))
if __name__=='__main__':
    a=sys.argv[1] if len(sys.argv)>1 else 'all'
    if a=='all':
        for lv in ORDER:
            r=subprocess.run([sys.executable,T+'lvb_brk.py',lv]); print('PART',lv,'exit',r.returncode)
        merge()
    elif a=='merge': merge()
    else: part(a)
