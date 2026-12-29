import sys,re
sys.path.insert(0,'.')
import fx2_ids as I
R=I.raw('cp11effects.crmp'); N=I.ids('cp11effectnames.crmp')
for P in ('$/CP11DEMONSSOULS/SFX/OUTPUTDATA/MAIN/EFFECT/F%07d.FFX','$/CP11DEMONSSOULS/DVDROOT/SFX/OUTPUTDATA/MAIN/EFFECT/F%07d.FFX','SFX/OUTPUTDATA/MAIN/EFFECT/F%07d.FFX','N:\\DEMONSSOUL\\DATA\\SFX\\OUTPUTDATA\\MAIN\\EFFECT\\F%07d.FFX'):
    if I.fnv(P%300) in R: break
else: P=None
E={i:R[h] for i in range(0,400000) for h in (I.fnv(P%i),) if h in R} if P else {}
if __name__=='__main__':
    print(P,len(E),len(R))
    for a in sys.argv[1:]:
        for i in sorted(set(E)|set(N)):
            if a.isdigit() and int(a)==i or not a.isdigit() and re.search(a,str(E.get(i))+' '+str(N.get(i)),re.I): print(i,E.get(i),'|',N.get(i))
