import sys,collections; R='E:/DemonsSouls/source/nexus_ue/'; mine=sys.argv[1:]==['mine']; D=R+('out/next/clips/src/' if mine else 'NexusUE/')+'Content/Ds/Data/'; L0=R+'NexusUE/Content/Ds/Data/'
import os
F=['fxg.txt','fxmore.txt','fxg_tk.txt','fxg_all.txt','fxg_blood.txt','fxg_impact.txt']; K=collections.defaultdict(list); rows=[]; first={}
for f in F:
    p=D+f if os.path.exists(D+f) else L0+f
    if not os.path.exists(p): continue
    cur=None
    for n,l in enumerate(open(p,encoding='utf8',errors='replace'),1):
        w=l.split()
        if not w: continue
        if w[0]=='K': cur=(w[1],f,n)
        elif w[0] in('F','L','P','I') and cur: K[cur].append(' '.join(w))
        elif w[0]=='C': cur=None
        elif w[0] in('V','clip') and len(w)>5: cur=None; rows.append((w[0],w[1],int(w[2]),float(w[3]),w[4],w[5],f,n))
        else: cur=None
names=collections.defaultdict(list)
for (k,f,n),v in K.items(): names[k].append((f,n,v))
import re
def nr(n):
    m=re.search(r'(?:^|_|f)0*(\d{4,6})$',n); return 'nr '+m[1] if m else n
def hold(k):
    s=set(); g=names.get(k)
    if not g: return {nr(k)}
    for l in g[-1][2]:
        w=l.split()
        if w[0]=='F': s.add(nr(w[1][2:] if w[1].startswith('g:') else w[1]))
    return s or {k}
two={k:v for k,v in names.items() if len(v)>1 and len({tuple(x[2]) for x in v})>1}
G=collections.defaultdict(list)
for r in rows: G[r[1],r[2],round(r[3],3)].append(r)
n=0; out=[]
for key,v in sorted(G.items()):
    for i in range(len(v)):
        for j in range(i+1,len(v)):
            a,b=v[i],v[j]; c=hold(a[4])&hold(b[4])
            if c: n+=1; out.append((key,a,b,sorted(c)))
if __name__=='__main__':
    print(len(rows),'rows |',n,'pairs with the same effect at the same moment (any bone) | kits defined twice with different contents',len(two),list(two)[:5])
    for key,a,b,c in out: print('  %s clip %d %.4f s'%key,a[5],b[5],'|',a[0],a[4],'(%s:%d)'%(a[6],a[7]),'+',b[0],b[4],'(%s:%d)'%(b[6],b[7]),'| both hold',c[:3])
