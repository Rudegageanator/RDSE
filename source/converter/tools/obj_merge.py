import struct,json,os,shutil
E='E:/DemonsSouls/source/nexus_ue/export_bol/obj/'
def rd(f):
    b=open(f,'rb').read(); n=struct.unpack_from('<I',b,12)[0]; return json.loads(b[20:20+n]),b[28+n:]
for n,o in json.load(open(E+'objects.json'))['objects'].items():
    D=E+n+'/'; out=D+o['asset']+'.glb'
    if not o['clips']: shutil.copyfile(D+'mesh.glb',out); print(n,'no clips'); continue
    J,B=rd(D+'mesh.glb'); B+=b'\0'*(-len(B)%4); bufs=[B]; p=len(B); J['animations']=[]; names=[x.get('name') for x in J['nodes']]; miss=[]
    for c in o['clips']:
        j,b=rd(D+'anim/'+c['name']+'.glb'); v0=len(J['bufferViews']); a0=len(J['accessors'])
        for v in j['bufferViews']: v['byteOffset']=v.get('byteOffset',0)+p; J['bufferViews'].append(v)
        for a in j['accessors']: a['bufferView']+=v0; J['accessors'].append(a)
        an=j['animations'][0]; an['name']=c['name']; ch=[]
        for s in an['samplers']: s['input']+=a0; s['output']+=a0
        for h in an['channels']:
            q=j['nodes'][h['target']['node']].get('name')
            if q in names: h['target']['node']=names.index(q); ch.append(h)
            else: miss.append(q)
        an['channels']=ch; J['animations'].append(an); b+=b'\0'*(-len(b)%4); bufs.append(b); p+=len(b)
    B=b''.join(bufs); J['buffers']=[{'byteLength':len(B)}]; s=json.dumps(J).encode(); s+=b' '*(-len(s)%4)
    open(out,'wb').write(struct.pack('<III',0x46546C67,2,28+len(s)+len(B))+struct.pack('<II',len(s),0x4E4F534A)+s+struct.pack('<II',len(B),0x004E4942)+B)
    print(n,len(J['animations']),'clips',sum(len(a['channels']) for a in J['animations']),'tracks, missing',len(miss),'dup names',len(names)-len(set(names)))
