import sys,os,json,struct; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from tae_data import bnd,tae,R as CHR
from ai_window import events
B='E:/DemonsSouls/source/nexus_ue/'; load=lambda n:json.load(open(B+'export_bol/data/'+n+'.json',encoding='utf8'))
KINDS={41:'weak',24:'firm',45:'soft'}
def blows(b,k):
    u=lambda f,o:struct.unpack_from('<'+f,b,o); p=tae(b)[k]; n=u('I',p)[0]; e=u('Q',p+16)[0]; o=[]
    for i in range(n):
        a,c,d=u('QQQ',e+i*32); ty,q=u('QQ',d)
        if ty==1: x=u('8i',q); o.append((round(u('f',a)[0],3),round(u('f',c)[0],3),x[5],x[1]))
    return o
def main(out):
    L=[]; AN,AP=load('AtkParam_Npc'),load('AtkParam_Pc'); P={r['id']:r for r in AP}; GJ=json.load(open(B+'NexusUE/Content/Ds/Data/game.json',encoding='utf8')); G=GJ['pbeh']
    for t,rows in (('atk',AN),('patk',AP)): L+=['%s %d %d %d'%(t,r['id'],r['guardCutCancelRate'],r['disableGuard']) for r in rows if r['guardCutCancelRate'] or r['disableGuard']]
    def by(t,rows,key,pre=lambda k:' '.join('%g'%round(x,3) for x in k)):
        D={}; [D.setdefault(key(r),[]).append(r['id']) for r in rows if any(key(r))]; return ['%s %s %s'%(t,pre(k),' '.join(map(str,v))) for k,v in sorted(D.items())]
    for t,rows in (('push',AN),('ppush',AP)): L+=by(t,[r for r in rows if r['knockbackVellocity']>0],lambda r:(r['knocbackContTime'],r['knockbackDecTime'],r['disableKnockbackCut']))
    for r in load('NpcParam'):
        k=(r['guardLevel'],r['knockbackRate'],r['guardKnockbackCutRate'],r['knockbackBounceRate'],r['isNoDamageMotion'])
        if any(k) and str(r['id']) in GJ['npc']: L.append('npc %d %s'%(r['id'],' '.join('%g'%x for x in k)))
    L+=['fall %d 0 %s'%(k,' '.join(str(r['id']) for r in load('NpcParam') if r['fallDamageDump']==k and str(r['id']) in GJ['npc'])) for k in (75,100)]
    L+=by('wep',[r for r in load('EquipParamWeapon') if str(r['id']) in GJ['wep']],lambda r:(r['guardLevel'],r['guardKnockbackCutRate'],r['guardKnockbackBackslash']))
    L+=by('arm',[r for r in load('EquipParamProtector') if str(r['id']) in GJ['arm']],lambda r:(r['knockBack'],))
    for r in load('BehaviorParam'):
        v,j=str(r['variationId']),str(r['behaviorJudgeId']); a=P.get(r['atkParamId'])
        if r['refType']==0 and a and not a['ignoreAtkType'] and r['atkType'] in(0,1,2) and G.get(v,{}).get(j,[None])[0]==r['atkParamId']: L.append('type %s %s %d'%(v,j,r['atkType']))
    for c in sorted(os.listdir(CHR)):
        F=[CHR+c+'/'+x for x in sorted(os.listdir(CHR+c)) if x.endswith('.anibnd')] if c=='c0000' else [CHR+'%s/%s.anibnd'%(c,c)]
        if not c.startswith('c') or not os.path.exists(F[0]): continue
        for n,b in sorted({n:b for f in F for n,b in bnd(f).items()}.items()):
            if not n.endswith('.tae') or not n.isascii(): continue
            for k,ev in sorted(events(b).items()):
                Z=blows(b,k); J=(GJ['moves'].get(n[:-4],{}).get(str(k)) or {}).get('hit') or []
                if n[0]=='c' and [[x[0],x[1],x[2]] for x in Z]==J and any(p[3]!=q[3] and p[0]<q[1] and q[0]<p[1] for p in Z for q in Z): L+=['slot %s %d %d %d'%(n[:-4],k,i,x[3]) for i,x in enumerate(Z) if x[3]]
                H=sorted({(s,e) for s,e,ty,a in ev if ty==0 and a==7}); L+=['hold %s %d %.3f %.3f'%(n[:-4],k,s,e) for s,e in H if len(H)>1]
                for s,e,ty,a in ev:
                    if ty==0 and a in KINDS: L.append('%s %s %d %.3f %.3f'%(KINDS[a],n[:-4],k,s,e))
    L=list(dict.fromkeys(L)); open(out,'w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n'); print({t:sum(x.startswith(t+' ') for x in L) for t in('atk','patk','push','ppush','npc','wep','arm','type','weak','firm','soft','hold','slot')},'->',out)
if __name__=='__main__': main(sys.argv[1] if len(sys.argv)>1 else B+'NexusUE/Content/Ds/Data/fightx.txt')
