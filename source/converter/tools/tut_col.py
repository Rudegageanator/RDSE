import sys,os,re,json,struct,collections,numpy as np; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import bol_scene as S, bol_convert as C, brk_props as P, cmsh
import b12_collision as BC_
R='E:/DemonsSouls/source/nexus_ue/'; WD=S.W.rsplit('/m02_00_00_00/',1)[0]+'/'
MAPK=os.environ.get('COL_MAP','tut')
if MAPK=='nex':
    ROOT=R+'export/'; ROOMS=[r for r in dict.fromkeys(x['r'] for x in json.load(open(ROOT+'scene.json'))['inst'])]+['m01_00_everywhere']
    COLS=[WD+'m01_00_00_00/m01_00_collision/_cmn/m01_00_part01_collision.cgpr']
elif MAPK=='bol':
    ROOT=R+'export_bol/'; ROOMS=[r for r in dict.fromkeys(x['r'] for x in json.load(open(ROOT+'scene.json'))['inst'])]+['m02_00_00_00_everywhere']
    COLS=[WD+'m02_00_00_00/m02_00_collision/_cmn/m02_00_part01_collision.cgpr']
else:
    ROOT=R+'export_tut/'; ROOMS=[r for r in dict.fromkeys(x['r'] for x in json.load(open(ROOT+'scene.json'))['inst'])]+['m08_00_everywhere','m08_01_everywhere']
    COLS=[WD+'m08_00_00_00/m08_00_collision/_cmn/m08_00_part01_collision.cgpr',WD+'m08_01_00_00/m08_01_collision/_cmn/m08_01_part01_collision.cgpr']
OUT=ROOT
def path(room):
    w=WD+room[:6]+'_00_00/'; p=w+room+'/_cmn/'+room+'.cgpr'; return p if os.path.exists(p) else w+'_cmn/'+room+'.cgpr'
def world(room): S.W=WD+room[:6]+'_00_00/'
BCL=0x9bfdbd2f
if __name__=='__main__':
    os.makedirs(OUT+'col',exist_ok=True); rows=[]; names={}; st={}; bad=collections.Counter(); boxes=[]
    for f in [path(r) for r in ROOMS]+COLS:
        if not os.path.exists(f): bad['no room file '+os.path.basename(f)]+=1; continue
        r=os.path.basename(f)[:-5]; world(r)
        for x in P.tree(f):
            t,s=P.xform(x)
            for c in x.c:
                if c.cls!=BCL: continue
                raw=c.b[c.o:c.e]; m=re.search(rb'\$/[ -~]+?\.ccol',raw)
                if not m: boxes.append(dict(r=r,n=x.n,fl=x.fl,t=[float(v) for v in t] if t else None,s=[float(v) for v in s] if s else None,raw=raw[:96].hex())); continue
                p=m.group(0).decode(); k=names.get(p)
                if k is None:
                    q=S.res(p,'models')[:-5]; g=q+'.cmsh' if os.path.exists(q+'.cmsh') else None
                    if not g and os.path.exists(q+'.cmdl'):
                        y=[z.decode() for z in re.findall(rb'\$/[ -~]*?\.cmsh',open(q+'.cmdl','rb').read())]; g=next((S.res(z,'models') for z in y if os.path.exists(S.res(z,'models'))),None)
                    if not g: names[p]=0; bad['no readable shape: '+p]+=1; continue
                    try: M=BC_.rd(g)
                    except Exception as e: names[p]=0; bad['unreadable %s %r'%(p,e)]+=1; continue
                    k=C.uniq(p,{v:a for a,v in names.items() if v}); names[p]=k; BC_.glb(M['pos'],M['idx'],OUT+'col/'+k+'.glb',k); st[k]=len(M['idx'])//3
                elif k==0: bad['no readable shape: '+p]+=1; continue
                if t is None: bad['collider without a place']+=1; continue
                rows.append(dict(m=k,t=[float(v) for v in t],s=[float(v) for v in s],r=r,n=x.n,fl=x.fl,level=int('_collision' in r)))
    json.dump(dict(shapes=st,inst=rows,boxes=boxes),open(OUT+'collision.json','w'))
    print('shapes',len(st),'triangles',sum(st.values()),'placed',len(rows),'from the level collision files',sum(x['level'] for x in rows),'| colliders without a shape file',len(boxes)); [print(' ',k,v) for k,v in bad.most_common(30)]
