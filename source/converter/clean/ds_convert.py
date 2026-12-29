import re,sys,os,json,subprocess,time
H=os.path.dirname(os.path.abspath(__file__));
for p in (H,os.path.join(H,'..','tools')): sys.path.insert(0,p)
_tt=os.path.join(os.path.dirname(sys.executable),'tools_text')
if os.path.isdir(_tt) and not os.environ.get('DS_TOOLS'): os.environ['DS_TOOLS']=_tt.replace('\\','/')+'/'
DATA_VERSION='27 made on this computer'; ADD={'26 made on this computer':['elf','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'25 made on this computer':['fx_strip','minds','crows','elf','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'24 made on this computer':['sndvoice','headgear','looks','fx_strip','minds','crows','elf','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'23 made on this computer':['sndvoice','headgear','looks','core','lib_More','fx_strip','minds','crows','elf','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'22 made on this computer':['sndvoice','headgear','looks','core','lib_More','words','elf','fxdice','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'21 made on this computer':['sndvoice','headgear','looks','core','lib_More','words','elf','ails','fxdice','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'20 made on this computer':['sndvoice','headgear','looks','core','lib_More','words','elf','ails','fxdice','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'19 made on this computer':['sndvoice','headgear','looks','blades','blade','core','lib_More','words','elf','ails','fxdice','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'18 made on this computer':['sndvoice','headgear','looks','folk','blades','blade','core','lib_More','words','elf','ails','fxdice','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'17 made on this computer':['sndvoice','headgear','looks','odd','dmymore','folk','blades','blade','core','lib_More','words','elf','ails','fxdice','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'16 made on this computer':['sndvoice','headgear','looks','pairs','hap','odd','dmymore','folk','blades','blade','core','lib_More','words','elf','ails','fxdice','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'15 made on this computer':['sndvoice','headgear','looks','pairs','hap','odd','dmymore','folk','blades','blade','core','lib_More','words','elf','ails','fxdice','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'14 made on this computer':['sndvoice','headgear','looks','glow','pairs','hap','odd','dmymore','folk','blades','blade','core','lib_More','words','elf','ails','fxdice','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'13 made on this computer':['sndvoice','headgear','looks','gi_m02_00','gi_m02_01','gibox1','giBoletaria','binBoletaria','glow','fxdice','scene_bol','scene_tut','fxblue','core','lib_More','jit','pairs','hap','odd','dmymore','folk','blades','blade','words','elf','ails','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'12 made on this computer':['sndvoice','headgear','looks','scene_bol','scene_tut','w_s_m03_01','w_s_m04_02','w_vegold','fxdice','fxstream','dragonblaze','fxages','gi_m02_00','gi_m02_01','gibox1','giBoletaria','binBoletaria','glow','fxblue','core','lib_More','jit','pairs','hap','odd','dmymore','folk','blades','blade','words','elf','ails','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'11 made on this computer':['sndvoice','headgear','looks','sway','objcol','scene_bol','scene_tut','w_s_m03_01','w_s_m04_02','w_vegold','fxdice','fxstream','dragonblaze','fxages','gi_m02_00','gi_m02_01','gibox1','giBoletaria','binBoletaria','glow','fxblue','core','lib_More','jit','pairs','hap','odd','dmymore','folk','blades','blade','words','elf','ails','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'10 made on this computer':['sndvoice','headgear','looks','bodies_tree','scene_bol','scene_tut','strike','fxwind','sway','objcol','w_s_m03_01','w_s_m04_02','w_vegold','fxdice','fxstream','dragonblaze','fxages','gi_m02_00','gi_m02_01','gibox1','giBoletaria','binBoletaria','glow','fxblue','core','lib_More','jit','pairs','hap','odd','dmymore','folk','blades','blade','words','elf','ails','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'9 made on this computer':['sndvoice','headgear','looks','bodies_tree','scene_bol','scene_tut','strike','fxwind','sway','objcol','w_s_m03_01','w_s_m04_02','w_vegold','fxdice','fxstream','dragonblaze','fxages','gi_m02_00','gi_m02_01','gibox1','giBoletaria','binBoletaria','glow','fxblue','core','lib_More','jit','pairs','hap','odd','dmymore','folk','blades','blade','words','elf','ails','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'8 made on this computer':['sndvoice','headgear','looks','bodies_tree','scene_bol','scene_tut','dragonblaze','fxgrids','strike','fxwind','sway','objcol','w_s_m03_01','w_s_m04_02','w_vegold','fxdice','fxstream','fxages','gi_m02_00','gi_m02_01','gibox1','giBoletaria','binBoletaria','glow','fxblue','core','lib_More','jit','pairs','hap','odd','dmymore','folk','blades','blade','words','elf','ails','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'7 made on this computer':['sndvoice','headgear','looks','bodies_tree','scene_bol','scene_tut','dragonfire','dragonblaze','fxgrids','strike','fxwind','sway','objcol','w_s_m03_01','w_s_m04_02','w_vegold','fxdice','fxstream','fxages','gi_m02_00','gi_m02_01','gibox1','giBoletaria','binBoletaria','glow','fxblue','core','lib_More','jit','pairs','hap','odd','dmymore','folk','blades','blade','words','elf','ails','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots'],'6 made on this computer':['sndvoice','headgear','looks','looknumbers','t_worn','t_faceride','bodies_tree','scene_bol','scene_tut','dragonfire','dragonblaze','fxgrids','strike','fxwind','sway','objcol','w_s_m03_01','w_s_m04_02','w_vegold','fxdice','fxstream','fxages','gi_m02_00','gi_m02_01','gibox1','giBoletaria','binBoletaria','glow','fxblue','core','lib_More','jit','pairs','hap','odd','dmymore','folk','blades','blade','words','elf','ails','places','late','region','notes','looknumbers','lang','font_arabic','font_russian','font_thai','font_korean','font_japanese','font_chinese-traditional','font_chinese-simplified','fx_strip','minds','crows','fx_arena','fx_contact','fx_bolt','fx_far','sndheel','shots']}; NEEDS_GB=float(os.environ.get('DS_NEEDS') or 100); STAYS_GB=60
WORLD=dict(Boletaria='Boletaria',Nexus='the Nexus',Tutorial='the beginning',TutorialDragon='the beginning',Latria='the Tower of Latria',Storms='the Shrine of Storms',Valley='the Valley of Defilement',Stonefang='Stonefang Tunnel',Things='all worlds',m02='Boletaria',m03='the Shrine of Storms',m04='the Tower of Latria',m05='the Valley of Defilement',m06='Stonefang Tunnel')
KIND=((r'^(lib_|levels|w_l_|w_lv|w_s_|scene)','Building'),(r'^(surf|jit)','Surfaces and textures'),(r'^(gi|bin[A-Z])','Stored light'),(r'(look|lamp|light|gobo|boxl|bshadow|shade|exposure)','Lamps and light'),(r'^(fx|t_fx|ballcol|fogloop|film|f\d)','Fire, smoke and magic'),(r'(snd|sound|voice|music)','Sounds and voices'),(r'(bod|corp|face|idle|anim|cloth|parts|armor|teeth|hair|ppl|people|w_[pok]_|nd)','Characters'),
 (r'(gear|weapon|arrow|augi|item)','Weapons and items'),(r'^(ui|gamepics|names|texts|words|talk|creator|stage|movie|sub|lang|font)','Menus and texts'),(r'(nav|col|hit|floor|shut|block)','Ground and walls'),(r'(veg|tree|water|sky|caustic)','Plants, water and sky'))
def plain(n):
    w=next((v for k,v in WORLD.items() if re.search(r'(^|_)'+k+r'(_|\d|$)',n) or n.endswith(k)),''); k=next((t for r,t in KIND if re.search(r,n)),'Game rules and tables')
    return k+(' '+w if k=='Building' and w else ' of the worlds' if k=='Building' else ' - '+w[0].upper()+w[1:] if w and w!='all worlds' else '')
class Short:
    def __init__(s,game):
        import ctypes; s.k=ctypes.windll.kernel32; s.c=None; s.real=os.path.abspath(game).rstrip('\\'); s.path=game; b=ctypes.create_unicode_buffer(2048); used=s.k.GetLogicalDrives()
        for c in 'ZYXWVUTSRQPONMLKJIHG':
            if used>>(ord(c)-65)&1 and s.k.QueryDosDeviceW(c+':',b,2048) and b.value.lower()==('\\??\\'+s.real).lower(): s.c=c; s.path=c+':/'; return
        for c in 'ZYXWVUTSRQPONMLKJIHG':
            if used>>(ord(c)-65)&1: continue
            if s.k.DefineDosDeviceW(0,c+':',s.real):
                if os.path.isdir(c+':/') and os.path.exists(c+':/sce_sys')==os.path.exists(s.real+'/sce_sys'): s.c=c; s.path=c+':/'; return
                s.k.DefineDosDeviceW(6,c+':',s.real)
    def done(s):
        if s.c: s.k.DefineDosDeviceW(6,s.c+':',s.real); s.c=None
def fresh(ds):
    import shutil,ds_data; ds=os.path.abspath(ds).replace('\\','/').rstrip('/')+'/'; assert ds.lower().endswith('/nexusue/content/ds/'),ds
    for w in('_work','_patch'):
        if os.path.isdir(ds+w): print('STEP the working folder of an earlier run goes away',flush=True); shutil.rmtree(ds+w,ignore_errors=True)
        if os.path.isdir(ds+w): shutil.rmtree(ds+w,ignore_errors=True)
    if os.path.isdir(ds+'_work'): raise OSError('the working folder of an earlier run cannot be cleared, please delete it: '+ds+'_work')
    free=shutil.disk_usage(ds).free/1e9
    if free<NEEDS_GB:
        for k in(*ds_data.KEEP,'gi'): shutil.rmtree(ds+k,ignore_errors=True)
        c=os.path.dirname(ds.rstrip('/'))+'/Clean/'
        for f in os.listdir(c) if os.path.isdir(c) else ():
            if f.endswith(ds_data.CLEAN): os.remove(c+f)
        free=shutil.disk_usage(ds).free/1e9
    return free
def why(ds,root,game,short_=''):
    try: R=json.load(open(ds+'data_report.json',encoding='utf8'))
    except Exception: return 'Some parts of the game data could not be made. Please press REPORT A BUG.'
    bad={n:r for n,r in R.items() if r['code']}; global GONE; first={n:r for n,r in bad.items() if r['code']!='needs'}; g=[os.path.abspath(x).replace('\\','/').rstrip('/').lower()+'/' for x in(game,*[c+':/' for c in 'zyxwvutsrqponmlkjihg' if short_==c+':/'])]
    gone=sorted({m[1] for r in first.values() for m in [re.search(r"No such file or directory: ['\"]E:/DemonsSouls/data/[^/'\"]+/([^'\"]+)",str(r['last']))] if m})
    GONE=gone
    here=[n for n,r in first.items() if any(x in str(r['last']).replace('\\\\','/').replace('\\','/').lower() for x in g)]
    L=['converter '+DATA_VERSION,'parts not made: %d of %d, %d of them by a fault of their own'%(len(bad),len(R),len(first)),'','faults:']+['  %s: %s'%(n,r['last']) for n,r in first.items()]+['','not made because of them: '+' '.join(n for n in bad if n not in first),'','processors %s, game folder with brackets %s, with blanks %s'%(os.cpu_count(),'[' in game,' ' in game)]
    try: open(root+'converter_report.txt','w',encoding='utf8').write('\n'.join(L)+'\n')
    except OSError: pass
    if 'encrypted' in str(R.get('elf',{}).get('last')): return 'The file eboot.bin in your game folder is still encrypted and cannot be read, so %d parts of the game data could not be made.'%len(bad)
    if gone: return '%d parts of the game data could not be made because %s missing in your game folder: %s%s. Copy %s from your game again, then press REBUILD: only the missing parts are made.'%(len(bad),'a file is' if len(gone)==1 else '%d files are'%len(gone),', '.join(gone[:3]),' ...' if len(gone)>3 else '','it' if len(gone)==1 else 'them')
    if first and len(here)==len(first): return '%d parts of the game data could not be made: files of your game folder are missing or damaged (%s). Copy the folder again, then run this once more.'%(len(bad),', '.join(here[:4]))
    return '%d parts of the game data could not be made because of %s of the converter (%s). Your game folder is not to blame. Please press REPORT A BUG and send the file from your desktop.'%(len(bad),'a fault' if len(first)<2 else '%d faults'%len(first),', '.join(list(first)[:4]))
GONE=[]
def say(p,s): print('P %.4f %s'%(p,s),flush=True)
def now(i,k,n): print('NOW %d %d %s'%(min(i,k),k,plain(n)),flush=True)
def launcher_assets(game,out,say=lambda p,s:None):
    import shutil,re
    game=os.path.abspath(game).replace('\\','/').rstrip('/')+'/'; out=os.path.abspath(out).replace('\\','/').rstrip('/')+'/'; os.makedirs(out,exist_ok=True)
    if os.path.exists(out+'compendium.json') and os.path.isdir(out+'icons') and os.path.exists(out+'bg.png'): say(1.0,'Launcher ready'); return -1
    import ds_data,compendium
    work=out+'_assets/'; shutil.rmtree(work,ignore_errors=True)
    say(0.02,'Reading the item data')
    ds_data.convert(game,work,say=lambda p,s: say(0.02+0.6*p,'Item data'),only=['params','names','ui','game','launchart'])
    gj=work+'_work/NexusUE/Content/Ds/Data/game.json'; ij=work+'_work/export_bol/item/icons.json'; icd=work+'_work/export_bol/item/icon'
    if not os.path.exists(gj): raise RuntimeError('game.json was not made')
    say(0.7,'Building the compendium'); compendium.main(gj,out+'compendium.json.part',ij if os.path.exists(ij) else None)
    a=json.load(open(out+'compendium.json.part',encoding='utf8')); refs=sorted(set(re.findall(r'icons/([^"\\]+)',json.dumps(a))))
    dst=out+'icons'; os.makedirs(dst,exist_ok=True); n=0; say(0.85,'Item pictures')
    for i,f in enumerate(refs):
        s=os.path.join(icd,f)
        if os.path.exists(s): shutil.copy2(s,os.path.join(dst,os.path.basename(f))); n+=1
    L=work+'_work/export_bol/launch/'; os.makedirs(out+'cards',exist_ok=True)
    for f in('bg.png','cards/monumental.png','cards/patches.png','cards/maiden.png','cards/sagefeke.png'):
        if os.path.exists(L+f): shutil.copy2(L+f,out+f)
    os.replace(out+'compendium.json.part',out+'compendium.json'); shutil.rmtree(work,ignore_errors=True)
    say(1.0,'Launcher ready'); return n
def voices(game,dsout,root,say=lambda p,s:None,now=lambda i,k,n:None):
    import ds_data,ds_lang,shutil; f=root+'NexusUE/Saved/voices_wanted.txt'
    try: l=open(f,encoding='utf-8-sig').read().strip()
    except OSError: return ''
    if l not in ds_lang.VOICE.values() or os.path.exists(dsout+'voice/%s/made.txt'%l) or not os.path.isdir(dsout+'voice'): return ''
    if shutil.disk_usage(dsout).free<2.5e9: return 'There is not enough space on this drive for the voices: about 2 GB must be free.'
    r=ds_data.patch(game,dsout,['voice_'+l],say=say,now=now)['voice_'+l]
    if not r['code']: return ''
    try: os.remove(f)
    except OSError: pass
    print('P 0.9700 the voices could not be made: %s'%str(r['last'])[:200],flush=True); return 'The voices of this language could not be made. The game keeps the English ones.'
def main(game,out,full=False):
    import ds_vfs; ds_vfs.fast(); t0=time.time(); game=os.path.abspath(game).replace('\\','/').rstrip('/')+'/'; out=os.path.abspath(out).replace('\\','/').rstrip('/')+'/'
    if not os.path.isdir(game+'scripts/worlds') or not os.path.isdir(game+'levels'): print('FAILED this is not the game folder: "levels" and "scripts" are not in it'); return 1
    print('P 0.00 Reading the game folder',flush=True)
    os.makedirs(out,exist_ok=True)
    root=out; low=out.rstrip('/')
    if low.lower().endswith('nexusue/content/clean'): root=low[:-len('NexusUE/Content/Clean')]
    dsout=root+'NexusUE/Content/Ds/'
    import ds_vfs,atexit; sh=Short(game); atexit.register(sh.done); own=game; print('STEP game folder as %s'%sh.path); ds_vfs.blind(own,sh.path,root,os.path.dirname(sys.executable))
    vf=dsout+'Data/made_by.txt'; made=open(vf).read().strip() if os.path.exists(vf) else ''
    old=next((v for v in ADD if made==v or made.startswith(v+' without ')),None); again_=made.startswith(DATA_VERSION+' without add ')
    if (old or again_) and os.path.exists(dsout+'Data/game.json') and os.path.exists(root+'NexusUE/Content/Clean/Things.dsr'):
        import ds_data; miss=made.split(' | ')[1].split() if ' | ' in made else []; told=lambda a,b: (lambda p,s: (print('STEP %s'%s),say(a+(b-a)*p,plain(s))))
        if old and made!=old and os.path.isdir(dsout+'_work') and os.path.exists(dsout+'data_report.json'):
            print('STEP only what is missing'); q=ds_data.resume(sh.path,dsout,say=told(0.,.7),now=now); miss=sorted(n for n,x in q.items() if x['code'])
            if miss: print('P 0.7000 still missing: %s'%' '.join(miss[:12]),flush=True)
        r=ds_data.patch(sh.path,dsout,ADD[old] if old else list(dict.fromkeys(n for v in ADD.values() for n in v)),say=told(.7 if old and made!=old else 0.,.97),now=now); r.pop('files',None); bad=sorted(n for n,q in r.items() if q['code'])
        if bad: print('P 0.9700 could not be added: %s'%' | '.join('%s (%s)'%(n,r[n]['last'][:160]) for n in bad),flush=True)
        made=DATA_VERSION+' without add '+' '.join(bad)+(' | '+' '.join(miss) if miss else '') if bad else DATA_VERSION+(' without '+' '.join(miss) if miss else '');
        open(vf,'w').write(made); whole=False
    else: whole=made!=DATA_VERSION
    if whole or not os.path.exists(dsout+'Data/game.json') or not os.path.exists(root+'NexusUE/Content/Clean/Things.dsr'):
        import ds_data,shutil; os.makedirs(dsout,exist_ok=True)
        again=made.startswith(DATA_VERSION+' without ') and os.path.isdir(dsout+'_work') and os.path.exists(dsout+'data_report.json')
        free=NEEDS_GB if again else fresh(dsout)
        if free<NEEDS_GB: print('FAILED there is not enough space on this drive: about %d GB must be free while the game files are made (about %d GB stay), and %.0f GB are free'%(NEEDS_GB,STAYS_GB,free)); return 1
        if again: print('STEP only what is missing')
        made_=(ds_data.resume if again else ds_data.convert)(sh.path,dsout,say=lambda p,s: (print('STEP %s'%s),say(0.97*p,plain(s))),now=now); bad=sorted(n for n,q in made_.items() if q['code'])
        if bad: print('P 0.9700 %d of %d steps could not be made: %s'%(len(bad),len(made_),' '.join(bad[:12])),flush=True)
        left=sorted(n for n,q in made_.items() if q.get('hurt'))
        if left: print('P 0.9700 left something out: %s'%' | '.join('%s (%s)'%(n,made_[n]['hurt'][:120]) for n in left[:12]),flush=True)
        if not os.path.exists(dsout+'Data/game.json'): print('FAILED the game data could not be made ('+(next((made_[n]['last'] for n in bad if made_[n]['code']!='needs'),'') or '?')[:200]+')'); return 1
        open(vf,'w').write(DATA_VERSION if not bad else DATA_VERSION+' without '+' '.join(bad))
    import ds_data; back,still=[],[]
    if not whole:
        n=len(ds_data.lost(dsout))
        if n or full:
            print('STEP %d finished files are missing or damaged, %s'%(n,'every file is looked at' if full else 'only these are made again'),flush=True); say(0.02,'Looking for missing files')
            try: back,still,q=ds_data.mend(sh.path,dsout,say=lambda p,s: (print('STEP %s'%s),say(0.02+0.95*p,plain(s))),now=now,full=full)
            except Exception as e: print('STEP the missing files could not be made: %s: %s'%(type(e).__name__,str(e)[:200]),flush=True); still=['?']*max(1,n)
            print('BACK %d %d'%(len(back),len(still)),flush=True)
    spoke=voices(sh.path,dsout,root,say=lambda p,s: (print('STEP %s'%s),say(0.05+0.9*p,plain(s))),now=now)
    open(dsout+'moviedir.txt','w',encoding='utf8',newline='').write(game+'movies/')
    json.dump(dict(version=DATA_VERSION),open(out+'converted.json','w'),indent=1)
    try: launcher_assets(sh.path,root,say=lambda p,s: say(0.97+0.03*p,s))
    except Exception as e: print('P 0.99 (launcher data skipped: %s)'%e,flush=True)
    mk=open(vf).read() if os.path.exists(vf) else ''
    if ' without ' in mk:
        w=why(dsout,root,own,sh.path.lower())
        if GONE: print('GONE '+'|'.join(GONE),flush=True)
        print('NOTE '+w,flush=True)
    elif spoke: print('NOTE '+spoke,flush=True)
    elif still: print('NOTE %d finished files are missing and could not be made again. Please press REPORT A BUG and send the file from your desktop.'%len(still),flush=True)
    say(1.0,'Ready'); print('OK %.0f s'%(time.time()-t0)); return 0
if __name__=='__main__':
    a=sys.argv[1:]
    if a and a[0]=='assets':
        if len(a)<3: print(''); sys.exit(2)
        try: n=launcher_assets(a[1],a[2],say); print('OK %d icons'%n)
        except Exception as e: print('FAILED %s: %s'%(type(e).__name__,e)); sys.exit(1)
        sys.exit(0)
    if len(a)<2: print(''); sys.exit(2)
    try: r=main(a[0],a[1],'repair' in a[2:])
    except Exception as e:
        import traceback as _tb
        tbs=_tb.format_exc(); tbf=_tb.extract_tb(e.__traceback__)
        loc=''
        if tbf:
            last=tbf[-1]; loc=' @ %s:%d in %s'%(os.path.basename(last.filename),last.lineno,last.name)
        try:
            os.makedirs(a[1],exist_ok=True)
            open(os.path.join(a[1],'_convert_crash.log'),'w',encoding='utf-8').write(tbs)
        except Exception: pass
        print('FAILED %s: %s%s'%(type(e).__name__,e,loc))
        for _ln in tbs.rstrip().splitlines(): print('# '+_ln)
        r=1
    sys.exit(r)
