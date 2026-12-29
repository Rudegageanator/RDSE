from fx2_trace import *
def arm3(p,force=None):
    t=Rn.LV(Rn.G.compile_('fx2_hlsl/'+p+'.hlsl')).split('\n'); o=[]; n=0
    for i,x in enumerate(t):
        o.append(x); m=re.match(r'( *)m=\(1 if',x)
        if m: o.append(m[1]+('m=FC(%d,A,B,m,act)'%i))
    ns=dict(vars(Rn.G)); ns['FC']=fc; exec(compile('\n'.join(o),p,'exec'),ns); Rn.GR.PRG[p]=ns; return t
FL={}
def fc(ln,a,b,m,act):
    LOG.append((ln,a,b,m)); return (FL[ln] if act else m) if ln in FL else m
def find(e,vals={},age=.5):
    t=arm3(e['prog']+'_1'); P=par(e); T={'u':.5,'start':int(20000-1000*age),'par':P,'burst_index':-1}; FL.clear(); LOG.clear(); spawn(e,20.,T,seed=1,idx=4); L=list(LOG); R=[]
    for ln in dict.fromkeys(x[0] for x in reversed(L)):
        x=[y for y in L if y[0]==ln][-1]; FL.clear(); FL[ln]=1-x[3]; LOG.clear()
        try: m,g=spawn(e,20.,T,seed=1,idx=4)
        except Exception: continue
        if pstate(g) is not None and any(g.get('?2700',g.get('?2400',{})).values()): R.append((ln,x[1],x[2],x[3],t[ln].strip()[18:40]))
    FL.clear(); return R
if __name__=='__main__':
    J=json.load(open('fx2_game_sim.json'))
    for f in J:
        for i,(n,o) in enumerate(J[f]['emitters'].items()):
            if (o.get('samples') or [0])[0]==0 and not o.get('sim_error'):
                try: print(f,'|',n,'|',find(emitters(f)[i])[:4],flush=True)
                except Exception as x: print(f,n,repr(x)[:100])
