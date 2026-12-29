import sys,os,re,json,glob,collections; R='E:/DemonsSouls/source/nexus_ue/'; sys.path.insert(0,R+'tools')
import cgpr,struct; import inst_pieces as IP
K=bytes.fromhex('d5214b36'); LVN=json.load(open(R+'tools/lv_names.json'))
MAP={'export':'Nexus','export_bol':'Boletaria','export_b12':'Boletaria12','export_tut':'Tutorial','export_nexusdeep':'NexusDeep','export_void/tut/m08_02':'TutorialDragon',**{'export_'+k:v for k,v in LVN.items()}}
def pieces(p):
    b=open(p,'rb').read(); c,E,_=cgpr.entities(b)
    for name,fl,ix,par in E:
        ms=[c[i] for i in ix if c[i][0]=='fae88582']
        if not ms: continue
        t=(1,0,0,0,1,0,0,0,1,0,0,0)
        for i in ix:
            h,p2,z=c[i]
            if h=='c1a69458':
                q=b[p2:p2+z]; k=q.find(IP.T)
                if k>=0: t=struct.unpack_from('<12f',q,k+5)
        for h,p2,z in ms:
            q=b[p2:p2+z]; m=re.search(rb'\$/[ -~]*?\.cmdl',q); i=q.find(K); v=None
            if i>=0: n,o=cgpr.varint(q,i+4); v=q[o:o+n]
            yield (m.group(0).decode() if m else ''),t,name,v
if __name__=='__main__':
    files={os.path.basename(f)[:-5]:f for f in glob.glob(IP.W+'*/**/*.cgpr',recursive=True)}; memo={}; out=[]; tot=collections.Counter()
    for ex,M in MAP.items():
        f=R+ex+'/scene.json'
        if not os.path.exists(f): print('no scene',ex); continue
        I=json.load(open(f,encoding='utf8')).get('inst',[]); off=480.0 if ex=='export' else 0.0; c=collections.Counter(); no=collections.Counter(); hid=collections.Counter()
        for r in dict.fromkeys(i['r'] for i in I):
            if r in memo or r not in files: continue
            d=collections.defaultdict(list)
            for m,t,n,v in pieces(files[r]): d[tuple(round(float(x),2)+0.0 for x in t)].append((os.path.basename(m)[:-5],n,v))
            memo[r]=d
        for i in I:
            if 'x' in i: continue
            d=memo.get(i['r'])
            if d is None: no['no room']+=1; continue
            L=d.get(tuple(round(float(x),2)+0.0 for x in i['t']),[]); S=lambda a:re.sub(r'_[0-9a-f]{8}$','',a)
            Q=[x for x in L if x[1]==i.get('n') and S(x[0])==S(i['m'])] or [x for x in L if S(x[0])==S(i['m'])] or [x for x in L if x[1]==i.get('n')]
            if not Q: no['piece not found']+=1; continue
            v=Q[0][2]
            if v is None: no['no field']+=1; continue
            m=v[0]; c['%02x'%m]+=1
            if m&6!=6: t=i['t']; out.append('%s %s %.2f %.2f %.2f %d'%(M,i['m'],t[9]*100,t[11]*100,(t[10]-off)*100,m))
            if not m&2: hid[S(i['m'])]+=1
        tot.update(c); print(M,len(I),dict(c),dict(no),'not in the player\'s view:',sum(hid.values()),hid.most_common(8))
    print('all',dict(tot),'rows',len(out))
    out.append('TutorialDragon c0000_main 0.00 0.00 0.00 1')
    if os.environ.get('LIVE')=='1':
        out.sort(); open(R+'NexusUE/Content/Ds/Data/views.txt','w',newline='\n').write('# map mesh x y z (cm) mask: placed pieces the original does not draw in every view: bit 2 = seen by the player, bit 4 = throws shadow (tools/views.py)\n'+'\n'.join(out)+'\n')
