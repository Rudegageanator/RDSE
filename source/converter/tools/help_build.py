import sys,os,re,json
R='E:/DemonsSouls/source/nexus_ue/'; D='E:/DemonsSouls/data/'; sys.path[:0]=[R+'out',R+'tools']
import fx2_esm as SM
OUT=R+'NexusUE/Content/Ds/Data/help.json'
def text(lang='en-gb'):
    t={}
    for l in open(D+'text/text/common/_cmn/ui.%s.ctxt'%lang,encoding='utf-8-sig').read().split('\n'):
        m=re.match(r'([A-Z0-9_]+):[0-9A-F]+=(.*)$',l.rstrip('\r'))
        if m: t[m[1]]=m[2]
    return t
TX=text()
def plain(s): return re.sub(r'\s{2,}',' ',re.sub(r'#x[0-9a-f]+:[^#]*##e\d+#','[button]',s or '')).strip()
T=SM.load(D+'other/ui/scripts/_cmn/uistartmenu.cgpr'); I={x.i:x for x in T}
def keys(x): return re.findall(r"'([A-Z][A-Z0-9_]{3,}|\$\\\\Movies[^']+)'",' '.join(str(c[2]) for c in x.d))
def tip(x,slot):
    for c in x.d:
        v=c[2]
        if isinstance(v,dict) and str(v.get('#ca14c58f',{}).get('#eb93826d'))==slot:
            q=v.get('#4d4e9fa1') or v.get('TooltipText') or {}
            return q.get('#eb93826d') or q.get('Text')
    return None
menu=[x for x in T if x.n=='MenuContents' and x.p in I and I[x.p].n=='SettingsPageBG' and I[I[x.p].p].n=='HelpMenu']
assert menu,'HelpMenu/SettingsPageBG/MenuContents not found'
sections=[]; cur=None
for y in [y for y in T if y.p==menu[0].i]:
    if y.n.endswith('_SubHeading'):
        k=next((q for q in keys(y) if q.startswith('HELP_TOPIC_SECTION_')),None) or 'HELP_TOPIC_SECTION_'+y.n[:-11].upper()
        assert k in TX,k; cur=dict(key=k,title=TX[k],entries=[]); sections.append(cur)
    elif y.n=='Frame':
        label=next((q for z in T if z.p==y.i and z.n=='Text' for q in keys(z) if q.startswith('HELP_ENTRY_')),None)
        if not label: continue
        if cur is None:
            k=next(q for z in T if z.p in{w.i for w in T if w.p==menu[0].i} for q in keys(z) if q.startswith('HELP_TOPIC_SECTION_'))
            cur=dict(key=k,title=TX[k],entries=[]); sections.append(cur)
        desc=tip(y,'ItemTooltip'); head=tip(y,'ItemTooltip2'); film=tip(y,'ItemTooltip3')
        f=None
        if film and film.lower().endswith('.bk2'):
            f='help/'+film.replace('\\','/').split('/')[-1][:-4].lower(); assert os.path.exists(D+'videos/movies/'+f+'.bk2'),f
        cur['entries'].append(dict(label_key=label,label=TX.get(label,''),heading_key=head,heading=TX.get(head,''),desc_key=desc,raw=TX.get(desc,''),text=plain(TX.get(desc,'')),film=f))
films=[e['film'] for s in sections for e in s['entries'] if e['film']]
assert len(films)==32 and len(set(films))==32,len(films)
fr=open(D+'other/ui/scripts/_cmn/uifrontend.cgpr','rb').read(); gal=[]
for m in re.finditer(rb'\$/ui/textures/gallery/(loading_env|loading_character)/\*{4}/([^/\x00]+?)\.ctxr',fr):
    n=m[2].decode()
    if n.endswith('_thumb'): continue
    e=dict(set=m[1].decode(),name=n,picture='gallery/%s/_ps5/%s'%(m[1].decode(),n),thumb='gallery/%s/_ps5/%s_thumb'%(m[1].decode(),n))
    if e not in gal: gal.append(e)
for e in gal: assert os.path.exists(D+'textures_dds/ui/textures/'+e['picture']+'.dds'),e
out=dict(note=''.split('READ:')[0].strip()+' READ: see tools/help_build.py',menu_title=TX.get('SETTINGS_TOOLTIP_ACCESSIBILITY_HELP_MENU',''),loading_text=TX.get('UI_LOADING',''),
         films_dir='videos/movies (as DsIntro / DsPages: <ProjectDir>/Movies/<film>.bk2, else E:/DemonsSouls/data/videos/movies/<film>.bk2)',
         sections=sections,gallery=gal,loading_page='fog only (uilegacy.cgpr Loading_GenericLevel): no picture')
data=json.dumps(out,indent=1,ensure_ascii=False).encode('utf-8')
if os.path.exists(OUT) and open(OUT,'rb').read()!=data: raise SystemExit('exists with other content: '+OUT)
open(OUT,'wb').write(data)
print('sections',[(s['title'],len(s['entries'])) for s in sections],'films',len(films),'gallery',len(gal))
