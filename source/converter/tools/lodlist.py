import re,struct,glob,os,sys
sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools')
import cmsh, numpy as np
M='E:/DemonsSouls/data/models/'
SW=re.compile(rb'(\$/[ -~]*?\.cmsh)\x9a\x4f\xfc\xe7\x04(.{4})',re.S)
def res(p): return M+p[2:].replace('/****/','/_cmn/')
def lods(d):
    b=open(d,'rb').read(); return [(res(m.group(1).decode()),struct.unpack('<f',m.group(2))[0]) for m in SW.finditer(b)]
def info(f):
    try:
        m=cmsh.read(f); r=np.linalg.norm(m['pos'].max(0)-m['pos'].min(0))/2; return len(m['pos']),len(m['idx'])//3,len(m['subs']),round(float(r),2)
    except Exception as e: return repr(e)[:40]
if __name__=='__main__':
    for ch in sys.argv[1:]:
        for d in glob.glob(M+'characters/'+ch+'*/**/*.cmdl',recursive=True):
            print(os.path.basename(d)[:-5],' '.join('%g:%s'%(s,info(p) if os.path.exists(p) else '-') for p,s in lods(d)))
