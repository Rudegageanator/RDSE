import sys,os,re,glob; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import b12_scene as B12
from b12_scene import S,C,cmsh,P,low,model,mesh,suf,names11,rooms,world
LV=os.environ.get('LV','m02_02')
NAME=__import__('json').load(open(os.path.dirname(os.path.abspath(__file__))+'/lv_names.json')) or {'m02_02':'Boletaria13','m02_03':'Boletaria14','m03_00':'Stonefang20','m03_01':'Stonefang21','m03_02':'Stonefang22','m03_03':'Stonefang23',
      'm04_00':'Latria31','m04_01':'Latria32','m04_02':'Latria33','m05_00':'Storms41','m05_01':'Storms42','m05_02':'Storms43',
      'm06_00':'Valley51','m06_01':'Valley52','m06_02':'Valley53'}
R=B12.R; D=B12.D; BOL=B12.BOL; OUT=R+'export_'+LV+'/'; W2=B12.W2; W1=D+'other/scripts/worlds/'+LV+'_00_00/'
def _rooms():
    n=set()
    for p in glob.glob(W1+'*/_cmn/*.cgpr')+glob.glob(W1+'_cmn/*.cgpr'): n.add(os.path.basename(p)[:-5])
    return n
ALL=_rooms()
COL=next((r for r in sorted(ALL) if r.endswith('_collision')),None)
LOW=sorted(r for r in ALL if r.endswith('_low'))
ROOMS=sorted(r for r in ALL if r not in LOW and r!=COL and not r.endswith('_legacy_instances'))
VISTA={r for r in ROOMS if 'vista' in r}
if os.environ.get('LOWSET')=='1': ROOMS=LOW; OUT=R+'export_'+LV+'low/'; VISTA=set()
