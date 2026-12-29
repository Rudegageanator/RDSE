import sys,os,re,json,glob,wave
R='E:/DemonsSouls/source/nexus_ue/'; sys.path[:0]=[R+'out',R+'tools']
import numpy as np, film_export as F, snd_build as SB
D='E:/DemonsSouls/data/'; OUT=R+'NexusUE/Content/Ds/film_snd_vo/'; FJ=R+'NexusUE/Content/Ds/Data/film.json'; VOICES=('01','04','09','12','18','19')
def main():
    os.makedirs(OUT,exist_ok=True); have=json.load(open(FJ,encoding='utf-8')); have=have.get('films',have); banks=[SB.Bank(SB.B+'avatar/vo_avt%s.bnk'%n) for n in VOICES]
    names=sorted(n for n in banks[0].N if n.startswith('vo_scn')); made=0; films={}; note=[]
    for n in names:
        for q,bk in enumerate(banks):
            w=OUT+'%s_%d.wav'%(n,q)
            if os.path.exists(w): continue
            P,_=SB.run(bk,bk.N[n],0,{}); m,sr,g=SB.mix(P[0]['v'],True)
            with wave.open(w,'wb') as h: h.setnchannels(m.shape[1]); h.setsampwidth(2); h.setframerate(sr); h.writeframes((np.clip(m*g,-1,1)*32767).round().astype('<i2').tobytes())
            made+=1
    for d in sorted(glob.glob(D+'other/cinematics/scn*')):
        nm=os.path.basename(d); fid=str(int(nm[3:9])); cams=sorted(glob.glob(D+'animations/cinematics/%s/animation/_cmn/*_camera.cani'%nm))
        if not cams or not glob.glob(d+'/animation/_cmn/*.caws'): continue
        shots=[]; t=0.
        for f in cams: c=F.camera(f); shots.append(dict(shot=int(os.path.basename(f)[1:5]),start=round(t,4),length=c['length'])); t+=c['length']
        try: E=F.events(nm,shots)
        except Exception as e: note.append('%s: events not read (%r)'%(nm,e)); continue
        vo=[[e['sound']+'_#.wav',e['time']] for e in E if e.get('sound','').startswith('vo_scn') and not e['cut_off']]
        if not vo: continue
        if fid not in have: note.append('%s: film %s is not in film.json, voices %s'%(nm,fid,vo)); continue
        old={s[0] for s in have[fid].get('snd',[])}; vo=[v for v in vo if v[0] not in old]
        if vo: films[fid]=vo; note.append('%s: film %s gets %s'%(nm,fid,vo))
        else: note.append('%s: film %s has its voices already'%(nm,fid))
    json.dump(dict(note='film id -> [player voice file (# = voice 0-5 of Ds::Save.Voice, folder Content/Ds/film_snd_vo), seconds from the film start]; tools/film_vo.py',films=films),open(R+'NexusUE/Content/Ds/Data/film_vo.json','w'),indent=1)
    print('sounds',len(names),'files made',made,'of',len(names)*len(VOICES)); print('\n'.join(note))
if __name__=='__main__': main()
