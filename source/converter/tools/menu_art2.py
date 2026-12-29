import re,glob,os,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import menu_art as M
from ui_atlas import ctal,pages,A
from PIL import Image
R=M.R; N=set()
for f in glob.glob(R+'other/ui/**/*.cgpr',recursive=True)+glob.glob(R+'other/ui/**/*.cesm',recursive=True):
    N|={m.decode() for m in re.findall(rb'(?:Tex_|Underline|CC_)[A-Za-z0-9_]+',open(f,'rb').read())}
X=set(N)
for s in N:
    for k in range(1,len(s)):
        if s[k-1:k+3]=='Tex_': X.add(s[k-1:])
print(len(X),'names',list(A)); 
for a in A:
    P,w,h=pages(A[a][1]); T=ctal(A[a][0]); H={e[0]:e for e in T}; hit=set(); n=0
    for s in sorted(X):
        e=H.get(M.fnv(s))
        if not e: continue
        hit.add(e[0])
        if os.path.exists(M.O+s+'.png'): continue
        u=[v*w for v in e[1][0::2]]; v=[k*h for k in e[1][1::2]]; im=P[e[2]][round(min(v)):round(max(v)),round(min(u)):round(max(u))]
        if abs(u[0]-u[1])>1:
            im=im.transpose(1,0,2)
            if v[0]>v[3]: im=im[:,::-1]
            if u[0]>u[1]: im=im[::-1]
        else:
            if u[0]>u[3]: im=im[:,::-1]
            if v[0]>v[1]: im=im[::-1]
        Image.fromarray(im.copy(),'RGBA').save(M.O+s+'.png'); n+=1
    print(a,len(T),'in atlas',len(hit),'named',n,'new')
