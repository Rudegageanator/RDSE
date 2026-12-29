import sys,os; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/out'); os.chdir('E:/DemonsSouls/source/nexus_ue/out')
import lt_lights as Q, lt_dump as L
o=[]
for lev,g in Q.G.items():
    for p in L.files(g):
        if 'm08_00_sewers' not in p: continue
        for x in L.B.tree(p):
            for c in x.c:
                a=L.comp(c)
                if a[0]!='Light' or a[1]!='DirectionalBoxLight': continue
                d=dict(a[2]); d.update(d.get('#cf2f8634',{})); 
                if 'Brightness' not in d or 'GoboTexture' not in str(a[2]): continue
                t,s=L.B.xform(x); u=lambda i:[t[i],t[i+2],t[i+1]]; C=d['#fd4b7b3d']['Color']
                v=[100*q for q in u(9)]+u(0)+u(3)+u(6)+[100*abs(z) for z in s]+C[:3]+[d['Brightness'],d['#462b11a6'],d['#472b1339'],d['#442b0e80']]
                o.append('X '+' '.join('%g'%round(float(q),4) for q in v)+' '+x.n.replace(' ','_'))
o=sorted(set(o)); f='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/look_Tutorial.txt'; b=open(f,newline='').read(); nl='\r\n' if '\r\n' in b else '\n'; b=nl.join(l for l in b.split(nl) if not l.startswith('X ')).rstrip()+nl+nl.join(o)+nl; open(f,'w',newline='').write(b); print(*o,sep='\n')
