import sys,os,glob
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from ds_pairs import OUT,AN,bones
WANT={7630:'bp200_selen',7702:'bp00_bilge_sit',7709:'bp00_scirviridlesquatting',7711:'bp00_ostravabol2',7712:'bp00_ostravabol4',7713:'bp00_patchesidleshrine2',7714:'bp00_urbain_idleleaning',8621:'bp00_rydell'}
def main():
    import conv_body as B
    sk=B.Skel(glob.glob('E:/DemonsSouls/data/models/characters/c0000_main/_cmn/*.cskl')[0]); B.O=OUT; L=[]
    for k,n in sorted(WANT.items()):
        for a,w in(('77','idle'),('78','talk')):
            f=AN+'c0000_main/animation/npc/_cmn/%s_%s.cani'%(n,w)
            if os.path.exists(f): L.append(('folk_a%s_%04d'%(a,k),f))
    assert len(L)>9,'the clips of the people are missing'
    r=B.write('knight__folk',sk,[],L,own=bones('knight',sk)); assert not r['faults'],r; print(len(L),'moves of the people,',round(r['mb'],1),'MB')
if __name__=='__main__': main()
