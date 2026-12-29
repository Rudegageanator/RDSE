import sys,os,json,re,struct
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import propanim_export as PE, brk_props as BP, brk_sound as BS, talk_build as T
R=PE.R; O=PE.OUT; ROOM='m08_01_sec04_vanguard'; F=PE.D+'other/scripts/worlds/m08_01_00_00/%s/_cmn/%s.cgpr'%(ROOM,ROOM); SND='obj_breakble_stonepillar_main'; BANK='E:/DemonsSouls/data/sound/sound/banks/ambience/obj_bg_tut.bnk'
SRC={BP.H('kEnemies'):'e',BP.H('kBosses'):'b'}
def rows(t): return ' '.join('%.6g'%v for v in t[:9])+' %.2f %.2f %.2f'%(t[9]*100,t[11]*100,t[10]*100)
def pillars():
    L=BP.tree(F); by={c.g:x for x in L for c in x.c}; out=[]
    for x in L:
        k={L[i].n:L[i] for i in x.ch}; k.update({by[g].n:by[g] for c in x.c for _,ev,g,_,_ in c.links() if ev==0x14310a01 and g in by and by[g].n=='FX'})
        if not {'Static','Animated','FX'}<=set(k): continue
        b=b''.join(c.b[c.o:c.e] for c in x.c); q=b.find(struct.pack('<I',0x62f40c79)); who=SRC[struct.unpack_from('<I',b,q+5)[0]]
        raw=lambda e:b''.join(c.b[c.o:c.e] for c in e.c); st=lambda e,ext:PE.strings(raw(e),0,10**9,ext)
        out.append(dict(who=who,still=PE.stem(st(k['Static'],'cmdl')[0]),at=BP.xform(k['Static'])[0],model=st(k['Animated'],'cmdl')[0],clip=st(k['Animated'],'cani')[0],t=BP.xform(k['Animated'])[0],fx=PE.stem(st(k['FX'],'cprt')[0]),ft=BP.xform(k['FX'])[0]))
    return out
def sounds():
    b=BS.Bank(BANK); L=b.layers(b.N[SND]); assert len(L)==1,L; os.makedirs(O+'snd',exist_ok=True); S=[]
    for n,w,g in L[0][1]:
        r=b.W.index(b'RIFF',w); t=O+'snd/_.at9'; open(t,'wb').write(b.W[r:r+8+struct.unpack_from('<I',b.W,r+4)[0]]); s=T.at9(t,O+'snd/'+n+'.wav'); os.remove(t); S.append((n,g)); print('  sound',n,'%.2f s'%s,'volume %.3f'%g)
    return S
def main(*a):
    P=pillars(); J=dict(props={},inst=[]); Ls=['# '+x for x in ''.strip().split('\n')]; assert len(P)==6,len(P)
    for p in P:
        k=PE.key_of(p['model']); i=PE.export(k,p['model'],[p['clip']],'list' not in a); assert not i.get('bad') and len(i['clips'])==1; n=list(i['clips'])[0]; J['props'][k]=dict(clips={n:dict(seconds=i['clips'][n]['seconds'])},slots=i['slots'])
        s=p['at']; J['inst'].append([round(s[9]*100,2),round(s[11]*100,2),round(s[10]*100,2),p['still'],k,n]); print(k,i['bones'],'pieces, clip',n,i['clips'][n]['seconds'],'s, broken by',p['who'],'at',J['inst'][-1][:3])
        Ls.append('P Tutorial %s %.2f %.2f %.2f %s %s %s %s %s %s'%(p['still'],s[9]*100,s[11]*100,s[10]*100,p['who'],k,n,rows(p['t']),p['fx'],rows(p['ft'])))
    for n,g in sounds(): Ls.append('S %s %.3f'%(n,g))
    json.dump(J,open(O+'pillars.json','w'),indent=0); f=os.environ.get('OUT',R+'NexusUE/Content/Ds/Data/')+'pillar.txt'; open(f,'w',encoding='utf8',newline='\n').write('\n'.join(Ls)+'\n'); print('wrote',f)
if __name__=='__main__': main(*sys.argv[1:])
