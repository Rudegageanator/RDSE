import lv_scene as B, brk_props as P, json,os,re,struct,collections,numpy as np, cmsh
OUT=B.OUT; S=B.S; BC=0x9bfdbd2f
SOFT=re.compile('vine|ivy|brush|bush|tree|leaf|leaves|grass|weed|fern|_cards?(_|$)|banner|drape|tapestry|spider|cobweb|cloth|rope|plant|flower|waterfall|water|smoke|glass_glow|chain|sapling|roots|straw|hay_',re.I)
def rd(f):
    try: return cmsh.read(f)
    except Exception:
        b=open(f,'rb').read(); i=b.find(b'0SOP'); base=i-8; blob=struct.unpack_from('<I',b,base-4)[0]; n=struct.unpack_from('<H',b,base)[0]; off=size=None
        for k in range(n):
            o=i+24*k
            if b[o:o+4]==b'0SOP': off,size=struct.unpack_from('<QQ',b,o+8)
        p=np.frombuffer(b,'<f4',size//4,base+off).reshape(-1,3); io=base+blob; ni=struct.unpack_from('<I',b,io+4)[0]; w=4 if len(p)>65536 else 2; idx=np.frombuffer(b,'<u%d'%w,ni,io+8).astype(np.uint32); assert idx.max()<len(p); return dict(pos=p,idx=idx)
def glb(p,idx,f,base):
    bn=p.astype('<f4').tobytes(); ib=idx.astype('<u4').tobytes(); j={'asset':{'version':'2.0'},'scene':0,'scenes':[{'nodes':[0]}],'nodes':[{'mesh':0,'name':base}],'meshes':[{'name':base,'primitives':[{'attributes':{'POSITION':0},'indices':1,'material':0}]}],'materials':[{'name':'collision'}],'buffers':[{'byteLength':len(bn)+len(ib)}],'bufferViews':[{'buffer':0,'byteOffset':0,'byteLength':len(bn),'target':34962},{'buffer':0,'byteOffset':len(bn),'byteLength':len(ib),'target':34963}],'accessors':[{'bufferView':0,'componentType':5126,'count':len(p),'type':'VEC3','min':p.min(0).tolist(),'max':p.max(0).tolist()},{'bufferView':1,'componentType':5125,'count':len(idx),'type':'SCALAR'}]}
    for k in('min','max'): j['accessors'][0][k]=[float(v) for v in j['accessors'][0][k]]
    s=json.dumps(j).encode(); s+=b' '*(-len(s)%4); open(f,'wb').write(struct.pack('<III',0x46546C67,2,28+len(s)+len(bn)+len(ib))+struct.pack('<II',len(s),0x4E4F534A)+s+struct.pack('<II',len(bn)+len(ib),0x004E4942)+bn+ib)
if __name__=='__main__':
    os.makedirs(OUT+'col',exist_ok=True); B.world(B.W1); rows=[]; names={}; st={}; bad=collections.Counter(); hasown=set(); vol=[]; ibl=[]
    for r in B.ROOMS+([B.COL] if B.COL else []):
        f=P.path(r) if r!=B.COL else (__import__('glob').glob(B.W1+'*/_cmn/'+r+'.cgpr')+[B.W1+'_cmn/'+r+'.cgpr'])[0]
        for x in P.tree(f):
            t,s=P.xform(x)
            for c in x.c:
                raw=c.b[c.o:c.e]
                if c.cls==BC:
                    hasown.add((r,x.n,tuple(np.round(t[9:],2))) if t else None); m=re.search(rb'\$/[ -~]+?\.ccol',raw)
                    if not m: bad['collider without a shape file (box or physics body of a breakable)']+=1; continue
                    p=m.group(0).decode(); k=names.get(p)
                    if k is None:
                        q=S.res(p,'models')[:-5]; g=next((q+e for e in('.cmsh',) if os.path.exists(q+e)),None)
                        if not g and os.path.exists(q+'.cmdl'):
                            y=[z.decode() for z in re.findall(rb'\$/[ -~]*?\.cmsh',open(q+'.cmdl','rb').read())]; g=next((S.res(z,'models') for z in y if os.path.exists(S.res(z,'models'))),None)
                        if not g: names[p]=0; bad['no readable shape: '+p]+=1; continue
                        try: M=rd(g)
                        except Exception as e: names[p]=0; bad['unreadable %s %r'%(p,e)]+=1; continue
                        k=B.C.uniq(p,{v:a for a,v in names.items() if v}); names[p]=k; glb(M['pos'],M['idx'],OUT+'col/'+k+'.glb',k); st[k]=len(M['idx'])//3
                    elif k==0: bad['no readable shape: '+p]+=1; continue
                    rows.append(dict(m=k,t=[float(v) for v in t],s=[float(v) for v in s],r=r,n=x.n,fl=x.fl,level=int(r==B.COL or '_collision' in x.n)))
                elif c.cls==0xe9765559:
                    D={'%08x'%h:[float(v) for v in struct.unpack_from('<%df'%(z//4),c.b,o)] for h,(o,z) in c.f.items() if z in(4,12,16)}; vol.append(dict(n=x.n,r=r,fl=x.fl,t=t,s=s,density=c.flt('Density'),absorption=c.flt('Absorption'),colour=D.get('d9172324'),raw=D))
                elif c.cls==0xe0b914ba:
                    m=re.search(rb'\$/[ -~]+?\.ctxr',raw); ibl.append(dict(n=x.n,r=r,fl=x.fl,t=t,s=s,picture=m.group(0).decode() if m else None))
    json.dump(dict(shapes=st,inst=rows),open(OUT+'collision.json','w')); json.dump(dict(fog=vol,reflection=ibl),open(OUT+'volumes.json','w'))
    sc=json.load(open(OUT+'scene.json')); n=0
    for i in sc['inst']:
        i.pop('nc',None); own=(i['r'],i['n'],tuple(np.round(i['t'][9:],2))) in hasown
        if not own and SOFT.search(i['m']): i['nc']=1; n+=1
    json.dump(sc,open(OUT+'scene.json','w')); print('shapes',len(st),'triangles',sum(st.values()),'placed',len(rows),'of the level itself',sum(x['level'] for x in rows),'| soft pieces without collision',n,'| fog boxes',len(vol),'reflection points',len(ibl)); [print('  ',v,k) for k,v in bad.most_common(25)]
