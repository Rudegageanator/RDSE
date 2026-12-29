import glob,os
D='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/Data/'
def main():
    keep={l.strip() for l in open('E:/DemonsSouls/source/nexus_ue/clean/rules/fog_puffs.txt',encoding='utf8') if l.strip() and l[0]!='#'}; n=k=0
    for p in sorted(glob.glob(D+'fx*.txt')):
        if os.path.getsize(p)>40e6: continue
        L=open(p,encoding='utf8',newline='').read().split('\n'); cur=None; ch=False
        for i,l in enumerate(L):
            if l[:2]=='C ': cur=l.split()[1]
            elif l[:3]=='E &':
                if cur in keep: k+=1
                else:
                    w=l.split(' '); w[1]=w[1][1:]; n+=1; ch=True
                    if p.replace('\\','/').endswith('/fxp.txt'): w[5]='0'
                    L[i]=' '.join(w)
        if ch: open(p,'w',encoding='utf8',newline='').write('\n'.join(L))
    print('layers of fog',k,'| taken as smoke',n)
if __name__=='__main__': main()
