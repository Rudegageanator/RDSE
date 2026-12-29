from fx2_hits import *
import itertools
MAT={0:'default',1:'stone_outdoor',2:'stone_indoor',3:'earth',4:'wood',5:'grass',6:'gravel',7:'snow',8:'ice',9:'metal',10:'sand',11:'flesh_fresh',14:'rotted_wood',20:'water(20)',21:'water_ankle',22:'swamp',23:'poison_swamp',24:'mud',25:'shining_water',26:'chimera_swamp',27:'lava',28:'cloth',29:'none(29)',30:'ceramic',31:'glass',32:'bone',33:'metal(33)',34:'flesh',37:'nexus_portal'}
ATK=['Iron','Wood','Body','Fire','Energy','None']; KIND=['Slashing','Piercing','Blowing']; SIZE=['Small','Large']
WT=['|'.join(q) for q in itertools.product(ATK,KIND,SIZE)]
U=lambda L:sorted({x for x in L if x[0]!='?'})
def tables():
    R={}
    T,S,V=ex('weapon_hiteffects_environment.cesm'); R['environment']={}
    for m in (1,2,3,4,5,6,9,10,14,21,25,28,30,34): R['environment'][MAT[m]]={w:U(out(T,S,V,6,dict(dmgInfo_hitMaterial=m,weapon=w))) for w in WT}
    R['arrow_on_environment']={b:{MAT[m]:U(out(T,S,V,1287,dict(dmgInfo_hitMaterial=m,dmgInfo_bulletId=i,activeWeapon=0))) for m in(1,2,3,4,5,9,14,21,34)} for b,i in (('default arrow / bolt (bullet 200,201,202,203,207..212,301,302,306,150,151,158)',200),('fire arrow (204)',204),('poison arrow (205)',205),('magic arrow (206)',206),('fire bottle (305,152)',305),('1001 ballista',1001),('fire spray 105',105))}
    T,S,V=ex('weapon_hiteffects_character.cesm'); R['armour']={}
    for m in range(50,63): R['armour'][str(m)]={w:U(out(T,S,V,31,dict(dmgInfo_defMaterialSE=m,weapon=w))) for w in WT}
    R['arrow_on_armour']={str(b):{str(m):U(out(T,S,V,397,dict(dmgInfo_bulletId=b,dmgInfo_defMaterialSE=m))) for m in range(50,63)} for b in(200,204,205,206)}
    T,S,V=ex('weapon_hiteffects_blood.cesm'); R['blood']={}
    for c in(0,2000,2010,2020,5000,5001,1030,3110,5120): R['blood'][str(c)]={w:U(out(T,S,V,618,dict(dmgInfo_defModelId=c,weapon=w,dmgInfo_defPhantomForm=0,dmgInfo_defGuarding=0))) for w in WT}
    return R
if __name__=='__main__':
    R=tables(); json.dump(R,open('fx2_hits.json','w'),indent=0); P=set()
    for k,d in R.items():
        for m,v in d.items():
            g=collections.defaultdict(list)
            for w,x in v.items(): g[' + '.join(x)].append(w); P|=set(x)
            if k in('armour','blood'): print(k,m,{a:(b if len(b)<9 else len(b)) for a,b in g.items()})
    print(len(P),sorted(P)[:300])
    X=pickle.load(open('fx2_prefabs.pkl','rb')) if 0 else __import__('pickle').load(open('fx2_prefabs.pkl','rb')); by={p.split('/')[-1][:-5]:p for p in X}; C=collections.Counter()
    for p in P:
        if p not in by: print('not found',p); continue
        for a in re.findall(r'[\w]+\.cprt',json.dumps([e[6] for e in X[by[p]]])): C[a]+=1
    print(len(C),C.most_common(200))
