import sys,os,glob,json,struct,re,collections
import numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'; sys.path[:0]=[R+'out',R+'tools']
import fx2_esm as SM
IRO=R+'NexusUE/Content/Ds/snd_ir/'; WAV=R+'out/reverb_ir/'; DATA=R+'NexusUE/Content/Ds/Data/'
os.makedirs(IRO,exist_ok=True); os.makedirs(WAV,exist_ok=True)

def new_file(path,data):
    if os.path.exists(path):
        if open(path,'rb').read()==data: return False
        raise SystemExit('exists with other content, not written: '+path)
    open(path,'wb').write(data); return True

def irpack(p):
    d=open(p,'rb').read(); mg,v,a,n=struct.unpack_from('<4sIII',d,0); assert mg==b'KPRI' and v==2,p
    out={}
    for i in range(n):
        o=16+i*76; h,=struct.unpack_from('<I',d,o); nm=d[o+4:o+68].split(b'\0')[0].decode(); off,sz=struct.unpack_from('<II',d,o+68); b=o+68+off
        assert d[b:b+4]==b'irf2' and struct.unpack_from('<I',d,b+4)[0]==sz-8
        out[nm]=(h,d[b:b+sz])
    return out
def decode(blob):
    u=struct.unpack_from('<16I',blob,0); f=struct.unpack_from('<16f',blob,0)
    fmt,code,rate,blk,parts,head,tb,db=u[2],u[3],u[4],u[5],u[6],u[13],u[14],u[15]; assert head==128 and 128+tb+db==len(blob)
    bins=np.frombuffer(blob,'<u2',parts,128).astype(int); tot=int(bins.sum()); ch=db//(tot*4); assert ch*tot*4==db
    data=np.frombuffer(blob,'<i2' if fmt==1 else '<f2',db//2,128+tb).astype(np.float64)
    x=np.zeros((ch,parts*blk)); pos=0; tail=0.; whole=0.
    for k in range(parts):
        n=int(bins[k])
        if not n: continue
        X=data[pos:pos+n*ch*2].reshape(ch,n,2); pos+=n*ch*2
        S=np.zeros((ch,blk+1),complex); S[:,:n]=X[...,0]+1j*X[...,1]
        y=np.fft.irfft(S,2*blk,axis=1); tail+=(y[:,blk:]**2).sum(); whole+=(y**2).sum()
        x[:,k*blk:(k+1)*blk]=y[:,:blk]
    x*=f[10]; nz=np.nonzero(np.abs(x).max(0)>0)[0]; x=x[:,:(nz[-1]+1 if len(nz) else 1)]
    return dict(ch=ch,code=code,rate=rate,block=blk,parts=parts,fmt=fmt,floor_db=[f[8],f[9]],scale=f[10],peak=f[11],f12=f[12],inner=blob[64:128].split(b'\0')[0].decode(),
                tail=tail/max(whole,1e-30),peak_check=float(np.abs(x).max()/f[11]) if f[11] else 0.),x
def irf(x,rate):
    ch,n=x.shape; return b'DSIR'+struct.pack('<III',ch,rate,n)+x.T.astype('<f4').tobytes()
def wav(x,rate):
    ch,n=x.shape; body=x.T.astype('<f4').tobytes()
    return b'RIFF'+struct.pack('<I',36+len(body))+b'WAVEfmt '+struct.pack('<IHHIIHH',16,3,ch,rate,rate*ch*4,ch*4,32)+b'data'+struct.pack('<I',len(body))+body

IR={}
for nm,(h,blob) in irpack(D+'other/sound/banks/buss/cp11_buss_cpu.irpack').items():
    info,x=decode(blob); assert info['tail']<0.005,(nm,info['tail']); assert 0.8<info['peak_check']<1.01,(nm,info['peak_check'])
    new_file(IRO+nm+'.irf',irf(x,info['rate'])); new_file(WAV+nm+'.wav',wav(x,info['rate']))
    IR[nm]=dict(file='snd_ir/'+nm+'.irf',hash='%08x'%h,channels=info['ch'],channels_code=info['code'],rate=info['rate'],frames=x.shape[1],seconds=round(x.shape[1]/info['rate'],3),
                block=info['block'],partitions=info['parts'],scale=info['scale'],peak=info['peak'],floor_db=info['floor_db'],f48=info['f12'],inner_name=info['inner'])
    print('IR',nm,x.shape,info['rate'],'tail %.5f peak check %.3f'%(info['tail'],info['peak_check']))

b=open(D+'sound/sound/banks/buss/cp11_buss.bus','rb').read(); assert b[:4]==b'GFCB'
BUS={}; o=0x25c; order=[]
while o+0x1fc<=len(b) and b[o:o+1].isalpha():
    nm=b[o:o+64].split(b'\0')[0].decode()
    if not nm or not re.fullmatch(r'[\w]+',nm): break
    u=lambda k:struct.unpack_from('<I',b,o+k)[0]; sz=u(0x120); p=o+0x124+u(0x124)
    e=dict(index=len(order),kind=u(0x100)&0xffff,group=u(0x100)>>16,f110=u(0x110),f118=u(0x118),effect_bytes=sz)
    if sz==264:
        ir=b[p+4:p+68].split(b'\0')[0].decode(); fl=list(struct.unpack_from('<49f',b,p+68))
        assert ir in IR,(nm,ir); e.update(ir=ir,wet_gain=fl[10],wet_db=round(20*np.log10(fl[10]),3) if fl[10]>0 else -96.,input=fl[3],head=[round(v,6) for v in fl[:13]],
                                        channels=[[round(v,6) for v in fl[13+9*c:22+9*c]] for c in range(4)])
    BUS[nm]=e; order.append(nm); o+=0x1fc
print('busses',len(BUS),'reverb busses',sorted(k for k in BUS if 'ir' in BUS[k]))

W=D+'other/scripts/worlds/'
NM=json.load(open(R+'tools/lv_names.json')); WORLD={'m02':'Boletaria','m03':'Storms','m04':'Latria','m05':'Valley','m06':'Stonefang'}
def maps_of(part):
    k=part[:6]
    if part.startswith('m01'): return ['Nexus']
    if part.startswith('m08_02'): return ['TutorialDragon']
    if part.startswith('m08'): return ['Tutorial']
    if k in('m02_00','m02_01'): return ['Boletaria']
    if k in NM: return [NM[k],WORLD[part[:3]]]
    return []
def floats(t):
    if isinstance(t,str) and t.startswith('hex:'): return list(struct.unpack('<12f',bytes.fromhex(t[4:])))
    return list(t)
def place(comp):
    g=comp.get('#f7642d1d',{}); return floats(g.get('Transform',[1,0,0,0,1,0,0,0,1,0,0,0])),list(g.get('Scale',[1,1,1]))
def box_row(x,off):
    C=dict((c[1],c[2]) for c in x.d)
    if 'Box' not in C: return None
    t,sc=place(C.get('BaseGameProperties',{})); size=C['Box'].get('Size',[1,1,1])
    at=[round(t[9]*100,1),round(t[11]*100,1),round((t[10]-off)*100,1)]; half=[round(sc[i]*size[i]*50,1) for i in range(3)]
    ax=[round(v,4) for i in(0,3,6) for v in(t[i],t[i+2],t[i+1])]
    return at+half+ax
MAPS=collections.OrderedDict(); DEF=collections.defaultdict(dict); miss=collections.Counter(); kept=collections.Counter()
for f in sorted(glob.glob(W+'**/*.cgpr',recursive=True)):
    rel=f[len(W):].replace('\\','/'); part=rel.split('/')[0]
    if part=='test' or not open(f,'rb').read().count(b'Reverb'): continue
    names=maps_of(part) if len(part)>3 else []
    T=SM.load(f); off=480. if part.startswith('m01') else 0.
    for x in T:
        C=dict((c[1],c[2]) for c in x.d)
        if 'WorldDefaultReverb' in C:
            w=C['WorldDefaultReverb']; bus=w.get('#aada4ca2'); raw={k:v for k,v in w.items() if k!='#aada4ca2'}
            if bus not in BUS: miss[bus]+=1
            DEF[part]=dict(bus=bus,known=bus in BUS,raw=raw,file=rel)
        if 'Reverb' not in C or not names: continue
        r=C['Reverb']; bus=r.get('Name'); pr=r.get('Priority',0); vol=r.get('Volume',1.0)
        if bus not in BUS: miss[bus]+=1; continue
        rows=[box_row(x,off)] if 'Box' in C else [box_row(y,off) for y in T if y.p==x.i]
        rows=[q for q in rows if q]
        for q in rows:
            for m in names: MAPS.setdefault(m,dict(default=None,parts={},rooms=[]))['rooms'].append([bus,pr,round(vol,4),x.n]+q)
        kept[bus]+=len(rows)
for part,e in sorted(DEF.items()):
    if len(part)<=3: continue
    for m in maps_of(part):
        Q=MAPS.setdefault(m,dict(default=None,parts={},rooms=[])); Q['parts'][part]=e['bus']
        if Q['default'] is None: Q['default']=e['bus']
for w,m in WORLD.items():
    if w in DEF and m in MAPS: MAPS[m]['default']=DEF[w]['bus']
print('rooms per map',{m:len(v['rooms']) for m,v in MAPS.items()}); print('defaults',{m:v['default'] for m,v in MAPS.items()}); print('unknown busses',dict(miss))
REV=dict(note=''.split('FORMATS')[0].strip(),
         rule='ASSUMED: the listener is in a room when inside one of its boxes (|d.ax| <= half); highest priority wins, then the smaller box; no room = default; every world sound sends 1.0 to the reverb; Volume scales the reverb return',
         rooms_layout='[bus, priority, volume, entity name, x y z, half x y z, axis0 xyz, axis1 xyz, axis2 xyz] Unreal cm',
         ir=IR,bus={k:v for k,v in BUS.items() if 'ir' in v},maps=MAPS,world_defaults=DEF,unknown_busses=dict(miss))
new_file(DATA+'reverb.json',json.dumps(REV,indent=1).encode())

g=open(D+'other/sound/banks/groupmix/cp11_groupmix.gmx','rb').read(); mg,ver,_,_,_,n,_,n2=struct.unpack_from('<4sIIIIIII',g,0); assert mg==b'FXMG' and n==n2==51
tab={struct.unpack_from('<I',g,0x20+8*i)[0]:struct.unpack_from('<I',g,0x24+8*i)[0] for i in range(n)}
S0=0x20+8*n; NAMES=0xd0e8; assert S0+n*1040==NAMES,(hex(S0),hex(NAMES)); names=[x.decode() for x in g[NAMES:].split(b'\0')[:n]]
def fnv1(s,h=0x811c9dc5):
    for c in s: h=((h*0x01000193)&0xffffffff)^c
    return h
assert all(tab.get(fnv1(x.encode()))==i for i,x in enumerate(names)),'snapshot names are not in index order'
SNAP={}
for i,nm in enumerate(names):
    p=S0+i*1040; a,bb,fi,fo=struct.unpack_from('<IIff',g,p); rows=[]
    for r in range(64):
        c,h,db,z=struct.unpack_from('<IIfI',g,p+16+r*16)
        if c&0xff: rows.append([r,(c>>8)&0xff,(c>>16)&0xff,c>>24,'%08x'%h,round(db,3)])
    SNAP[nm]=dict(index=i,head=[a,bb,round(fi,4),round(fo,4)],rows=rows)
dm=open(D+'other/sound/distmodel.dml','rb').read(); mg,v,cnt=struct.unpack_from('<4sII',dm,0); assert mg==b'LDMD' and v==7
at=[m.start()-12 for m in re.finditer(rb'(?<=[\x00-\xff]{12})(CP11_[A-Za-z_]+|default)\x00',dm) if struct.unpack_from('<I',dm,m.start()-12)[0]==7]
DML=[]
for i,p in enumerate(at):
    nm=dm[p+12:p+12+64].split(b'\0')[0].decode(); u0,f1,f2=struct.unpack_from('<Iff',dm,p); e=at[i+1] if i+1<len(at) else len(dm)
    DML.append(dict(name=nm,u0=u0,f4=f1,f8=f2,offset=p,raw=dm[p:e].hex()))
assert len(DML)==cnt,(len(DML),cnt)
print('snapshots',len(SNAP),'distance models',[m['name'] for m in DML])
MIX=dict(note='tools/reverb_build.py. busses READ (cp11_buss.bus); snapshots READ names and layout, row meaning ASSUMED: [slot, group, byte2, flags, hash, dB]; distance models READ names only, curves kept raw (not read)',
         busses=BUS,bus_order=order,snapshots=SNAP,distance_models=DML)
new_file(DATA+'mix.json',json.dumps(MIX,indent=1).encode())
print('written',IRO,DATA+'reverb.json',DATA+'mix.json')
