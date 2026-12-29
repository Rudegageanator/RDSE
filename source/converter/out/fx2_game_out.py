from fx2_game_items import *
import struct,pickle,glob,math,fx2_png as PN
OUT='E:/DemonsSouls/source/nexus_ue/export_fx2/'; OUTF=OUT+'gameplay_fx.json'
NAMES={'#fda8fc66':'evaluators','#4e6ecf39':'instance','#0faed9f7':'offset','#497eeaf4':'bone','#0caa5178':'noise','#aeba7832':'seconds','#2fc7b71c':'event','#fd4b7b3d':'static_colour','#6735484c':'uses_evaluators','#bc7d422c':'lumen','#546dda96':'watt'}
def r(x,n=4): return float('%.*g'%(n,x)) if isinstance(x,float) else x
def clean(v):
    if isinstance(v,dict):
        o={}
        for k,x in v.items():
            if k=='tangents_in_out': continue
            y=clean(x)
            if y in ({},[],None): continue
            o[NAMES.get(k,k)]=y
        return o
    if isinstance(v,list): return [clean(x) for x in v]
    if isinstance(v,str) and v.startswith('hex:'):
        b=bytes.fromhex(v[4:]); n=b[3] if len(b)>5 else 0
        if n and len(b)==5+24*n: return dict(keys_t_value=[[r(x) for x in struct.unpack_from('<2f',b,5+24*i)] for i in range(n)],repeats=True if b[1]==2 else None)
        return None if len(b)>40 else v
    if isinstance(v,str): return NAMES.get(v,v.replace('/****/','/'))
    return r(v)
def ctl(c):
    q=c.get('#4e6ecf39'); q=q if isinstance(q,dict) else {}; R={}
    for v in (q.get('Controls') if isinstance(q.get('Controls'),list) else []):
        if not(isinstance(v,dict) and 'Variable' in v): continue
        x=[v[k] for k in('Float','Vector3','Color','#8b7a3bfd') if v.get(k) not in(None,0.0,0,[],{})]; x=x[0] if x else 0.0
        R[v['Variable']]=('from the game: '+x['variable']) if isinstance(x,dict) and 'variable' in x else clean(x)
    return (q.get('ParticleSystem') or '').split('/')[-1][:-5],R
TEXD={}
def tex(p):
    n=p.split('/')[-1][:-5]
    if n not in TEXD:
        q=PN.D+p[2:].replace('/****/','/_ps5/')[:-5]+'.dds'
        try: PN.dds(q,OUT+n+'.png'); TEXD[n]=n+'.png'
        except Exception as x: TEXD[n]=None; print('no texture',p,repr(x)[:80])
    return TEXD[n]
def mat(p):
    q='E:/DemonsSouls/data/materials/'+p[2:].replace('/****/','/_cmn/')
    if not os.path.exists(q): return dict(file=p.replace('/****/','/'),textures=None)
    b=open(q,'rb').read(); T=[x.decode() for x in re.findall(rb'\$/[\w/*.!-]+?\.ctxr',b)]; e=b.rfind(b'ctxr')+5; s=b.rfind(b'STAM'); s0=e+(s-e)%4; C=[round(x,5) for x in struct.unpack_from('<%df'%((s-s0)//4),b,s0)]
    while C and (C[0]==0 or not(1e-9<abs(C[0])<1e6)): C=C[1:]
    while C and C[-1]==0: C=C[:-1]
    return dict(file=p.replace('/****/','/'),textures=[tex(t) for t in T],constants_in_file_order=C,constants_note='names of the constants are not established')
def part(x,D):
    t=x[4]; o=dict(name=x[1])
    if x[3] is not None and x[3]>=0: o['parent']=D[x[3]][1]
    o['position_cm']=[r(100*t[9]),r(100*t[11]),r(100*t[10])]
    ax=[[t[3*i],t[3*i+2],t[3*i+1]] for i in(0,2,1)]
    if any(abs(ax[i][j]-(i==j))>1e-3 for i in range(3) for j in range(3)): o['axes_xyz']=[[r(q) for q in a] for a in ax]
    if any(abs(q-1)>1e-3 for q in x[5]): o['scale_xyz']=[r(x[5][0]),r(x[5][2]),r(x[5][1])]
    for a,b,c in x[6]:
        k=a+'/'+b
        if a=='ParticleInstance':
            f,C=ctl(c); o.setdefault('particles',[]).append(dict(effect=f,**({'parameters':C} if C else {}),**({'born_on':'surface of the carrying character part (skinned)'} if b=='Skinned' else {})))
        elif a=='Light':
            e=c.get('#fda8fc66') or {}; ev=bool(c.get('#6735484c')); col=e.get('ColorEvaluator') if ev else (c.get('#fd4b7b3d') or {}).get('Color'); u=c.get('BrightnessUnits')
            L=dict(type='point' if b=='Point' else b,colour_linear=clean(col['color'][:3] if isinstance(col,dict) and 'color' in col else col[:3] if isinstance(col,list) else col),brightness=clean(e.get('BrightnessEvaluator') if ev else c.get('Brightness')),unit=NAMES.get(u,u))
            rd=c.get('RadiusEval') if ev else c.get('Radius'); L['radius_cm']=r(100*rd) if isinstance(rd,(int,float)) else dict(metres=clean(rd)); L['exposure_adjust']=clean(c.get('EVAdjustment'))
            if '#092c576f' in e: L['unknown_092c576f']=r(e['#092c576f'])
            if c.get('GoboTexture'): L['gobo']=clean(c['GoboTexture'])
            o.setdefault('lights',[]).append(L)
        elif a=='Decal':
            q=c.get('#e211bce2') or {}; o.setdefault('decals',[]).append(dict(material=mat(q['Material']) if q.get('Material') else None,size_cm=[r(100*x[5][0]),r(100*x[5][1]),r(100*x[5][2])],size_order='box sides along the decal axes (see axes); which one is the projection depth is not marked in the file',alpha=clean(q.get('Alpha'))))
        elif a=='Model': o['model']=clean((c.get('Instance') or {}).get('Model'))
        elif a.startswith('Sound'):
            z=re.findall(r'"#2fc7b71c": "([^"]+)"',json.dumps(c)); o.setdefault('sounds',[]).extend(z)
        elif k=='General/LifeTimeInstance': o['life_s']=r(c.get('#aeba7832'))
        elif c and a!='TouchSensor' and a!='Logic': o.setdefault('other',{})[k]=clean(c)
    return o
def tl(char,clips,names):
    D=pickle.load(open('fx2_anim.pkl','rb'))[char]['M']; R=[]
    for (cl,n),ev in sorted(D.items(),key=lambda z:str(z[0])):
        if not re.search(clips,str(cl)+' '+str(n)): continue
        L=[]
        for t,en,a,x in ev:
            m=re.search(r'\d+',x['src']); ok=x['src']=='own' or (not re.fullmatch(r'(?i)(SpawnGameObjects?|Sfx|FootEffect|Particles?|Effect|light|hand light|.*particle ?\\d*)',en) and m and int(m[0])<=400)
            if not re.search(names,en+json.dumps(a)+str(x.get('msg'))): continue
            L.append(dict(time_s=r(t),length_s=r(x['2d49c7d4']) if x.get('2d49c7d4') else None,event=en,**(dict(what=[[str(q).split('/')[-1],b_] for q,b_ in a]) if a else {}),**(dict(message=x['msg']) if x.get('msg') else {}),**({} if ok else dict(uncertain='asset taken from the shared event default, not confirmed'))))
        if L: R.append(dict(clip=str(cl),state=str(n),events=L))
    return R
N_='not established'
TR={}
TL={'soul_arrow_cast':('c0000_main','soularrow','.*(soul|light|wind|Magic|Sound|mg_)'),'firebomb_in_hand':('c2010_boletariasoldier','Throw','227|Throw|Sfx'),'heal_grass':('c0000_main','[Hh]eal','heal|Heal'),'player_death':('c0000_main','Death','FXDeath|FXFade'),'player_warp':('c0000_main','Spawn|Teleport','warp|FXFade|Warp'),'phalanx_death':('c5001_phalanx','a00_2200','.'),'vanguard_death':('c1030_vanguard','Death','vanguard|Music|Fade|1502'),'vanguard_attacks':('c1030_vanguard','Attack','axe_(impact|retract|spark)|Sfx|butt'),'black_phantom_enemy_dissolve':('c2000_dregling','a00_2\\d\\d\\d','dissolve'),'backstab_riposte_blood':('c2000_dregling','DeathBackstab|DeathRiposte','blood|dust'),'weapon_swing_trail':[(c,'a0\\d_\\d+','weapon_attack_vfx') for c in('c2000_dregling','c2010_boletariasoldier','c2020_boletariaknight','c1030_vanguard')]}
def shape():
    from fx2_move import emitters,rate
    e=[x for x in emitters('phalanx_death') if x['name']=='soul_shape'][0]; return [[t,r(round(rate(e,t),1),3)] for t in (0.,5.,5.9,6.,6.1,6.25,6.5,7.,8.,9.,10.,11.,12.,13.,14.,15.)]
if __name__=='__main__':
    SHAPE=shape(); print(SHAPE)
    S=json.load(open('fx2_game_sim.json')); used=set(); J=dict(_notes=[
     'Units cm, seconds, +z up. Game (x,y,z m) -> Unreal (x, z, y) * 100. Emitter fields are the same as in fx.json.',
     'colour * opacity works as in fx.json. brightness is the raw scene value of the original; the original applies its exposure afterwards.',
     'items: parts are the prefab parts; positions are relative to the spawn point of the prefab (already including the parents). effects: every particle effect once, with its file parameters (defaults); a part may overwrite parameters.',
     'one_shot: the emitter only fires at the start; rate_per_s_by_effect_age lists the rate by age of the effect. burst: list of [effect age in s, number created at once], empty = none; or total_by_age = [age, running total] when the number grows gradually. spawn_per_metre_moved: created per metre the carrier travels (checked at 1 and 5 m/s).',
     'Two multipliers of the running game are taken as 1 because they are not in the files: the global blood amount (multiplies the counts of blood emitters) and a per-effect emission factor (multiplies the counts of trails, burning characters, player death and warp emitters).',
     'samples [a,b]: a particles created in the test, b of them visible. An emitter with b = 0 is an invisible parent or tester; its children carry the picture.',
     'born_only_if / test_inputs / fixed_plane / only_young_effect / dissolve_front explain the conditions of the measurement.',
     'null = could not be established. Names like #15e522db are fields of the original whose name is unknown; they are passed on unread.'],items={},effects={})
    for g,it in I.items():
        G=J['items'][g]={}
        for k,d in it.items():
            o=G[k]=dict(trigger=TR.get(k),prefabs={}); E=set(d.get('e',[]))
            for p in d.get('p',[]):
                D=dump(B[p]); o['prefabs'][p]=[part(x,D) for x in D]; E|={a.split('/')[-1][:-5] for a in effs(D,range(len(D)))}
            for p,rx in d.get('c',[]):
                D,ix=ents(p,rx); o['prefabs'].setdefault(p.split('/')[-1][:-5],[]).extend(dict(part(D[j],D),messages=(D[j][6] and [c.get('Broadcast') for a,b,c in D[j][6] if c.get('Broadcast')]) or None) for j in ix); E|={a.split('/')[-1][:-5] for a in effs(D,ix)}
            if d.get('e'): o['effects_started_directly']=sorted(d['e'])
            o['effects']=sorted(E); used|=E
            if k in TL: o['time_line']=tl(*TL[k]) if isinstance(TL[k],tuple) else [dict(character=q[0],**y) for q in TL[k] for y in tl(*q)]
        if g.startswith('5'): used|={q for q in S if isinstance(S[q],dict) and S[q].get('emitters')}
        for e in sorted(used):
            if e in S and e not in J['effects']: J['effects'][e]=S[e]
        if g.startswith('4'): J['hit_tables']=dict(note='surface or armour -> attack type (material | motion | size) -> prefab names; blood by target model',**json.load(open('fx2_hits.json')))
        for f,e in J['effects'].items():
            fr=[o['dissolve_front'] for o in e['emitters'].values() if o.get('dissolve_front')]
            for n,o in e['emitters'].items():
                if o.get('start_mesh') and re.search('/(parts|characters)/',o['start_mesh']): o['born_on']='surface of the character mesh (skinned)'; o['start_cm']=None
                if (o.get('life_s') or {}).get('mean')==10.0 and not o.get('curves') and o.get('born_only_if'): o['life_s']=None
                if o.get('born_only_if'): o['start_cm']=None
                if not(o.get('rate_per_s') or o.get('rate_per_s_by_effect_age') or o.get('burst') or o.get('spawn_per_metre_moved')): o['burst']=None; o['rate_per_s']=None; o['emission_note']='number of particles not established: none were created in the test (disabled, or it depends on a parent particle, a surface or another game value)'
                if (f,n)==('player_archstone_teleport_skinned','Your Emitter Name'): o['picture_note']='size, opacity and movement not established: the movement calculation of this layer did not give finite numbers in the test. Its own file values: life and burst as given.'
                if (f,n)==('phalanx_death','soul_shape'): o['rate_per_s_by_effect_age']=SHAPE; o['picture_note']='starts about 6 s after the death begins (rate_per_s_by_effect_age)'
        FXP.save_(OUTF,J) if 0 else open(OUTF+'.tmp','w',encoding='utf8').write(json.dumps(J)) ; os.replace(OUTF+'.tmp',OUTF); print(g,len(G),'effects',len(J['effects']),flush=True)
    s=json.dumps(J,indent=1,allow_nan=True); s=re.sub(r'\[\s+([^\[\]{}]*?)\s+\]',lambda m:'['+' '.join(m[1].split())+']',s); s=re.sub(r'\{\s+([^\[\]{}]*?)\s+\}',lambda m:'{'+' '.join(m[1].split())+'}',s); open(OUTF+'.tmp','w',encoding='utf8').write(s); os.replace(OUTF+'.tmp',OUTF)
    print('missing sims',sorted(e for e in used if e not in S),'NaN' in s,len(s))
