import sys,re,struct,collections; sys.path.append('E:/DemonsSouls/source/nexus_ue/tools'); sys.path.insert(0,'.')
import cgpr,glob,fx2_doors as D
def jp(n):
    try: return n.encode('cp1252').decode('utf8')
    except Exception: pass
    try: return n.encode('latin1').decode('utf8')
    except Exception: return n
def legacy(m):
    p=glob.glob('E:/DemonsSouls/data/other/scripts/worlds/%s_00_00/_cmn/%s_00_00_legacy_instances.cgpr'%(m,m))[0]
    b=open(p,'rb').read(); c,E,_=cgpr.entities(b)
    return [(jp(n),par,{c[i][0]:b[c[i][1]:c[i][1]+c[i][2]] for i in ix}) for n,fl,ix,par in E]
