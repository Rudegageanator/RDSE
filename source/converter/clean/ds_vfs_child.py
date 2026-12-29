import os,json,runpy,sys
import ds_vfs as _V
if not _V.G: _V.child(json.loads(os.environ['DS_CHILD']))
globals().update({k:v for k,v in runpy.run_module(json.loads(os.environ['DS_CHILD'])['tool'],run_name='__mp_main__').items() if not k.startswith('__')})
