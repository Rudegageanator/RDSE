import glob,os,io,sys,re; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/out')
from PIL import Image
O='E:/DemonsSouls/source/nexus_ue/export_fx2/'; D='E:/DemonsSouls/data/textures_dds/'
def dds(p,o):
    b=bytearray(open(p,'rb').read()); f=b[128]; b[128]={72:71,75:74,78:77,99:98}.get(f,f); im=Image.open(io.BytesIO(bytes(b))); im.load(); im.save(o); return im,f
if __name__=='__main__':
    import fx2_run as R
    S={}
    for f in R.F:
        for e in R.emitters(f.split('/')[-1]):
            for p in e['paths']:
                if p.endswith('.ctxr'): S[p]=1
    for p in S:
        n=p.split('/')[-1][:-5]; q=D+p[2:].replace('/****/','/_ps5/')[:-5]+'.dds'
        if not os.path.exists(q): q2=glob.glob(D+'**/'+n+'.dds',recursive=True); q=q2[0] if q2 else q
        try: im,f=dds(q,O+n+'.png'); print(n,im.size,im.mode,'dxgi',f,im.getextrema())
        except Exception as x: print('FAIL',p,os.path.exists(q),type(x).__name__,x)
