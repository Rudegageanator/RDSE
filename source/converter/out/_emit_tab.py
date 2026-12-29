import sys,io,contextlib,glob,os
def totals(s,i,sec=10.,fps=60):
    a=sys.argv; sys.argv=['x']; os.chdir('E:/DemonsSouls/source/nexus_ue/out')
    with contextlib.redirect_stdout(io.StringIO()):
        import _emit as E, fx2_run as RN
        try: em=E.emitters(s)
        except Exception:
            p=next(glob.iglob(RN.P+'**/%s.cprt'%s,recursive=True)); RN.F.append(os.path.relpath(p,RN.P)[:-5].replace('\\','/')); em=E.emitters(s)
        O=E.emit(em[i],fps,sec)
    sys.argv=a; p=0.; tot=0.; B=[]
    for t,w,_ in O:
        v=E.fl(w[1]) if w[1] else 0.
        if v>p+1e-4: tot+=v-p; B.append((round(t,4),tot))
        p=v
    return B
