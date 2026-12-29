import os,sys,runpy,json
os.environ['LV']='nexusdeep'; os.environ.setdefault('OPENBLAS_NUM_THREADS','2')
T='E:/DemonsSouls/source/nexus_ue/tools/'; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,T)
DEEP=['m01_00_sec10_beach','m01_00_sec11_beachvista','m01_00_sec12_oldonebelly','m01_00_sec14_oldoneext']
OUT=R+'export_nexusdeep/'
def setup():
    import lv_scene as B
    B.W1=B.D+'other/scripts/worlds/m01_00_00_00/'; assert all(os.path.exists(B.W1+r+'/_cmn/'+r+'.cgpr') for r in DEEP)
    import scene as NX; assert not set(DEEP)&set(NX.ROOMS),'a deep room is in the Nexus build after all'
    B.ROOMS=list(DEEP); B.VISTA={r for r in DEEP if 'vista' in r}; B.LOW=[]; B.COL=None; B.ALL=set(DEEP); assert B.OUT==OUT,B.OUT
    os.makedirs(OUT,exist_ok=True); return B
def step(s):
    B=setup()
    if s in('convert','tex','mats','collision'):
        sys.argv=[T+'lv_%s.py'%s]; runpy.run_path(T+'lv_%s.py'%s,run_name='__main__')
    elif s=='decals':
        src=open(T+'lv_decals.py',encoding='utf8').read(); a="LVS=sys.argv[1:] or"; assert a in src
        src=src.replace("f=R+'export_'+lv+'/others.json'","f=%r"%(OUT+'others.json')).replace("rows=read([lv+'_00_00'])","rows=read(['m01_00_00_00'])").replace("open(R+'export_'+lv+'/decal_placements.json','w')","open(%r,'w')"%(OUT+'decal_placements.json'))
        cwd=os.getcwd(); os.chdir(R+'out'); g={'__name__':'nd_decals','sys':sys}; sys.argv=['lv_decals.py','nexusdeep']
        try: exec(compile(src,'lv_decals(nexusdeep)','exec'),g)
        finally: os.chdir(cwd)
    else: raise SystemExit('step? convert tex mats collision decals all')
    open(OUT+'.done_'+s,'w').write('done')
if __name__=='__main__':
    a=sys.argv[1] if len(sys.argv)>1 else 'all'
    for s in(['convert','tex','mats','collision','decals'] if a=='all' else [a]):
        if a=='all' and os.path.exists(OUT+'.done_'+s): print(s,'already done'); continue
        print('=== nd_scene',s,flush=True); step(s)
    print('ND_SCENE FINISHED',a)
