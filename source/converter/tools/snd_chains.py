import sys,os,json,shutil
R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools'); import snd_build as S
O=R+'out/next/chains/snd/'; os.makedirs(O,exist_ok=True); S.OUT=O; S.O=S.Out(); bk=S.Bank(S.B+'ambience/obj_bg_general.bnk'); F=sys.argv[1]
raw=open(F,encoding='utf8').read(); J=json.loads(raw); C=J['c']; D=R+'NexusUE/Content/Ds/snd2/'
for q,to in (('obj_tut_dynamic_chain_hit',)*2,)+tuple(('_____chain_move_'+w,'obj_tut_dynamic_chain_cc_'+w) for w in ('soft','medium','hard'))+(('bg_dynamic_rope_hit',)*2,('bg_dynamic_rope_swing',)*2):
    S.O.J={}; e=S.entry(bk,q,'chains'); print(q,to,len((e or {}).get('files',[])))
    if not e or not e.get('files'): print('NO FILES'); continue
    for nm,g in {to:e,**S.O.J}.items():
        c=dict(f=[x[:-4] for x in g['files']],v=g.get('vols') or g['vol'],x=g['bus'])
        for a,b in (('near','n'),('far','r'),('every','e'),('vol_db','d'),('max','m'),('chance','c'),('start','t')):
            if g.get(a): c[b]=g[a]
        if g['pitch']!=[1.,1.]: c['p']=g['pitch']
        if g.get('loop'): c['l']=1
        if nm==to and S.O.J: c['w']=list(S.O.J)
        if nm not in C: C[nm]=c
        for x in g['files']: os.makedirs(os.path.dirname(D+x),exist_ok=True); shutil.copyfile(O+x,D+x)
open(F,'w',encoding='utf8',newline='').write(json.dumps(J,separators=(',',':'),ensure_ascii=False))
