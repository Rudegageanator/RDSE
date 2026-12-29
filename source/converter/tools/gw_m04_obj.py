import sys,os,json,re,glob,struct,math
T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); R='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'
LV=sys.argv[1]; ONLY=sys.argv[2:]; OUT=R+'export_%s/game/obj/'%LV; os.makedirs(OUT,exist_ok=True)
PARTS=['m04_00','m04_01','m04_02']
s=open(T+'obj_export.py',encoding='utf8').read()
def sub(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a); s=s.replace(a,b)
sub("OUT='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'","OUT=%r"%OUT); sub("W=SCR+'worlds/m02_00_00_00/'","W=SCR+'worlds/%s_00_00/'"%LV); sub('m02_00_00_00_legacy','%s_00_00_legacy'%LV)
sub("'m02_00_sec*/_cmn/*.cgpr'","'%s_sec*/_cmn/*.cgpr'"%LV); sub("'_cmn/m02_00_sec*.cgpr'","'_cmn/%s_sec*.cgpr'"%LV)
sub('o2120|o2290|o2291|o0140','o9999_none')
sub("if o.startswith('o0500')","if o.startswith('o0500_')"); sub("placements()['o0500'] if","[q for k in('o0500','o0502','o0503','o0504') for q in placements().get(k,[])] if")
sub("miss=[n for n,*_ in m['subs'] if n not in mt]","mt=FILL(mt,[n for n,*_ in m['subs']],o); miss=[n for n,*_ in m['subs'] if n not in mt]")
import cmsh; _c=open(T+'cmsh.py',encoding='utf8').read(); _a="ln=b[o]; name=b[o+1:o+1+ln].decode(); o+=1+ln"; assert _c.count(_a)==1 or '(b[o]&127)<<sh' in _c
_c=_c.replace(_a,"ln=b[o]; o+=1\n        if ln>=128: ln=(ln&127)|(b[o]<<7); o+=1\n        name=b[o:o+ln].decode(); o+=ln"); exec(compile(_c,'cmsh_varint','exec'),cmsh.__dict__)
FILLED=[]
sub("m=C.read(mf)","mf=FOLLOW(mf); m=C.read(mf)")
def FOLLOW(f):
    b=open(f,'rb').read()
    if b.find(b'0SOP')<0:
        r=re.findall(rb'\$/[ -~]+?\.cmsh',b[:400])
        if r: FILLED.append((os.path.basename(f),'mesh file names',r[0].decode(),'READ')); return D+'models/'+r[0].decode()[2:].replace('/****/','/_cmn/')
    return f
def FILL(mt,subs,o):
    mt=dict(mt)
    for n in subs:
        if n in mt: continue
        k=[x for x in mt if n.endswith(x) or x.endswith(n)]
        if k: mt[n]=mt[k[0]]; FILLED.append((o,n,k[0],'READ: same name, cut'))
        else:
            c=re.sub(r'_mat$','',n.split(':')[-1]); f=glob.glob(D+'materials/**/_cmn/%s.cmat'%c,recursive=True)
            if len(f)==1: mt[n]='$/'+f[0].replace('\\','/')[len(D)+10:].replace('/_cmn/','/****/'); FILLED.append((o,n,mt[n],'ASSUMED: no slot; the one material file named like the last part of the name'))
            else: mt[n]='$/unknown/'+n+'.cmat'; FILLED.append((o,n,None,'no slot: material not found (%d files named %s)'%(len(f),c)))
    return mt
i=s.index("if __name__=='__main__'"); g={'__file__':T+'obj_export.py','__name__':'oe','FILL':FILL,'FOLLOW':FOLLOW}; exec(compile(s[:i],'obj_export','exec'),g)
X=g; DB='props/dead_bodies/generic_dead_body/_cmn/'
def tree(lv):
    E=X['ents'](X['SCR']+'worlds/%s_00_00/_cmn/%s_00_00_legacy_instances.cgpr'%(lv,lv)); K={}
    for j,(n,par,q) in enumerate(E): K.setdefault(par,[]).append(j)
    return E,K
def refs(q,ext='cmdl|cskl|cani|cprt'): return [x.decode() for x in re.findall(rb'\$/[ -~]+?\.(?:%s)'%ext.encode(),q)]
def mpath(r): return r[2:].replace('/****/','/_cmn/').rsplit('.',1)[0]
LEG={}; BODY={}
for lv in PARTS:
    E,K=tree(lv); LEG[lv]=(E,K)
    for j,(n,par,q) in enumerate(E):
        if par>=0 or not re.match(r'o0[5]0\d|o4040',n): continue
        for k in K.get(j,[]):
            if E[k][0] in('generic_dead_body','hanging_generic_dead_body'):
                z=[]; st=[k]
                while st: a=st.pop(); z+=refs(E[a][2]); st+=K.get(a,[])
                md=next((x for x in z if x.endswith('.cmdl') and 'dead_bodies' in x),None); cl=next((x for x in z if x.endswith('.cani')),None); sk=next((x for x in z if x.endswith('.cskl')),None)
                if md: b=BODY.setdefault('o0500_'+re.sub('^o0500_','',md.split('/')[-1][:-5]),dict(m=mpath(md),s=mpath(sk) if sk else DB+'generic_dead_body',clips=set(),first=lv)); cl and b['clips'].add(cl.split('/')[-1][:-5])
import map_data as M
def msb_objs(lv):
    b,o=M.sections(lv+'_00_00'); r=[]
    for e in o['PARTS_PARAM_ST']:
        if struct.unpack_from('<I',b,e+8)[0]!=1: continue
        o1=struct.unpack_from('<Q',b,e+0x68)[0]; r.append((b[e+struct.unpack_from('<Q',b,e)[0]:].split(b'\0',1)[0].decode('cp932'),struct.unpack_from('<i',b,e+o1)[0]))
    return r
FOGK=('o4900','o4901','o4910','o4911','o4531')
BRK={'o4006':'breakable: RestorePiece / OnObjectDestroy 90 / ReconstructBreak (m04_00 script); stands in a room, not in legacy','o4215':'breakable vases 1115-1129 (objctidlist of the m04_00 script); two model folders o4215_vase_egg / _prison, which one is not read','o4217':'censers 1180-1198 (obj_list of the m04_00 script); stand in the rooms'}
HAVE=set(os.listdir(R+'NexusUE/Content/Ds/obj'))|{'o0300','o0400'}
def model(k,lv):
    f=glob.glob(X['SCR']+'cp11/objects/_cmn/'+k+'_*.cgpr')
    if f:
        r=[x for x in refs(open(f[0],'rb').read(),'cmdl') if 'debug' not in x]
        if r: return mpath(r[0]),'READ: object script '+os.path.basename(f[0])
    E,K=LEG[lv]; c=set()
    for j,(n,par,q) in enumerate(E):
        if par<0 and n.startswith(k):
            st=[j]
            while st: a=st.pop(); c|={x for x in refs(E[a][2],'cmdl') if 'debug' not in x and 'collision' not in x}; st+=K.get(a,[])
    if c: return sorted(mpath(x) for x in c),'READ: legacy children'
    d=[x for x in glob.glob(D+'models/props/*/*/'+k+'_*/_cmn/*.cmdl')+glob.glob(D+'models/props/*/'+k+'_*/_cmn/*.cmdl')+glob.glob(D+'models/models/objects/obj/'+k+'_*/geo/_cmn/*.cmdl') if not re.search(r'_collision|_low|_lod',x)]
    if d: return sorted(x.replace('\\','/')[len(D)+7:-5] for x in d)[0],'ASSUMED: the only model folder named %s (no object script, no legacy child)'%k
    return None,'no model found'
def plan(lv):
    E,K=LEG[lv]; kinds={}
    for n,par,q in E:
        if par<0 and re.match(r'o\d{4}',n): kinds.setdefault(n[:5],0); kinds[n[:5]]+=1
    for n,e in msb_objs(lv):
        if e>0: kinds.setdefault(n[:5],0)
    P={}
    for k in sorted(kinds):
        if k in HAVE or k.startswith('o050') or k in FOGK or k=='o4040': continue
        if k in BRK: P[k]=dict(m=None,why=BRK[k]); continue
        m,why=model(k,lv)
        if m is None: P[k]=dict(m=None,why=why); continue
        if isinstance(m,list):
            for x in m: P[k+'_'+x.split('/')[-1].replace(k+'_','')]=dict(m=x,why=why)
        else: P[k]=dict(m=m,why=why)
    for b,v in BODY.items():
        if v['first']!=lv: continue
        have=set(re.findall(re.escape(b)+r'_(a\d\d_\d{4})\.uasset',' '.join(os.listdir(R+'NexusUE/Content/Ds/obj/'+b)))) if b in HAVE else set()
        if b in HAVE and v['clips']<=have: continue
        P[b]=dict(m=v['m'],s=v['s'],only=sorted(v['clips']|have),why='READ: generic_dead_body child of the legacy corpses'+(' (port has %s, lacks %s)'%(sorted(have),sorted(v['clips']-have)) if b in HAVE else ''))
    return P
def fogsize(f):
    b=open(f,'rb').read(); F=lambda i:struct.unpack_from('<f',b,i)[0]
    for q in range(300,700,4):
        if b[q+4:q+12]==struct.pack('<2f',.25,.25) and F(q)>0 and F(q-40)>0 and F(q-32)>0: return [round(F(q-40),3),round(F(q-32),3)],q-40
    return None,None
FOGFX={'m04_00':{1131:None,1132:None,1133:None,1999:('fools_idol_entry','ASSUMED: the only m04_00 fog effect no legacy child uses; 1999 is the Fool\'s Idol fog in the script')},
 'm04_01':{1998:None,1994:('maneater_exit','ASSUMED: second boss fog of the Maneater, 1994 stands 104 m from 1998 (entry) at the same height'),1300:('sec06_chaintower01','ASSUMED: light wall 535 -> chaintower01 by number order'),1301:('sec10_chaintower02','ASSUMED: light wall 536 -> chaintower02 by number order')},
 'm04_02':{1997:('old_monk_entry','READ: m04_everywhere.cgpr puts fd_m04_02_old_monk_scn040201 at its place (0.6 m off); old_monk_entry / _yellow are the same size')}}
def fogs(lv):
    E,K=LEG[lv]; ids={n:e for n,e in msb_objs(lv)}; F=[]
    for j,(n,par,q) in enumerate(E):
        if par>=0 or n[:5] not in FOGK: continue
        t=X['tr'](q); p=X['place'](t); fx=None; why=''
        st=[j]
        while st:
            a=st.pop(); r=[x for x in refs(E[a][2],'cprt') if '/fogdoors/' in x]
            if r: fx=r[0].split('/')[-1][:-5]; why='READ: legacy child'
            st+=K.get(a,[])
        ent=ids.get(n,0)
        if not fx and FOGFX[lv].get(ent): a,why=FOGFX[lv][ent]; fx='fd_%s_%s'%(('m04_01' if 'maneater' in a or 'chain' in a else lv),a)
        cp=D+'effects/particles/fogdoors/_cmn/%s.cprt'%fx if fx else None; wh,at=fogsize(cp) if cp and os.path.exists(cp) else (None,None)
        F.append(dict(name=n,kind=n[:5],ent=ent,effect=fx,effect_why=why,card_width_height_m=wh,size_read_at=at,pos=p['ue_pos_cm'],yaw=round(math.degrees(math.atan2(p['ue_axis_x'][1],p['ue_axis_x'][0])),2),ue_axis_x=p['ue_axis_x'],ue_axis_y=p['ue_axis_y'],ue_axis_z=p['ue_axis_z']))
    return F
def hanging(lv):
    E,K=LEG[lv]; H=[]
    for j,(n,par,q) in enumerate(E):
        if par<0 and n.startswith('o4040'):
            p=X['place'](X['tr'](q)); ch=[]
            for k in K.get(j,[]):
                st=[k]; a_=[]
                while st: a=st.pop(); a_+=refs(E[a][2],'cmdl|cani'); st+=K.get(a,[])
                t=X['tr'](E[k][2]); ch.append(dict(name=E[k][0],assets=sorted(set(a_)),local=X['place'](t) if t else None))
            H.append(dict(name=n,pos=p['ue_pos_cm'],ue_axis_x=p['ue_axis_x'],ue_axis_y=p['ue_axis_y'],ue_axis_z=p['ue_axis_z'],children=ch))
    return H
if __name__=='__main__':
    P=plan(LV)
    for k,v in P.items(): print('PLAN',k,v.get('m'),v.get('only',''),'|',v['why'])
    F=fogs(LV); [print('FOG',f['name'],f['ent'],f['effect'],f['card_width_height_m'],f['effect_why']) for f in F]
    if ONLY==['list']: sys.exit()
    O=X['O']; O.clear()
    for k,v in P.items():
        if v.get('m'): O[k]={a:b for a,b in v.items() if a in('m','s','only')}
    J=json.load(open(OUT+'objects.json')) if os.path.exists(OUT+'objects.json') else {'objects':{}}; bad=[]
    for o in ONLY or list(O):
        try: J['objects'][o]=X['run'](o); J['objects'][o]['model_why']=P[o]['why']
        except Exception: import traceback; bad.append(o); print(o,'FAILED',traceback.format_exc()[-900:],flush=True)
    J['note']='metres, Y up, as in the original files and in the .glb; Unreal place = (x,z,y)*100 (ue_* fields). Same format as export_bol/obj/objects.json. Made by tools/gw_m04_obj.py'
    J['fog']=F; J['hanging']=hanging(LV); J['no_model']={k:v['why'] for k,v in P.items() if not v.get('m')}
    J['corpses']=[x for k in('o0500','o0502','o0503','o0504') for x in X['placements']().get(k,[]) if x.get('model')]
    J['slots_filled']=FILLED; print('slots filled',FILLED)
    J['failed']=bad; json.dump(J,open(OUT+'objects.json','w'),indent=1); print('objects',len(J['objects']),'failed',bad,'fog',len(F),'hanging',len(J['hanging']))
    t=open(T+'obj_merge.py',encoding='utf8').read(); a="E='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'"; assert a in t; exec(compile(t.replace(a,'E=%r'%OUT),'obj_merge','exec'),{'__name__':'m'})
