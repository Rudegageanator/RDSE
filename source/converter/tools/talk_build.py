import struct,json,os,re,sys,glob,ctypes,wave
import numpy as np
D='E:/DemonsSouls/data/'; R='E:/DemonsSouls/source/nexus_ue/'; O=R+'export_bol/talk/'; sys.path.insert(0,R+'tools'); from bnd3 import bnd

COND={
 1:('dist',1,'distance player to this person in metres','0x2b05d0'),
 2:('talk_done',1,'the talk started by say() has ended: no line active (TalkMan+0x21) and no message box open','case 2'),
 3:('self_dead',1,'this person has 0 HP','chr+0x710 <= 0'),
 4:('talk_pressed',1,'player pressed the action button now and no talk is active','obj+0x20, TalkMan+0x21/+0x22'),
 5:('was_hit',1,'somebody hit this person since the last forget_hit()','obj+0x28 attacker != -1'),
 6:('self_hp',1,'own HP in percent','0x2b0770: 100*hp/max'),
 8:('angle',0,'angle between facing and the line player-person in degrees. 45 is used for starting, 120 for breaking off, 180 = any. WHICH of the two is facing is not fully decoded; the prompt rule of the game is the player facing the person','0x2b0950'),
 9:('hit_by_player',1,'the attacker in was_hit is the local player','obj+0x28 compared with player'),
 14:('prompt_on',1,'the one-line Talk prompt of this person is showing','obj+0x170'),
 15:('flag',1,'event flag n is set (1/0)','0x2a7550'),
 16:('has_item',0,'player has item (kind 0 weapon, 1 armour, 2 ring, 3 goods; id). Difference to owns_item not proven (carried or worn)','0x4325a0'),
 17:('owns_item',0,'player owns item (kind,id)','0x432420'),
 19:('player_is_phantom',1,'local player is a phantom in another world (neither living 0 nor soul form 8)','case 19'),
 20:('menu_bits',0,'menu state test, not used by these people','case 20'),
 21:('menu_bits2',0,'menu state test, not used by these people','case 21'),
 22:('yes_no',1,'answer of the confirm box: 0 none yet, 1 first button (yes), 2 second (no)','menu+0x85c'),
 23:('choice',1,'id of the chosen talk-menu entry; 0 = closed without choice','case 23 with menu ids of add_choice'),
 25:('menu_open',1,'menu n is open (11 shop, 12 storage, 13 storage with mode, 23 raise soul level, 24 learn, 25 attune, 26, 43, 45, 46, 49)','menu state n != 0'),
 26:('self_busy',0,'this person cannot talk now (character state bits 0x10000/0x20000, or not loaded). Exact state not proven','chr+0x57e, chr+0xc'),
 27:('player_dead',1,'player has 0 HP','player+0x710 <= 0'),
 28:('menu_nothing_done',1,'menu n closed without buying or doing anything = 1, something was done = 0','menu state 0xd3 compared with n'),
 29:('player_stat',0,'player status value n; which index is which is not proven','table 0x24fca70'),
 30:('player_moved',1,'player walked at least n metres away from where he stood (position refreshed every 1 s) = 1','obj+0x50'),
 31:('other_talking',1,'another person is talking right now','case 31'),
 32:('rested',1,'cool-down since the last talk is over (2.5 s, rest_done() ends it at once)','obj+0x190 >= obj+0x18c, default 2.5 at 0x24f7790'),
 33:('talk_lock',0,'a lock flag of the talk manager (Maiden in Black only)','TalkMan+0x64'),
 34:('num34',0,'number, meaning not proven','0x2b0dd0'),
 35:('player_type',1,'0 living, 8 soul form, 1 blue phantom, 2 black phantom','event_define.lua CHR_TYPE_*'),
 36:('no_talk_active',1,'no line active','TalkMan+0x21 ^ 1'),
}
CMD={
 0:('note',1,'developer label, does nothing',('text',)),
 1:('say',1,'say TalkParam rows first, first+1, ... until a row number is missing. limit -1 = each line lasts as long as its voice; the action button skips to the next line. If once_flag is set already, nothing is said and talk_done is true at once. The same talk broken off before goes on at the line it was broken off, unless forget() was called',('first','limit','once_flag')),
 2:('event',1,'call Lua event OnEvent_<id>',('id',)),
 4:('turn_hostile',0,'make the person hostile to the attacker; not used by these people',()),
 5:('forget_hit',1,'clear was_hit / hit_by_player',()),
 6:('prompt',1,'show the one-line prompt with this text id (10010200 = Talk); -1 hides it',('text_id',)),
 8:('stop',1,'cut the current talk off (0 = left, 3 = attacked)',('reason',)),
 9:('forget',1,'the broken-off talk will not go on later; next time it starts from its first line',()),
 10:('open_choices',1,'open the talk menu with the entries added before',('a','b','c')),
 11:('set_flag',1,'event flag id = value',('id','value')),
 12:('close_choices',1,'close the talk menu',()),
 17:('ask',1,'confirm box with text and two buttons',('kind','text_id','yes_text_id','no_text_id','default')),
 18:('close_ask',1,'close the confirm box',()),
 19:('add_choice',1,'add an entry to the talk menu',('id','text_id')),
 20:('clear_choices',1,'remove all entries',()),
 22:('open_shop',1,'shop with ShopLineupParam rows first..last (menu 11)',('first','last')),
 23:('open_storage',1,'storage (menu 12)',()),
 24:('open_storage_mode',0,'menu 13 with a mode; which mode is which is not proven',('mode',)),
 25:('open_menu43',0,'menu 43, not proven',()),
 26:('open_learn',1,'learn menu (menu 24) with ShopLineupParam rows first..last',('first','last')),
 27:('open_menu46',0,'menu 46 with rows first..last, not proven',('first','last')),
 28:('open_attune',0,'menu 25; used behind the text Attune',()),
 29:('open_menu45',0,'menu 45, not proven',()),
 30:('open_menu26',0,'menu 26, not proven',()),
 31:('open_level_up',1,'raise soul level (menu 23, Maiden in Black)',()),
 32:('close_menus',1,'close every open shop/service menu',()),
 34:('open_menu49',0,'menu 49, not proven',()),
 35:('reset_menu_done',1,'forget that something was bought (see menu_nothing_done)',()),
 36:('rest_done',1,'end the 2.5 s cool-down at once',()),
 39:('clear_lock',0,'clears the lock of talk_lock (Maiden in Black only)',()),
 38:('radius',1,'the machine runs only while the player is this near, metres (default 17)',('m',)),
}
class P:
    def __init__(s,b): s.b=b; s.p=12; s.o={}
    def u(s): v=struct.unpack_from('<I',s.b,s.p)[0]; s.p+=4; return v
    def h(s): v=struct.unpack_from('<H',s.b,s.p)[0]; s.p+=2; return v
    def ptr(s,f):
        c=s.h(); i=s.u()
        if c==0: return None
        if i in s.o: return s.o[i]
        c2=s.h(); s.u(); assert c2==c
        o={}; s.o[i]=o; f(o); return o
    def vec(s,f): c=s.h(); assert c==2; return [f() for _ in range(s.u())]
    def buf(s): c=s.h(); assert c==6; n=s.u(); v=s.b[s.p:s.p+n]; s.p+=n; return v
    def ev(s,o): o['id']=s.u(); n=s.u(); o['a']=[s.buf() for _ in range(n-1)]
    def E(s): return s.ptr(s.ev)
    def tr(s,o): o['c']=s.buf(); o['e']=s.vec(s.E)
    def T(s): return s.ptr(s.tr)
    def st(s,o): o['id']=s.u(); o['t']=s.vec(s.T); o['in']=s.vec(s.E); o['out']=s.vec(s.E)
    def S(s): return s.ptr(s.st)
def load(b):
    p=P(b); p.u(); p.u()
    for i in range(p.h()): l=p.u(); p.p+=l
    p.h(); p.u()
    def mp(o):
        o['id']=p.u(); o['init']=p.S(); o['S']=p.vec(p.S); o['T']=p.vec(p.T); p.p+=8; o['to']=[p.S() for _ in o['T']]
        for t,q in zip(o['T'],o['to']): t['to']=q['id']
    M=p.vec(lambda:p.ptr(mp)); assert p.p==len(b); return M
OPS={0x8c:'+',0x8d:'neg',0x8e:'-',0x8f:'*',0x90:'/',0x91:'<=',0x92:'>=',0x93:'<',0x94:'>',0x95:'==',0x96:'!=',0x98:'and',0x99:'or',0x9a:'not'}
def ex(b):
    i=0; s=[]
    while b[i]!=0xa1:
        c=b[i]; i+=1
        if c<0x80: s.append(c-64)
        elif c==0x80: s.append(round(struct.unpack_from('<f',b,i)[0],4)); i+=4
        elif c==0x81: s.append(round(struct.unpack_from('<d',b,i)[0],4)); i+=8
        elif c==0x82: s.append(struct.unpack_from('<i',b,i)[0]); i+=4
        elif 0x84<=c<=0x8a: n=c-0x84; a=s[len(s)-n:]; del s[len(s)-n:]; f=s.pop(); used_c.add(f); s.append([COND[f][0] if f in COND else 'f%d'%f]+a)
        elif c==0xa5:
            e=i
            while b[e:e+2]!=b'\0\0': e+=2
            s.append(['text',b[i:e].decode('utf-16-le')]); i=e+2
        elif c in(0x9a,0x8d): s.append([OPS[c],s.pop()])
        elif c in OPS:
            y=s.pop(); x=s.pop(); o=OPS[c]
            s.append([o]+[z for q in(x,y) for z in(q[1:] if isinstance(q,list) and q[0]==o else [q])] if o in('and','or') else [o,x,y])
        else: raise Exception(hex(c))
    assert len(s)==1 and i==len(b)-1; return s[0]
NEG={'==':'!=','!=':'=='}
def say(e,top=1):
    if not isinstance(e,list): return str(e)
    o=e[0]
    if o in('and','or'): t=(' %s '%o).join(say(x,0) for x in e[1:]); return t if top else '(%s)'%t
    if o=='not': return 'not '+say(e[1],0)
    if o=='neg': return '-'+say(e[1],0)
    if o in('==','!=') and e[2] in(0,1) and isinstance(e[1],list) and e[1][0] in BOOL: return ('' if (o=='==')==(e[2]==1) else 'not ')+say(e[1],0)
    if o in OPS.values(): return '%s %s %s'%(say(e[1],0),o,say(e[2],0))
    return o if len(e)==1 else '%s(%s)'%(o,','.join(say(x) for x in e[1:]))
BOOL={COND[k][0] for k in(2,3,4,5,9,14,15,16,17,19,25,26,27,28,30,31,32,36)}
used_c=set(); used_e=set()
def cmd(e):
    i=e['id']; used_e.add(i); a=[ex(x) for x in e['a']]; a=[x[1] if isinstance(x,list) and x[0]=='text' else -x[1] if isinstance(x,list) and x[0]=='neg' else x for x in a]
    n=CMD.get(i); d={'do':n[0] if n else 'cmd%d'%i}
    for k,x in enumerate(a): d[n[3][k] if n and k<len(n[3]) else 'a%d'%k]=x
    return d
def machine(b):
    out=[]
    for m in load(b):
        S={}
        for s in m['S']:
            q={'do':[cmd(e) for e in s['in']]}
            if s['out']: q['leave']=[cmd(e) for e in s['out']]
            q['next']=[]
            for t in s['t']:
                c=ex(t['c']); n={'to':t['to'],'if':'always' if c==1 else say(c),'c':c}
                if t['e']: n['do']=[cmd(e) for e in t['e']]
                q['next'].append(n)
            S[str(s['id'])]=q
        out.append({'start':m['init']['id'],'states':S})
    assert len(out)==1; return out[0]
_L=ctypes.CDLL(R+'tools/at9/at9.dll'); _L.Atrac9GetHandle.restype=ctypes.c_void_p
class I(ctypes.Structure): _fields_=[(x,ctypes.c_int) for x in('ch','cfg','sr','sf','nf','fs','wl')]+[('c',ctypes.c_ubyte*4)]
def chunks(b):
    o=12; ck={}
    while o+8<=len(b): t,n=struct.unpack_from('<4sI',b,o); ck[t]=b[o+8:o+8+n]; o+=8+n+(n&1)
    return ck
def at9(f,w):
    ck=chunks(open(f,'rb').read()); tot,_,dl=struct.unpack('<3I',ck[b'fact'][:12]); sr=struct.unpack_from('<I',ck[b'fmt '],4)[0]
    if os.path.exists(w) and os.path.getsize(w)>44: return round(tot/sr,3)
    d=ck[b'data']; n,blk=struct.unpack_from('<H',ck[b'fmt '],2)[0],struct.unpack_from('<H',ck[b'fmt '],12)[0]; u=ctypes.c_int(); i=I()
    if n==16:
        cfg=struct.pack('>I',0xFE<<24|7<<20|1535<<5|2<<3); H=[ctypes.c_void_p(_L.Atrac9GetHandle()) for _ in range(16)]; assert all(_L.Atrac9InitDecoder(h,cfg)==0 for h in H)
        pcm=(ctypes.c_short*256)(); out=[]
        for s in range(0,len(d)-blk+1,blk):
            p=s; used=[0]*16
            for k in range(4):
                for c,h in enumerate(H):
                    assert _L.Atrac9Decode(h,d[p:s+blk]+b'\0'*16,pcm,ctypes.byref(u))==0,(f,s,k,c); used[c]+=u.value; p+=u.value
                    if k==3: p+=blk//16-used[c]
                    if c==0: out.append(np.frombuffer(pcm,np.int16).copy())
            assert p==s+blk
        for h in H: _L.Atrac9ReleaseHandle(h)
    else:
        h=ctypes.c_void_p(_L.Atrac9GetHandle()); assert _L.Atrac9InitDecoder(h,ck[b'fmt '][44:48])==0,f
        _L.Atrac9GetCodecInfo(h,ctypes.byref(i)); out=[]; pcm=(ctypes.c_short*(i.fs*n))()
        for s in range(0,len(d)-i.sf+1,i.sf):
            p=s
            for k in range(i.nf):
                assert _L.Atrac9Decode(h,d[p:s+i.sf]+b'\0'*16,pcm,ctypes.byref(u))==0,(f,s); p+=u.value; out.append(np.frombuffer(pcm,np.int16).copy())
        _L.Atrac9ReleaseHandle(h)
    a=np.concatenate(out).reshape(-1,n%16 or 1)[dl:dl+tot]; assert len(a)==tot and sr==48000,(f,len(a),tot)
    with wave.open(w,'wb') as q: q.setnchannels(a.shape[1]); q.setsampwidth(2); q.setframerate(sr); q.writeframes(a.tobytes())
    return round(tot/sr,3)
def ctxt(n):
    t=open(D+'text/text/ds/_cmn/%s.en.ctxt'%n,encoding='utf-8-sig').read(); return {int(m[1]):m[2].replace('\\n','\n') for m in re.finditer(r'(?m)^[A-Z_]+_(\d+):[0-9A-F]+=(.*)$',t)}
def main():
    os.makedirs(O+'voice',exist_ok=True)
    TP={r['id']:r for r in json.load(open(R+'export_bol/data/TalkParamNA.json',encoding='utf-8'))}; TX=ctxt('talk_msg'); ui={}
    for n in('action_event_info','line_help','dialog','menu_common'): 
        for k,v in ctxt(n).items(): ui.setdefault(k,v)
    V={os.path.basename(f)[1:-4]:f.replace('\\','/') for f in glob.glob(D+'sound/sound/streams/02_dialogue/en/*/v*.at9')}
    AL={int(a):int(b) for a,b in re.findall(r'id="(\d+)" numAlts="(\d+)"',open(D+'other/misc/_cmn/dstalkalternates.cxml',encoding='utf-8').read())}
    FC={}
    for f in glob.glob(D+'animations/characters/*/animation/dialogue/**/v*_face*.cani',recursive=True):
        f=f.replace('\\','/')[len(D):]; m=re.match(r'v(\d+(?:_[a-z])?)_face(_add)?',os.path.basename(f)) ; m and FC.setdefault(m[1],{}).__setitem__('add' if m[2] else 'face',f)
    AN={}
    for l in open(D+'other/misc/animationnamemappings/animationimportdefinitions_c0000_anims.csv',encoding='utf-8-sig').read().split('\n')[1:]:
        q=l.split(',')
        if len(q)>4 and q[2].isdigit(): AN.setdefault(int(q[2]),q[3])
    talks={}; texts=set(); starts=set()
    for mp in('m02','m01'):
        for n,b in sorted(bnd(D+'scripts/cp11demonssouls/dvdroot/script/talk/%s.talkesdbnd'%mp).items()):
            m=re.match(r't0*(\d+)\.esd$',n)
            if not m: continue
            q=machine(b); q={'map':mp,**q}; talks[m[1]]=q
            q['says']=sorted({c['first'] for s in q['states'].values() for c in s['do'] if c['do']=='say'}); starts|=set(q['says'])
            for s in q['states'].values():
                for c in s['do']: texts|={v for k,v in c.items() if k.endswith('text_id') and isinstance(v,int) and v>0}
    lines={}; miss=[]
    for s in sorted(starts):
        i=s
        if i not in TP: miss.append('talk %d has no row'%i)
        while i in TP and i not in lines:
            r=TP[i]; vid=str(r['voiceId']); nx=i+1 if i+1 in TP else -1; l={'text':TX.get(r['msgId'],''),'voice':[],'next':nx}
            for k in [vid]+[vid+'_'+c for c in 'abcdef'[:AL.get(r['voiceId'],0)]]:
                if k not in V:
                    if r['voiceId']>0: miss.append('line %d: no voice v%s'%(i,k))
                    continue
                x={'wav':'voice/v%s.wav'%k,'sec':at9(V[k],O+'voice/v%s.wav'%k)}; x.update(FC.get(k,{})); l['voice'].append(x); l['who']=V[k].split('/')[-2]
            if r['msgId'] in TX and TX[r['msgId']]=='UNUSED DATA': l['end']=1
            if r['motionId']>0:
                c='c2000_dregling' if l.get('who')=='33_dreglingmerchant' else 'c0000_main'; f='animations/characters/%s/animation/%s/a00_%04d.cani'%(c,'a00/_cmn' if c[1]=='0' else '_cmn',r['motionId'])
                l['motion']={'id':r['motionId'],'name':AN.get(r['motionId'],''),'loop':r['isMotionLoop'],'clip':f if os.path.exists(D+f) else ''}
            for a,b in(('returnPos','return_to'),('eventId','read_flag'),('reactionId','reaction')):
                if r[a] not in(0,-1): l[b]=r[a]
            lines[i]=l; i+=1
    for q in talks.values():
        w={}
        for s in q['says']:
            if s in lines and 'who' in lines[s]: w[lines[s]['who']]=w.get(lines[s]['who'],0)+1
        q['voice_folder']=max(w,key=w.get) if w else ''
    J={'about':'Original conversation machines. Run one machine per person: enter state start, run its do list, then every frame test next in order and take the first whose c is true (leave list of the old state, do of the arrow, do of the new state). c is the same condition as if, as nested lists [operator or function, arguments...]; a bare number is a constant. Distances are metres, angles degrees, seconds from the voice files. lines: next = the row said after this one (-1 = talk ends); voice = all takes (first the plain one, later the others, without repeating); face / add = original clips played with that take (face bones / additive head and body); return_to + read_flag: when line return_to has finished, event flag read_flag is set, and from then on a say() starting at this row starts at return_to instead; motion = body animation during the line.',
       'conditions':{COND[k][0]:{'code':k,'means':COND[k][2],'proof':'eboot '+COND[k][3],'sure':bool(COND[k][1])} for k in sorted(used_c) if k in COND},
       'commands':{CMD[k][0]:{'code':k,'means':CMD[k][2],'args':CMD[k][3],'sure':bool(CMD[k][1])} for k in sorted(used_e) if k in CMD},
       'unknown':{'conditions':sorted(k for k in used_c if k not in COND),'commands':sorted(k for k in used_e if k not in CMD)},
       'ui_text':{str(k):ui.get(k,'') for k in sorted(texts)},'talks':talks,'lines':{str(k):v for k,v in sorted(lines.items())}}
    json.dump(J,open(O+'talk.json','w',encoding='utf-8'),ensure_ascii=False,indent=1)
    print(len(talks),'machines',len(lines),'lines',sum(len(l['voice']) for l in lines.values()),'voices; unknown',J['unknown']); print('no text for',[k for k,v in J['ui_text'].items() if not v]); print('\n'.join(miss))
if __name__=='__main__': main()
