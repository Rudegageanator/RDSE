import json,sys,os,collections,numpy as np
R='E:/DemonsSouls/source/nexus_ue/'; J=json.load(open(R+'export_shade/shade.json')); out=[]; seen=set(); n=collections.Counter(); sw=lambda v: np.array([v[0],v[2],v[1]],float)
def quat(M):
    t=M[0][0]+M[1][1]+M[2][2]
    if t>0:
        s=(t+1)**.5; w=.5*s; s=.5/s; return [(M[1][2]-M[2][1])*s,(M[2][0]-M[0][2])*s,(M[0][1]-M[1][0])*s,w]
    i=0
    if M[1][1]>M[0][0]: i=1
    if M[2][2]>M[i][i]: i=2
    j=(i+1)%3; k=(j+1)%3; s=(M[i][i]-M[j][j]-M[k][k]+1)**.5; q=[0,0,0,0]; q[i]=.5*s; s=.5/s; q[3]=(M[j][k]-M[k][j])*s; q[j]=(M[i][j]+M[j][i])*s; q[k]=(M[i][k]+M[k][i])*s; return q
for x in J:
    if not os.path.exists(R+'export_shade/mesh/%s.glb'%x['m']): n['no mesh']+=1; continue
    t=x['t']; s=x['s']; A=np.array([sw(t[0:3]),sw(t[6:9]),sw(t[3:6])]); L=np.linalg.norm(A,axis=1); A/=L[:,None]; sc=np.array([s[0],s[2],s[1]])*L
    if np.linalg.det(A)<0: A[1]=-A[1]; sc[1]=-sc[1]; n['mirrored']+=1
    q=quat(A); p=sw(t[9:12])*100; k=(x['w'],x['m'],tuple(np.round(p)),tuple(np.round(q,2)))
    if k in seen: n['twice']+=1; continue
    seen.add(k); out.append('S %s %s %s %s %.2f %.2f %.2f %.7f %.7f %.7f %.7f %.5f %.5f %.5f'%(x['w'],x['part'],x['r'],x['m'],*p,*q,*sc)); n[x['part']+' '+x['k']]+=1
f=R+('NexusUE/Content/Ds/Data/' if '--live' in sys.argv else 'out/')+'shade.txt'; open(f,'w',newline='\n').write('# the original\'s light blockers: tools/shade_export.py, tools/shade_data.py\n'+'\n'.join(out)+'\n'); print(f,len(out),dict(n))
