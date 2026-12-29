import json,os,sys,io
from multiprocessing import Pool
from PIL import Image,ImageStat; Image.MAX_IMAGE_PIXELS=None
E='E:/DemonsSouls/source/nexus_ue/export_tut/'
def one(a):
    k,p=a; f='E:/DemonsSouls/data/textures_dds/'+p[2:].replace('/****/','/_ps5/')[:-5]+'.dds'
    try:
        b=bytearray(open(f,'rb').read())
        if b[84:88]==b'DX10': b[128]={72:71,75:74,78:77,99:98,29:28,91:87}.get(b[128],b[128])
        im=Image.open(io.BytesIO(bytes(b))); im.load(); md=im.mode
        if md not in('RGB','RGBA','L'): im=im.convert('RGB')
        st=ImageStat.Stat(im); mm=[(round(x),round(y)) for x,y in zip(st.mean,st.stddev)]
        if md=='RGBA' and st.extrema[3]==(255,255): im=im.convert('RGB')
        im.save(E+'tex/'+k+'.png',compress_level=1); return k,md,im.size,mm,None
    except Exception as e: return k,None,None,None,repr(e)[:90]
if __name__=='__main__':
    os.makedirs(E+'tex',exist_ok=True); t=json.load(open(E+'scene.json'))['tex']
    with Pool(8) as p: r=p.map(one,list(t.items()),4)
    json.dump({x[0]:x[1:] for x in r},open(E+'tex.json','w')); b=[x for x in r if x[4]]; print('ok',len(r)-len(b),'failed',len(b)); [print(x[0],x[4]) for x in b[:20]]
