import sys,os,json,math,ast,struct,re
B='E:/DemonsSouls/source/nexus_ue/'; H=B+'out/fxaudit/'; DD=B+'NexusUE/Content/Ds/Data/'
def helpers(cap):
    src=open(B+'tools/fxg_export.py',encoding='utf8').read().replace('*(1 if not child else 4),6000))','*(1 if not child else 4),CAP))'); assert 'CAP))' in src
    tr=ast.parse(src); ns={'CAP':cap}
    exec('import json,re,math,os,struct',ns); ns['__file__']=B+'tools/fxg_export.py'
    for nd in tr.body:
        if isinstance(nd,ast.FunctionDef) and nd.name in('mm','model_rows','ripple_row','births','layer'): exec(compile(ast.Module([nd],[]),'fxg_export','exec'),ns)
        if isinstance(nd,ast.Assign) and isinstance(nd.targets[0],ast.Name) and nd.targets[0].id in('SOFT','AX','FO','num','MD','nn'): exec(compile(ast.Module([nd],[]),'fxg_export','exec'),ns)
    ns['tex']=set(); return ns
def effect(ns,e,f,name=None,skip=None):
    out=[]; ns['out']=out; out.append('C g:'+(name or e)); ns['EFF']=e; ns['EXT']=[]; ems=dict(f['emitters']); par=None; i=0; ns2=[]
    for m,d in ems.items():
        b=d.get('burst'); op=[k['op'] for k in d.get('curves') or [] if 'op' in k]; lasting=any(x.get('rate_per_s') for x in ems.values())
        if lasting and isinstance(b,list) and len(b)==1 and b[0]==[0.0,1.0] and not d.get('rate_per_s') and ('1 constant' in m or (op and min(op)==max(op) and 'arent' not in m and 'distortion' not in m.lower() and not d.get('start_mesh'))): d['stay']=1
    for m in sorted(ems,key=lambda m:bool(ems[m].get('child_of_parent'))):
        d=ems[m]
        if not d.get('life_s') or d.get('sim_error') or 'samples' not in d: (skip if skip is not None else ns2).append(e+'/'+m+' (not measured: %s)'%(d.get('sim_error') or 'no life/samples')); continue
        try: r=ns['layer'](d,m,par,ems)
        except Exception as x: (skip if skip is not None else ns2).append(e+'/'+m+' (layer() failed: %s)'%repr(x)[:80]); continue
        if r is None: (skip if skip is not None else ns2).append(e+'/'+m+' (left out by layer(): model shown by the game / invisible parent / distortion-from-texture / height field)'); continue
        kid=any(x.get('child_of_parent') for x in ems.values())
        if not d.get('child_of_parent') and kid and ('parent' in m.lower() or (d.get('samples') or [0,0])[1]==0): bs,rt=ns['births'](d); par=(i,max(1,bs[-1][1] if bs else rt*r[1]),r[1]); out[-1]+=' 1'
        if ns['EXT'][-1]: out.append(ns['EXT'][-1])
        z=ns['FO'].get(e,{}).get(m)
        if z and (z['follow'] or (z['fade'] is not None and z['fade']>=0)): out.append('Y %d %.4g'%(z['follow'],-1 if z['fade'] is None else z['fade']))
        i+=1
    return out if len(out)>1 else []
if __name__=='__main__':
    A=json.load(open(H+'all_fx.json',encoding='utf8')); ns=helpers(20000); L=['# effects measured by out/fxaudit/sim_all.py (original particle programs), lines by tools/fxg_export.py layer() with the cap 20000']; skip=[]; tex=set()
    for e,f in A.items():
        if not f.get('emitters'): skip.append(e+' (no emitters in the file)'); continue
        L+=effect(ns,e,f,skip=skip)
    tex|=ns['tex']
    J=json.load(open(B+'export_fx2/gameplay_fx.json',encoding='utf8'))['effects']; have={l.split()[1][2:] for l in open(DD+'fxg.txt',encoding='utf8') if l.startswith('C g:')}
    caps=[]; CL=[]; n6=helpers(6000)
    for e,f in J.items():
        if e not in have or not any((d.get('max_alive') or 0)>6000 for d in f['emitters'].values()): continue
        a=effect(n6,e,json.loads(json.dumps(f)),skip=[]); b=effect(ns,e,json.loads(json.dumps(f)),name=e+'__full',skip=[])
        na=[int(float(l.split()[7])) for l in a if l.startswith('E ')]; nb=[int(float(l.split()[7])) for l in b if l.startswith('E ')]
        mx=[d.get('max_alive') for d in f['emitters'].values()]
        if na!=nb: caps.append('%s: particles per layer %s -> %s (original max %s)'%(e,na,nb,mx)); CL+=b
        else: caps.append('%s: unchanged %s (original max %s; births x life stay under 6000)'%(e,na,mx))
    tex|=ns['tex']
    open(H+'fx_layers.txt','w',newline='\n').write('\n'.join(L+['# cap raised (original max above 6000): second configs, played through the kits of the same name']+CL)+'\n')
    open(H+'caps.txt','w').write('\n'.join(caps)+'\n'); open(H+'layers_left_out.txt','w').write('\n'.join(skip)+'\n'); json.dump(sorted(tex),open(H+'tex_used.json','w'))
    print('layers',sum(l.startswith('E ') for l in L),'configs',sum(l.startswith('C ') for l in L),'cap changed',sum(1 for c in caps if '->' in c),'of',len(caps),'left out',len(skip))
