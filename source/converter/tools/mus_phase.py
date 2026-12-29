import sys,os,struct,json,wave,re
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']
import numpy as np, snd_build as SB, fx2_esm as SM
D='E:/DemonsSouls/data/'; W=D+'other/scripts/worlds/'; MUS=R+'NexusUE/Content/Ds/snd2/music/'; TK=SB.TICK
def fnv(s,h=0x811c9dc5):
    for c in s.upper().encode(): h=((h^c)*0x01000193)&0xffffffff
    return h
def links(cgpr,ent):
    T=SM.load(cgpr); x=next(t for t in T if t.n==ent); raw=open(cgpr,'rb').read(); names=set()
    for m in re.finditer(rb'([\x05-\x40])([A-Za-z][\w]{4,63})',raw): names.add(m[2].decode())
    return x,names
def table(cgpr,ent,cesm):
    x,names=links(cgpr,ent); T,S,_=SM.graph(cesm)
    msgs={c[2]['Message'] for t in T for c in t.d if c[1]=='MessageListener'}; plays={c[2]['Event'] for t in T for c in t.d if c[1]=='EnterEvent'}
    H={fnv(n):n.upper() for n in names|msgs|plays|{'Reset'}}
    on={}
    for l in x.l:
        ev=H.get(int(l[1][1:],16)) if l[1].startswith('#') else l[1]; m=l[3] if not l[3].startswith('#') else H.get(int(l[3][1:],16))
        if ev and m and m.upper() in {q.upper() for q in msgs}|{'RESET'}: on.setdefault(ev,[]).append(m.upper())
    st={t.i:t for t in T}; kind=lambda t:'trig' if any(c[1]=='BaseTrigger' for c in t.d) else 'state'
    msg=lambda t:next(c[2]['Message'].upper() for c in t.d if c[1]=='MessageListener'); play=lambda t:next((c[2]['Event'] for c in t.d if c[1]=='EnterEvent'),None)
    go={}
    for t in T:
        if kind(t)!='state': continue
        for k in S[t.i]:
            g=st[k]
            if kind(g)=='trig':
                for n in S[k]: go.setdefault(t.n,{})[msg(g)]=(st[n].n,play(st[n]))
    return on,go
def grains(bk,n): return list(bk.grains(bk.N[n]))
def regs(bk,n): return [(struct.unpack('<b',a[:1])[0],a[1],dl) for kd,a,dl,d in grains(bk,n) if kd==0x1e]
def stream(bk,d): return bk.wave(struct.unpack_from('<I',bk.S,d+0x54)[0])
def save(name,w,take=0):
    f=MUS+'%s_%d.wav'%(name,take); r='music/%s_%d'%(name,take)
    if os.path.exists(f): return r
    a,sr,_=SB.audio(None,w,0)
    with wave.open(f,'wb') as h: h.setnchannels(a.shape[1]); h.setsampwidth(2); h.setframerate(sr); h.writeframes((np.clip(a,-1,1)*32767).round().astype('<i2').tobytes())
    print('wrote',f,round(len(a)/sr,2),'s'); return r
def main():
    bk=SB.Bank(SB.B+'music/music.bnk'); vol=lambda n:bk.f(bk.p(bk.N[n])+8); C={}; ON=[]; note=[]
    on,go=table(W+'m03/_cmn/m03_everywhere.cgpr','Storm King  Music',W+'m03/_cmn/audio_storm_king_music.cesm'); note.append(['m19 links',on,'states',go])
    assert on['AUDIO_STORMBRINGER_ATTACK']==['START_2ND_THEME'] and on['AUDIO_C5030_LOW_ALT_ATK_1']==['START_3RD_THEME'],on
    assert go['Start']['START_2ND_THEME'][1]=='Play_m19_2nd_theme' and go['Start']['START_3RD_THEME'][1]=='Play_m19_3rd_theme'
    assert regs(bk,'m19_2nd_theme')==[(-3,1,240)] and regs(bk,'m19_3rd_theme')==[(-3,2,0)],(regs(bk,'m19_2nd_theme'),regs(bk,'m19_3rd_theme'))
    G=grains(bk,'m19_1st_theme'); mk={a[0]:k for k,(kd,a,dl,d) in enumerate(G) if kd==0x23}
    assert [(G[k][0],G[k][1].hex()) for k in (10,11)]==[(0x22,'fd0501'),(0x24,'020000')]
    h,t=G[mk[2]+1],G[mk[2]+2]; assert h[0]==t[0]==0x2d and 'm19_2nd_theme_head' in stream(bk,h[3])[2] and stream(bk,t[3])[2].endswith('m19_2nd_theme.at9') and struct.unpack_from('<i',bk.S,t[3]+0x84)[0]==-1
    g=vol('m19_1st_theme'); fh=save('m19_2nd_theme_head',stream(bk,h[3])); ft=save('m19_2nd_theme',stream(bk,t[3]))
    C['m19_2nd_theme']=dict(f=[ft],v=round(g*bk.f(t[3]+8),4),l=1,t=round((h[2]+t[2])/TK,3),w=['m19_2nd_theme~head'])
    C['m19_2nd_theme~head']=dict(f=[fh],v=round(g*bk.f(h[3]+8),4),t=round(h[2]/TK,3))
    k=mk[9]+1; assert G[k][0]==0x3b; d=G[k][3]; src,n,ri=bk.S[d],bk.S[d+1],bk.S[d+2]; rows=[G[k+1+q] for q in range(n+1)]; pick=n if src==1 else None
    outs=[]; waits=[]
    take=[rows[pick]] if pick is not None else rows[:n]
    for q,(kd,a,dl,dd) in enumerate(take): w=stream(bk,dd); outs.append(save('m19_outro',w,len(outs))); waits.append(round(dl/TK,3))
    C['m19_outro']=dict(f=outs,v=round(g*bk.f(take[0][3]+8),4),q=waits); note.append(['m19 outro selector source %d, %d cases, picked'%(src,n),[stream(bk,r[3])[2] for r in take]])
    for ev,w in(('AUDIO_STORMBRINGER_ATTACK',240),('AUDIO_C5030_LOW_ALT_ATK_1',0)): ON.append(dict(ev=ev,**{'from':['m19_theme','m19_1st_theme','m19_intro']},to='m19_2nd_theme',wait=round(w/TK,3),fade=round(h[2]/TK,3)))
    on,go=table(W+'m06/_cmn/m06_everywhere.cgpr','Dragon God Music',W+'m06/_cmn/audio_dragon_god_music.cesm'); note.append(['m28 links',on,'states',go])
    for ev,m in(('AUDIO_M28_1ST_INTRO','START_MUSIC'),('CUTSCENE_SCN060200_00','START_2ND_INTRO'),('CUTSCENE_SCN060201_00','START_3RD_INTRO'),('AUDIO_KILLED_DRAGONGOD','BATTLE_ENDS')): assert m in on.get(ev,[]),(ev,on)
    seq=[('Start','START_MUSIC','m28_1st_intro'),('m28_1st_intro','START_2ND_INTRO','m28_2nd_intro'),('m28_2nd_intro','START_3RD_INTRO','m28_3rd_intro'),('m28_3rd_intro','BATTLE_ENDS','m28_outro')]
    for a,m,b in seq: assert go[a][m]==(b,'Play_'+b),(a,m,go.get(a))
    assert regs(bk,'m28_2nd_intro')==[(-2,1,0)] and regs(bk,'m28_3rd_intro')==[(-2,2,0)] and regs(bk,'m28_outro')==[(-2,3,0)]
    G3=grains(bk,'m28_3rd_theme'); o=[x for x in G3 if x[0]==0x2d and 'outro' in stream(bk,x[3])[2]]; assert len(o)==1
    C['m28_outro']=dict(f=[save('m28_outro',stream(bk,o[0][3]))],v=round(vol('m28_3rd_theme')*bk.f(o[0][3]+8),4))
    G1=grains(bk,'m28_1st_theme'); end=next(dl for kd,a,dl,d in G1 if kd==0x18); fade=round(end/TK,3)
    ON.append(dict(ev='AUDIO_M28_1ST_INTRO',**{'from':['-']},to='m28_1st_intro',wait=0,fade=1.5))
    ON.append(dict(ev='CUTSCENE_SCN060200_00',**{'from':['m28_1st_intro']},to='m28_2nd_intro',wait=0,fade=fade))
    ON.append(dict(ev='CUTSCENE_SCN060201_00',**{'from':['m28_2nd_intro']},to='m28_3rd_intro',wait=0,fade=fade))
    ON.append(dict(ev='AUDIO_KILLED_DRAGONGOD',**{'from':['m28_3rd_intro']},to='m28_outro',wait=round(o[0][2]/TK,3),fade=1.0))
    json.dump(dict(note=''.split('\n',2)[0]+' tools/mus_phase.py; c = cues as in snd.json, on = rules (see the tool)',c=C,on=ON,read=note),open(R+'NexusUE/Content/Ds/Data/snd_phase.json','w',encoding='utf-8'),indent=1,default=str)
    print(json.dumps(dict(c=C,on=ON),indent=1))
if __name__=='__main__': main()
