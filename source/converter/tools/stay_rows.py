import sys,os,re,glob,pickle,collections; R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'tools',R+'out',R+'out/fxaudit']
def events():
    for p in sorted(glob.glob(R+'out/caws/*.pkl')):
        q=pickle.load(open(p,'rb')); on=collections.defaultdict(lambda:collections.defaultdict(set)); off=collections.defaultdict(set); c=os.path.basename(p)[:5]
        for (clip,state),ev in (q[2] if isinstance(q,tuple) else q).items():
            m=re.match(r'a(\d\d)_(\d{4})$',clip)
            for e in ev:
                tr=str(e[3].get('track')) if len(e)>3 and isinstance(e[3],dict) else ''
                if not tr.startswith('CP11Stay'): continue
                kind=tr.replace('Erase',''); k=int(m[1])*10000+int(m[2]) if m else None
                if k is None: continue
                if tr.endswith('Erase'): off[kind].add((k,round(e[0],4)))
                for a,b in e[2]:
                    s=re.match(r'dummy (\S+) slot (\S+)',b or '')
                    if a.startswith('id:') and s: on[kind,s[2]][int(a[3:])].add((k,round(e[0],4)))
        if on: yield c,on,off
def main(who,show):
    import fxtrig_clip as FT; E=FT.EF.E; S=R+'out/next/%s/src/Content/Ds/Data/'%who; pa,pf=S+'fxg_all.txt',S+'fxframe.txt'; T=open(pa,encoding='utf8',newline='').read().split('\n'); A=open(pf,encoding='utf8',newline='').read().split('\n')
    A0='# >>> effects that stay until something ends them (tools/stay_rows.py)'; Z0='# <<< effects that stay'
    if A0 in T: print('already in'); return
    wear={}; new=[]; gone=[]; n=collections.Counter()
    for f in('fxg_all.txt','fxmore.txt'):
        for l in open(S+f if os.path.exists(S+f) else R+'NexusUE/Content/Ds/Data/'+f,encoding='utf8'):
            w=l.split()
            if w[:1]==['wear']: wear[w[1]]=w[2]
    for c,on,off in events():
        for (kind,slot),ids in on.items():
            real={i:E.get(i) for i in ids if E.get(i) and 'rainbow' not in E[i]}
            for i,v in real.items():
                if '|' in v or '/' not in v:
                    a,z=(v.split('|')+['-'])[:2]; old=[l for l in T if l.split()[:1]==['say'] and l.split()[1]==c and l.split()[5]==a and (int(l.split()[2]),float(l.split()[3])) in {(k,t) for k,t in ids[i]}]
                    if not old: n['message without a row: %s %d %s'%(c,i,v)]+=1; continue
                    gone+=old; new+=['say %s %d %g 0 %s - stay'%(c,k,t,a) for k,t in sorted(ids[i])]
                    if z!='-': new+=['say %s %d %g 0 %s -'%(c,k,t,z) for k,t in sorted(off[kind])]
                    n['message']+=1; continue
                b=os.path.splitext(v.split('/')[-1])[0]; b0=re.sub(r'^c\d{4}_','',b); old=[l for l in T if l.split()[:1]==['clip'] and l.split()[1]==c and re.sub(r'^(wmore_|amore_|more_)','',l.split()[4]) in(b,b0) and (int(l.split()[2]),float(l.split()[3])) in ids[i]]
                if not old: n['effect without a row of its own: %s %d %s'%(c,i,b)]+=1; continue
                fr=next((l.split() for l in A if l.split()[:1]==['A'] and l.split()[1:5]==old[0].split()[1:5]),None); w=old[0].split()
                if fr is None or c not in wear: n['no frame or group: '+c]+=1; continue
                me='stay_%s_%s_%d'%(c,slot,i); end='|'.join(['stay_%s_%s_%d'%(c,slot,j) for j in sorted(real) if j!=i]+['stay_%s_erase'%c]); gone+=old
                new+=['say %s %d %g 0 %s - stay'%(c,k,t,me) for k,t in sorted(ids[i])]+['gen %s %s %s %s %s 0 %s'%(wear[c],me,end,fr[6],' '.join(fr[7:14]),w[4])]
                er=['say %s %d %g 0 stay_%s_erase -'%(c,k,t,c) for k,t in sorted(off[kind])]; new+=[x for x in er if x not in new]; n['effect']+=1
    g=set(gone); key={tuple(l.split()[1:5]) for l in gone if l.startswith('clip')}
    T=[l for l in T if l not in g]; A2=[l for l in A if not(l.split()[:1]==['A'] and tuple(l.split()[1:5]) in key)]
    while T and not T[-1].strip(): T.pop()
    T+=[A0]+new+[Z0,'']; print(dict(n),'| rows out',len(gone),'in',len(new),'| frames out',len(A)-len(A2))
    if show: print('\n'.join('  - '+l for l in gone)); print('\n'.join('  + '+l for l in new))
    else: open(pa,'w',encoding='utf8',newline='').write('\n'.join(T)); open(pf,'w',encoding='utf8',newline='').write('\n'.join(A2))
if __name__=='__main__': main(sys.argv[1],'show' in sys.argv[2:])
