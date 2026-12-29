import sys,os,re
sys.path.insert(0,os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','tools'))
from tae_data import bnd
from bnd3 import bnd as bnd3
import game_data
W=(207000,207005,210000,210005,211000,211001,211009,213000,305000,403000,510000,602000)
OUT='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'
def clean(b):
    s=re.sub(r'--\[\[.*?\]\]|--[^\n]*','',b.decode('shift_jis','replace'),flags=re.S); s='\n'.join(x.rstrip() for x in s.replace('\r','').split('\n') if x.strip())
    return ''.join(c if ord(c)<128 else '?' for c in s)
def rows():
    df=game_data.defs()
    for k,b in bnd3(game_data.D+'param/gameparam/gameparamna.parambnd').items():
        if k.startswith('NpcThinkParam'): return game_data.param(b,df)[1]
    return []
def main():
    B={}
    for m in('m02','m01','m03','m04','m05','m06'):
        f='E:/DemonsSouls/data/scripts/cp11demonssouls/dvdroot/script/%s.luabnd'%m
        if os.path.exists(f):
            for n,b in bnd(f).items(): B.setdefault(n,b)
    T=[]; N={}
    for i in W:
        b=B.get('%06d_logic.lua'%i)
        if b is None: print('  no script',i); continue
        s=clean(b); r=re.search(r'REGISTER_LOGIC_FUNC\s*\(\s*\w+\s*,\s*"(\w+)"\s*,\s*"(\w+)"\s*\)\s*;?',s)
        if not r: print('  no names',i); continue
        N[i]=r.groups(); T.append(s.replace(r[0],'').strip())
    L=[(t['id'],*N[t['logicId']]) for t in rows() if t['logicId'] in N]; os.makedirs(OUT,exist_ok=True)
    open(OUT+'minds.lua','w',encoding='utf8',newline='\n').write('\n'.join(T)+'\n'); open(OUT+'minds.txt','w',encoding='utf8',newline='\n').write(''.join('%d %s %s\n'%x for x in sorted(L)))
    print('minds: %d scripts, %d kinds of creatures'%(len(N),len(L)))
    if len(N)<len(W) or not L: sys.exit(1)
main()
