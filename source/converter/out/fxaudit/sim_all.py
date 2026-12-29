import sys,os,re,json,shutil,time
O_='E:/DemonsSouls/source/nexus_ue/out'; sys.path.insert(0,O_); os.chdir(O_)
HERE=O_+'/fxaudit/'; P='E:/DemonsSouls/data/effects/particles/'
LIST=[l.split()[0] for l in open(HERE+'sim_list.txt') if l.strip() and l[0]!='#']
PATH={l.split()[0]:l.split()[1] for l in open(HERE+'sim_list.txt') if l.strip() and l[0]!='#'}
import fx2_map as MP
for n in LIST:
    if PATH[n] not in MP.F: MP.F.append(PATH[n])
SKIN=set(json.load(open('fx2_game_skin.json'))) if os.path.exists('fx2_game_skin.json') else set()
def copy_programs(names):
    sys.path.insert(0,'E:/DemonsSouls/source/tools'); import allshaders as Q
    D='E:/DemonsSouls/data/shaders/particles/!cookedparticleshaders/version01/_ps5/'; want={}; nofile=[]
    for n in names:
        b=open(P+PATH[n]+'.cprt','rb').read()
        for m in re.finditer(rb'/([0-9a-f]{32})\.csdr',b):
            h=m[1].decode()
            if not os.path.exists(D+h+'.csdr'): nofile.append((n,h)); continue
            for i,(c,code,hdr) in enumerate(Q.parse_csdr(open(D+h+'.csdr','rb').read())): want.setdefault(code,set()).add((h,i))
    sz={len(c) for c in want}; new=0; got=set()
    for e in os.scandir('E:/DemonsSouls/cache/shaders'):
        if e.name.endswith('.bin') and e.stat().st_size in sz:
            c=open(e.path,'rb').read()
            for h,i in want.get(c,[]):
                s='E:/DemonsSouls/cache/hlsl/'+e.name[:-4]+'.hlsl'; d='fx2_hlsl/'+h[:8]+'_%d.hlsl'%i
                if os.path.exists(s):
                    got.add((h,i))
                    if not os.path.exists(d): shutil.copy(s,d); new+=1
    al={x for v in want.values() for x in v}; miss=sorted(al-got)
    have={os.path.basename(p)[:-5] for p in os.listdir('fx2_hlsl')}; miss=[m for m in miss if '%s_%d'%(m[0][:8],m[1]) not in have]
    print('programs copied',new,'still missing',len(miss),miss[:20],'no csdr file',nofile[:10],flush=True)
    json.dump(dict(missing=miss,nofile=nofile),open(HERE+'programs_missing.json','w'),indent=0)
import fx2_game as GM
def job(a):
    f,i,skin=a
    try: r=GM.job((f,i,skin))
    except Exception as x: return f,'?',dict(index=i,sim_error='job: '+repr(x)[:150])
    R=r[2]
    if not skin and R.get('start_mesh') and '/characters/' in R['start_mesh'] and not R.get('start_mesh_box'):
        try: GM.meshbox(R); R['start_mesh_space']='mesh part of a character (box of that mesh, as out/towerspear)'
        except Exception as x: R['meshbox_error']=repr(x)[:90]
    return r
if __name__=='__main__':
    names=sys.argv[1:] or LIST; copy_programs(names)
    OUTJ=HERE+'all_fx.json'; J=json.load(open(OUTJ)) if os.path.exists(OUTJ) else {}
    names=[n for n in names if n not in J]
    import multiprocessing as M
    jobs=[]; cnt={}
    for f in names:
        try: es=GM.emitters(f)
        except Exception as x: J[f]=dict(file=PATH[f],error='emitters: '+repr(x)[:150]); continue
        cnt[f]=len(es); jobs+=[(f,e['i'],f in SKIN or 'skinned' in f) for e in es]
    print(len(names),'effects',len(jobs),'emitters',flush=True); W={}; t0=time.time()
    with M.Pool(15,maxtasksperchild=4) as p:
        for f,n,o in p.imap_unordered(job,jobs,1):
            W.setdefault(f,{})[o.pop('index')]=o
            if len(W[f])==cnt[f]:
                try: tb=GM.table(GM.emitters(f)[0]); pa={q:(v[2] if len(v[2])>1 else GM.r(v[2][0],6)) for q,v in tb.items()}
                except Exception: pa={}
                try: em=GM.named(f,W[f])
                except Exception: em={str(k):v for k,v in W[f].items()}
                J[f]=dict(file=PATH[f],parameters=pa,emitters=em); json.dump(J,open(OUTJ,'w'),indent=1); print(' done',f,len(W[f]),round(time.time()-t0),flush=True)
    json.dump(J,open(OUTJ,'w'),indent=1); print('wrote',OUTJ,len(J),round(time.time()-t0))
