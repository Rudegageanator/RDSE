import os,re,glob,json,struct,sys
B='E:/DemonsSouls/source/nexus_ue/'; DD=B+'NexusUE/Content/Ds/Data/'; DDS='E:/DemonsSouls/data/textures_dds/'; OT='E:/DemonsSouls/data/other/'; PART='E:/DemonsSouls/data/effects/particles/'
sys.path.insert(0,B+'out')
fs=sorted(set(p.replace('\\','/') for p in glob.glob(DDS+'particles/vector_fields/**/*.dds',recursive=True)+glob.glob(DDS+'textures/vfx/vector_field/**/*.dds',recursive=True)))
use={}
for p in glob.glob(PART+'**/*.cprt',recursive=True):
    b=open(p,'rb').read()
    for m in re.finditer(rb'\$/[\x20-\x7e]*?vector_fields?/[\x20-\x7e]*?\.ctxr',b): use.setdefault(os.path.basename(m[0].decode())[:-5],set()).add(os.path.basename(p)[:-5])
import fx2_prefab as PF
LV={'m02_00':'Boletaria','m02_01':'Boletaria12','m02_02':'Boletaria13','m02_03':'Boletaria14','m03_00':'Storms40','m03_01':'Storms41','m03_02':'Storms42','m03_03':'Storms43',
    'm04_00':'Latria31','m04_01':'Latria32','m04_02':'Latria33','m05_00':'Valley51','m05_01':'Valley52','m05_02':'Valley53','m06_00':'Stonefang21','m06_01':'Stonefang22','m06_02':'Stonefang23',
    'm08_00':'Tutorial','m08_01':'Tutorial','m08_02':'TutorialDragon','m01_00':'Nexus'}
wind={}
for p in glob.glob(OT+'scripts/worlds/m*/**/*.cgpr',recursive=True):
    if b'_wind.ctxr' not in open(p,'rb').read(): continue
    for x in PF.dump(p):
        tex=[c[2].get('#17b14541') for c in x[6] if c[0]=='WindGenerator']
        if not tex or not tex[0]: continue
        bp=[c[2].get('#f7642d1d') for c in x[6] if c[1]=='BaseGameProperties']; bp=bp[0] if bp else {}
        t=bp.get('Transform') or x[4]; s=bp.get('Scale') or x[5]; w=os.path.basename(p.replace('\\','/').split('/worlds/')[1].split('/')[0])
        n=os.path.basename(tex[0])[:-5]
        wind.setdefault(n,[]).append(dict(world=w,level=LV.get(w[:6],w),prefab=os.path.basename(p)[:-5],
            rot_rows=[round(v,6) for v in t[:9]],centre_m_yup=[round(v,4) for v in t[9:12]],size_m_yup=[round(v,4) for v in s],
            centre_ue_cm=[round(100*t[9],2),round(100*t[11],2),round(100*t[10],2)],size_ue_cm=[round(100*s[0],2),round(100*s[2],2),round(100*s[1],2)]))
out=open(DD+'vfield.bin.tmp','wb'); off=0; idx=[]
for p in fs:
    b=open(p,'rb').read(); H=struct.unpack_from('<37I',b,0)
    h,w,d,mips=H[3],H[4],max(1,H[6]),max(1,H[7]); fmt,dim=H[32],H[33]
    assert b[:4]==b'DDS ' and b[84:88]==b'DX10' and fmt==28 and dim==4 and mips==1 and len(b)==148+w*h*d*4, p
    n=os.path.basename(p)[:-4]; pad=(-off)%256; out.write(b'\0'*pad); off+=pad
    kind='wind' if n.endswith('_wind') else 'noise' if '/particles/vector_fields/' in p or n.startswith('vf_') else 'collision' if 'collision' in n or n=='head' else 'sdf'
    idx.append(dict(name=n,kind=kind,w=w,h=h,d=d,offset=off,bytes=w*h*d*4,src=p[len(DDS):],wrap='repeat' if kind=='noise' else 'clamp',users=sorted(use.get(n,[])),boxes=wind.get(n,[])))
    out.write(b[148:]); off+=w*h*d*4
out.close(); os.replace(DD+'vfield.bin.tmp',DD+'vfield.bin')
json.dump(dict(note=''.split('Run:')[0].strip(),layout='RGBA8 voxels, index = ((z*h + y)*w + x)*4 from offset',fields=idx),open(DD+'vfield.json','w'),indent=1)
print(len(idx),'fields',off//1048576,'MB; wind boxes',sum(len(v) for v in wind.values()),'; with users',sum(1 for x in idx if x['users']))
