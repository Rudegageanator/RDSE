import json,struct
class GLB:
    def __init__(s): s.b=[];s.v=[];s.a=[];s.o=0
    def add(s,a,ct,ty,tgt=None,mm=False,norm=False):
        d=a.tobytes(); d+=b'\0'*(-len(d)%4); v={'buffer':0,'byteOffset':s.o,'byteLength':len(d)}
        if tgt: v['target']=tgt
        s.v.append(v); s.b.append(d); s.o+=len(d); x={'bufferView':len(s.v)-1,'componentType':ct,'count':len(a),'type':ty}
        if norm: x['normalized']=True
        if mm: q=a.reshape(len(a),-1); x['min']=[float(v) for v in q.min(0)]; x['max']=[float(v) for v in q.max(0)]
        s.a.append(x); return len(s.a)-1
    def save(s,j,path):
        j={'asset':{'version':'2.0'},'scene':0,**j,'buffers':[{'byteLength':s.o}],'bufferViews':s.v,'accessors':s.a}
        js=json.dumps(j).encode(); js+=b' '*(-len(js)%4); bn=b''.join(s.b)
        open(path,'wb').write(struct.pack('<III',0x46546C67,2,28+len(js)+len(bn))+struct.pack('<II',len(js),0x4E4F534A)+js+struct.pack('<II',len(bn),0x004E4942)+bn)
