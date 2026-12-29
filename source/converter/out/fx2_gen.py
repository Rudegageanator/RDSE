import sys,json,re; from fx2_dec import *
def tree(p):
    D=dump(p); ch={}
    for x in D: ch.setdefault(x[3],[]).append(x[0])
    def sub(i): 
        r=[i]
        for j in ch.get(i,[]): r+=sub(j)
        return r
    return D,ch,sub
def bc(x): return [b for c in x[6] if c[0]=='BroadcastEvent' or 'Broadcast' in c[2] for b in (c[2].get('Broadcast') if isinstance(c[2].get('Broadcast'),list) else [])]
def fx(x):
    s=json.dumps(x[6]); return sorted({a.split('/')[-1] for a in re.findall(r'\$/[^"]+\.(?:cprt|cmat|cesm|cgpr|cmdl)',s)})+['Light' for c in x[6] if c[0]=='Light']
if __name__=='__main__':
    D,ch,sub=tree(sys.argv[1])
    for x in D:
        b=bc(x)
        if b and x[0]:
            k=[(D[j][1],fx(D[j])) for j in sub(x[0])]; k=[q for q in k if q[1]]
            print(x[0],x[1],b,k)
