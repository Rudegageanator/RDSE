import sys,os,re,glob,json,struct
import numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; os.chdir(R); sys.path.insert(0,R+'tools'); import cmsh, brk_props as BP
WHERE={"Latria33":{"tol_vg_debris_rock_a":"Latria32","tol_vg_debris_rock_b":"Boletaria","tol_vg_debris_rock_c":"Latria32","tol_vg_debris_rock_d":"Latria32","tol_vg_debris_rock_e":"Boletaria","tol_vg_debris_rock_f":"Boletaria","tol_vg_debris_tile_a":"Boletaria","tol_vg_debris_tile_b":"Boletaria","tol_vg_debris_tile_c":"Boletaria"},"Storms41":{"vg_moss_sos_01":"Veg","vg_moss_sos_02":"Veg","vg_moss_sos_03":"Veg","vg_moss_sos_04":"Veg","vg_moss_sos_05":"Veg","vg_moss_sos_06":"Veg","grass_sos_short_01":"Storms41","grass_sos_short_02":"Storms41","grass_sos_short_03":"Storms41","vod_mushroom_small_a":"Storms41","vod_mushrooms_medium_a":"Storms41","vod_barnacles_mid":"Veg","vod_barnacles_dense":"Veg"}}
DIR=os.environ.get('VEG_OUT','NexusUE/Content/Ds/veg')
D='E:/DemonsSouls/data/'; VG=D+'models/virtualgeo/'
f32=lambda b,i: struct.unpack_from('<f',b,i)[0]
def group(n):
    b=open(VG+'modeldata/_cmn/'+n,'rb').read(); r=[]
    for m in re.finditer(rb'\$/[\x20-\x7e]+?/([a-z0-9_]+)\.cmdl',b):
        s=b[m.end():m.end()+110]; g=lambda t,k,d: (lambda i: d if i<0 else struct.unpack_from(k,s,i+5)[0])(s.find(bytes.fromhex(t)+b'\4'))
        sh=s.find(bytes.fromhex('27399a8301')); r.append((m[1].decode(),max(1,g('a106928d','<i',1)),g('118e5228','<f',1.),g('f23f445f','<f',.2),int(sh>=0 and s[sh+5])))
    return r
def vset(n):
    b=open(VG+'leveldata/_cmn/'+n,'rb').read(); r=[]
    for m in re.finditer(rb'\$/virtualgeo/modeldata/\*\*\*\*/([a-z0-9_]+\.cvmg)',b):
        s=b[m.end():m.end()+75]; i=s.find(bytes.fromhex('f387e51f04')); j=s.find(bytes.fromhex('e3a5bdcd04')); r.append((m[1].decode(),struct.unpack_from('<I',s,i+5)[0],f32(s,j+5)))
    return r
def rooms(lv):
    O={}
    for f in glob.glob(D+'other/scripts/worlds/'+lv+'/*/_cmn/*.cgpr'):
        b=open(f,'rb').read()
        for m in re.finditer(rb'\$/virtualgeo/leveldata/\*\*\*\*/([a-z0-9_]+\.cvgs)',b):
            p=[x for x in re.finditer(rb'/([a-z0-9_ ]+)\.cmdl',b[max(0,m.start()-700):m.start()])]
            if p: O.setdefault(os.path.basename(f)[:-5],[]).append((p[-1][1].decode(),m[1].decode()))
    return O
IDX={}
def load(n):
    if not IDX:
        for r_,d_,f_ in os.walk(D+'models/levels'):
            d_.sort()
            for x in sorted(f_):
                if x.endswith('.cmsh'): IDX.setdefault(x,os.path.join(r_,x).replace('\\','/'))
    c=re.sub(r'_[0-9a-f]{8}$','',n); p=IDX.get(c+'_instalod0.cmsh') or IDX.get(c+'.cmsh')
    if not p: return None
    r=cmsh.read(p); b=open(p,'rb').read(); i=b.find(b'0SOP'); k=struct.unpack_from('<H',b,i-8)[0]
    for j in range(k):
        o=i+24*j; t=b[o:o+4][::-1].decode(); f,kd,off,sz=struct.unpack_from('<HHQQ',b,o+4)
        if t.startswith('COL'): r[t]=np.frombuffer(b,'u1',sz,i-8+off).reshape(-1,4)
    return r
def ROOMS(lv):
    O=rooms(lv); D_='E:/DemonsSouls/data/other/scripts/worlds/'
    for f in sorted(glob.glob(D_+lv+'/*/_cmn/*.cgpr')):
        room=os.path.basename(f)[:-5]
        for x in BP.tree(f):
            g=BP.comp(x,'VirtualGeometry','GroundClutter'); m=BP.comp(x,'Model','Static')
            if not g or not m: continue
            s_=g.txt('VirtualGeometrySetup'); md=m.txt('Instance','Model')
            if not s_ or not md: continue
            k=(re.sub(r'\.cmdl$','',md.split('/')[-1]),s_.split('/')[-1])
            if k not in O.setdefault(room,[]): O[room].append(k)
    return O
def main(Map,exp,levels,OFF=0.0):
    J=json.load(open(exp+'/scene.json',encoding='utf8')); have=set(WHERE[Map]); rng=np.random.default_rng(7); out={}; miss={}; log=[]
    near=[i['t'][9:12] for i in J['inst'] if re.search('debris|fern|grass_thorned|weeds_bol|stone_block|rubble|t1_|t2_|crate|barrel',i['m'])]; near=np.array(near); cell={(int(a[0]//6),int(a[2]//6)) for a in near}
    for lv in levels:
        R=ROOMS(lv)
        for room,L in R.items():
            todo=dict(L); sets={s for _,s in L if 'moss' not in s and 'vista' not in s}
            for i in J['inst']:
                if i['r']==room and i['m'] not in todo and re.search('ground|floor|virt',i['m']) and len(sets)==1: todo[i['m']]=next(iter(sets))
            for m,s in todo.items():
                T=[i for i in J['inst'] if i['r']==room and i['m']==m]
                try: r=load(m)
                except Exception as e: log.append((m,'unread',str(e)[:50])); continue
                if not T or r is None or 'COL2' not in r: log.append((m,s,'no place' if not T else 'no paint')); continue
                P0=r['pos']; tri=r['idx'].reshape(-1,3); C=r['COL2'][:,:3]/255.
                if C.mean()<.002: continue
                for inst in T:
                    t=np.array(inst['t']).reshape(4,3); P=(P0*np.array(inst['s']))@t[:3]+t[3]; A,B,Cc=P[tri[:,0]],P[tri[:,1]],P[tri[:,2]]; N=np.cross(B-A,Cc-A); ar=np.linalg.norm(N,axis=1)/2; N=N/np.maximum(2*ar[:,None],1e-9)
                    if np.sum(N[:,1]*ar)<0: N=-N
                    for g,ch,sp in vset(s):
                        if ch>2 or sp<=0: continue
                        G=[x for x in group(g)]; G=[(re.sub(r'_[0-9a-f]{8}$','',x[0]),)+x[1:] for x in G]; ok=[x for x in G if x[0] in have]
                        for x in G:
                            if x[0] not in have: miss[x[0]]=miss.get(x[0],0)+1
                        if not ok: continue
                        w=C[tri][:,:,ch]; ex=ar*w.mean(1)/(sp*sp)*(N[:,1]>.35 if 'moss' not in s else 1); n=rng.poisson(np.minimum(ex,4e5)); k=np.repeat(np.arange(len(tri)),n)
                        if not len(k): continue
                        u,v=rng.random(len(k)),rng.random(len(k)); f=u+v>1; u[f],v[f]=1-u[f],1-v[f]; q=A[k]+(B-A)[k]*u[:,None]+(Cc-A)[k]*v[:,None]; mw=w[k,0]*(1-u-v)+w[k,1]*u+w[k,2]*v; keep=rng.random(len(k))<mw/np.maximum(w[k].mean(1),1e-6)
                        keep&=np.array([(int(a//6),int(c//6)) in cell for a,c in zip(q[:,0],q[:,2])],bool); k,q,mw=k[keep],q[keep],mw[keep]
                        W=np.array([x[1] for x in ok],float); pick=rng.choice(len(ok),len(k),p=W/W.sum())
                        for j,x in enumerate(ok):
                            z=pick==j; c=z.sum()
                            if not c: continue
                            nn=N[k[z]]*.6+np.array([0,.4,0]); nn/=np.linalg.norm(nn,axis=1)[:,None]; n3=nn[:,[0,2,1]]; yaw=rng.random(c)*2*np.pi
                            qx,qy,qw=-n3[:,1],n3[:,0],1+n3[:,2]; l=np.sqrt(qx*qx+qy*qy+qw*qw); qx,qy,qw=qx/l,qy/l,qw/l; cz,sz=np.cos(yaw/2),np.sin(yaw/2)
                            Q=np.stack([qx*cz+qy*sz,qy*cz-qx*sz,qw*sz,qw*cz],1); S=x[2]*(1+x[3]*(rng.random(c)*2-1))*(.75+.25*np.minimum(1,mw[z]*1.5)); U=np.stack([q[z][:,0]*100,q[z][:,2]*100,(q[z][:,1]-OFF)*100],1)
                            out.setdefault((room,x[0],x[4]),[]).append(np.concatenate([U,Q,np.repeat(S[:,None],3,1),np.full((c,1),6500.)],1).astype('<f4'))
                        log.append((room,m[:40],g,len(k)))
    os.makedirs(DIR,exist_ok=True)
    with open(DIR+'/%s.bin'%Map,'wb') as f:
        f.write(struct.pack('<4sI',b'DSV2',len(out)))
        for (rm,n,sh),v in out.items():
            a=np.concatenate(v); a=a[np.lexsort((a[:,1]//1500,a[:,0]//1500))]; q_='%s/SM/%s/%s/StaticMeshes/%s'%(WHERE[Map][n],n,n,n); p='/Game/'+q_+'.'+q_.split('/')[-1]; e=p.encode(); w=rm.encode(); f.write(struct.pack('<IIf',len(e),sh,0.)+e+struct.pack('<I',len(w))+w+struct.pack('<I',len(a))+a.tobytes())
    for l in log: print(*l)
    print(Map,'plants',sum(len(a) for v in out.values() for a in v),len({k[1] for k in out}),'kinds in',len({k[0] for k in out}),'rooms','models not imported',miss)
if __name__=='__main__':
    for w in sys.argv[1:] or ('Storms41','Latria33'): lv={'Storms41':'m03_01','Latria33':'m04_02'}[w]; main(w,'export_'+lv,[lv+'_00_00'])
