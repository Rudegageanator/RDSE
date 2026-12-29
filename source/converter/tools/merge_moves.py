import struct,json,glob,os,re,sys
E='E:/DemonsSouls/source/nexus_ue/export_bol/enemy/'
def rd(f):
    b=open(f,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; return json.loads(b[20:20+n]),b[28+n:]
jobs=[{"name":"knight","dir":"char/","skel":["char_moves.glb"],"static":["wp_a_0201_longsword.glb","wp_a_1510_knightsshield.glb"]}]
for c in 'c2000 c2010 c2020 c3110 c5000 c5001 c5120 c5130 c7080 c7130 c7150'.split():
    J,B=rd(E+c+'/mesh.glb'); bufs=[B]; o=len(B); J['animations']=[]; names=[n.get('name') for n in J['nodes']]; miss=0
    for f in sorted(glob.glob(E+c+'/anim/*.glb')):
        j,b=rd(f); v0=len(J['bufferViews']); a0=len(J['accessors']); mp=[names.index(n['name']) if n.get('name') in names else -1 for n in j['nodes']]
        for v in j['bufferViews']: v['byteOffset']=v.get('byteOffset',0)+o; J['bufferViews'].append(v)
        for a in j['accessors']: a['bufferView']+=v0; J['accessors'].append(a)
        for an in j['animations']:
            an['name']=re.match(r'a\d\d_\d{4}',an['name'])[0]
            for s in an['samplers']: s['input']+=a0; s['output']+=a0
            ch=[]
            for h in an['channels']:
                h['target']['node']=mp[h['target']['node']]; miss+=h['target']['node']<0
                if h['target']['node']>=0: ch.append(h)
            an['channels']=ch; J['animations'].append(an)
        bufs.append(b); o+=len(b); pad=-o%4; bufs.append(b'\0'*pad); o+=pad
    B=b''.join(bufs); J['buffers']=[{'byteLength':len(B)}]; s=json.dumps(J).encode(); s+=b' '*(-len(s)%4)
    open(E+c+'/%s_moves.glb'%c,'wb').write(struct.pack('<III',0x46546C67,2,28+len(s)+len(B))+struct.pack('<II',len(s),0x4E4F534A)+s+struct.pack('<II',len(B),0x004E4942)+B)
    P=json.load(open(E+c+'/parts.json'))['parts']; jobs.append({"name":c,"dir":"enemy/%s/"%c,"skel":[c+'_moves.glb']+[p['file'] for p in P if p['file'].startswith('part_') and os.path.exists(E+c+'/'+p['file'])],"static":[p['file'] for p in P if p['file'].startswith('wp_')]})
    print(c,len(J['animations']),'clips',len(B)>>20,'MB missing',miss,[(p['file'],p.get('mask'),p.get('bone')) for p in P[1:]])
json.dump(jobs,open('E:/DemonsSouls/source/nexus_ue/export_bol/ds_jobs.json','w'))
