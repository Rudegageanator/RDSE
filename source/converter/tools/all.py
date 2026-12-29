import sys,glob,collections; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); import cmsh
c=collections.Counter(); ex={}
for f in glob.glob('E:/DemonsSouls/data/models/levels/m01_nexus/**/*.cmsh',recursive=True):
    try: cmsh.read(f); k='ok'
    except Exception as e: k=type(e).__name__+' '+str(e)[:24]
    c[k]+=1; ex.setdefault(k,f)
for k,v in c.most_common(15): print(v,k,ex[k][-80:])
