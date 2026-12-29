import glob,os,shutil
R='E:/DemonsSouls/source/nexus_ue/'; X='E:/DemonsSouls/data/textures_dds/ui/textures/hud/'; O=R+'NexusUE/Content/Ds/ui/pics/'
def main():
    from PIL import Image
    os.makedirs(O,exist_ok=True); n=0
    for d in('export_bol/item/icon/','export_bol/ui/hud/'):
        for f in sorted(glob.glob(R+d+'*.png')): shutil.copyfile(f,O+os.path.basename(f).lower()); n+=1
    m=0; no=[]
    for k in('bodyrestored','demonvanquished','phantomdestroyed','soulsretrieved','targetdestroyed','youdied'):
        for e in('','_underlines' if k=='youdied' else '_blurred'):
            for l in('en-gb','en'):
                p=X+'eventmessages/%s/_ps5/eventmessage_%s%s.dds'%(l,k,e)
                if os.path.exists(p): Image.open(p).convert('RGBA').save(O+'eventmessage_%s%s.png'%(k,e)); m+=1; break
            else: no.append(k+e)
    p=X+'_ps5/hud_telescopeoverlay.dds'
    if os.path.exists(p): Image.open(p).convert('RGBA').save(O+'hud_telescopeoverlay.png'); m+=1
    else: no.append('hud_telescopeoverlay')
    for p in(os.environ['DS_GAME'].rstrip('/')+'/sce_sys/pic0.png',):
        if os.path.exists(p): Image.open(p).convert('RGB').save(O+'build_start.jpg',quality=94); m+=1; break
    else: no.append('build_start')
    print('things and frames',n,'| messages and pages',m,'| not found',no)
if __name__=='__main__': main()
