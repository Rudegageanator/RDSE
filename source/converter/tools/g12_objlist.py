import sys,json,os,struct,collections; sys.path.insert(0,'E:/DemonsSouls/source/nexus_ue/tools'); import map_data as M
R='E:/DemonsSouls/source/nexus_ue/'
def objs(f):
    b,o=M.sections(f); r=[]
    for e in o['PARTS_PARAM_ST']:
        if struct.unpack_from('<I',b,e+8)[0] not in(1,): continue
        o1=struct.unpack_from('<Q',b,e+0x68)[0]; r.append((b[e+struct.unpack_from('<Q',b,e)[0]:].split(b'\0',1)[0].decode('cp932'),struct.unpack_from('<i',b,e+o1)[0]))
    return r
if __name__=='__main__':
    have=set(json.load(open(R+'NexusUE/Content/Ds/Data/objects.json'))); ob=set(os.listdir(R+'NexusUE/Content/Ds/obj'))
    r=objs('m02_01_00_00'); c=collections.defaultdict(list)
    for n,e in r: c[n[:5]].append(e)
    for n in sorted(c): ids=[x for x in c[n] if x>0]; print(n,len(c[n]),'ids',ids,'| in objects.json',n in have)
    print(sorted(ob)[:80]); print(sorted(have))
