import re,collections
D='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'
FS=('fxg.txt','fxmore.txt','fxg_impact.txt','fxg_tk.txt','fxg_all.txt','fxg_scene.txt','fxg_magic.txt','fxg_blood.txt','fxg_shake.txt')
K={}; C=collections.defaultdict(list); W={}
for f in FS:
    cur=None
    for l in open(D+f,encoding='utf8'):
        w=l.split()
        if not w: continue
        if w[0]=='K': cur=K[w[1]]=[]; W[w[1]]=f
        elif w[0]=='C': cur=C[w[1]]
        elif w[0] in('V','clip','gen','H','S','goods','#'): cur=None
        elif cur is not None: cur.append(w)
def sets(k): return [w[1] for w in K[k] if w[0]=='F'] if k in K else ['g:'+k]
def loops(k):
    r=[]
    for s in sets(k):
        for w in C.get(s,[]):
            if w[0]=='G' and w[5]=='0' and (float(w[1])>0 or float(w[2])>0): r.append((s,w))
    for w in K.get(k,[]):
        if w[0]=='L':
            n=int(w[10])
            if n==0: r.append(('lamp',w))
            elif float(w[11+2*(n-1)])>9e5 and float(w[12+2*(n-1)])>0: r.append(('lamp',w))
    return r
def last(k):
    m=0
    for s in sets(k):
        for w in C.get(s,[]):
            if w[0]=='G' and int(w[9]): m=max(m,float(w[10+2*(int(w[9])-1)]))
    return m
