import sys,os,re,glob
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\','/')+'/'
LANGS=('en-gb','en','global')
def plain(t): return re.sub(r'#x[^#]*##(?:\[[^\]]*\]|e\d+#)','',t).strip()
def texts(folder):
    O={}
    for lang in LANGS:
        for f in sorted(glob.glob(folder+'/**/*.%s.ctxt'%lang,recursive=True)):
            for m in re.finditer(r'(?m)^([^:=\n]+):([0-9A-F]{1,8})=(.*)$',open(f,encoding='utf-8-sig').read().replace('\r','')): O.setdefault(m[2].zfill(8),(m[1],plain(m[3])))
    return O
def words():
    from ds_own import R,D,GD
    want=[l.split()[0] for l in open(R+'clean/rules/words_wanted.txt',encoding='utf8') if l.strip() and l[0]!='#']; T=texts(GD+'text/text'); L=[]; lost=[]
    for k in want: L.append(k+'\t'+T[k][1]) if k in T else lost.append(k)
    os.makedirs(D,exist_ok=True); open(D+'words.txt','w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n'); print('texts',len(L),'of',len(want),'not in this game:',lost)
def notes():
    from ds_own import D,GD
    T={}
    for lang in reversed(LANGS):
        for f in glob.glob(GD+'text/text/**/blood_msg.%s.ctxt'%lang,recursive=True):
            for m in re.finditer(r'(?m)^BLOOD_MSG_(\d+):[0-9A-F]+=(.*)$',open(f,encoding='utf-8-sig').read().replace('\r','')): T[int(m[1])]=m[2].strip()
    L=['%d=%s'%(k,v) for k,v in sorted(T.items()) if v and v!='****' and (10000<=k<15000 or 30000<=k<41000)]; assert len(L)>400,'the sentences of the messages are not in this game: %d'%len(L)
    os.makedirs(D,exist_ok=True); open(D+'notes.txt','w',encoding='utf8',newline='\n').write('\n'.join(L)+'\n'); print('sentences and words for messages',len(L))
def listed():
    import collections
    U=collections.defaultdict(set)
    for f in glob.glob(ROOT+'NexusUE/Source/NexusUE/*.*'):
        for k in re.findall(r'\bDSWX?\(([0-9A-F]{8})\b',open(f,encoding='utf8',errors='replace').read()): U[k].add(os.path.basename(f))
    U.pop('9A537C77',None) if U.get('9A537C77')=={'DsWords.h'} else 0
    with open(ROOT+'clean/rules/words_wanted.txt','w',encoding='utf8',newline='\n') as h:
        h.write('# the texts of the game our program shows, as the numbers the game gives them (made by: python clean/ds_words.py list); the words are the player\'s own\n'); h.write(''.join('%s %s\n'%(k,' '.join(sorted(U[k]))) for k in sorted(U)))
    print('numbers',len(U))
def steps(step): step('words','ds_words','words'); step('notes','ds_words','notes')
if __name__=='__main__':
    if len(sys.argv)>1 and sys.argv[1]=='words': words()
    elif len(sys.argv)>1 and sys.argv[1]=='notes': notes()
    elif len(sys.argv)>1 and sys.argv[1]=='list': listed()
    elif len(sys.argv)>2:
        T=texts(os.environ.get('DS_GAME','F:/Demonssouls')+'/text')
        for a in sys.argv[2:]:
            if sys.argv[1]=='what': print(a,*T.get(a.upper().zfill(8),('?','')))
            else: [print(k,n,'=',w) for k,(n,w) in T.items() if w.lower()==a.lower().replace('\n','\\n')]
    else: print('')
