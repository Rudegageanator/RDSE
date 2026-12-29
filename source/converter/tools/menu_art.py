import struct,re,glob,os,sys
import numpy as np
from PIL import Image
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from ui_atlas import ctal,pages,A
R='E:/DemonsSouls/data/'; O='E:/DemonsSouls/source/nexus_ue/NexusUE/Content/Ds/ui/menu/'
EM=(16,20,25,31,39,49,62,78,99,140)
def fnv(s):
    h=0x811c9dc5
    for c in s.upper().encode(): h=((h^c)*0x01000193)&0xffffffff
    return h
def art():
    N=set()
    for f in ('uistartmenu','uiglobal','uicommon_gameplay','uihud'):
        N|={m.decode() for m in re.findall(rb'Tex_[A-Za-z0-9_]+',open(R+'other/ui/scripts/_cmn/%s.cgpr'%f,'rb').read())}
    P,w,h=pages(A['global'][1]); H={e[0]:e for e in ctal(A['global'][0])}; done=set(); n=0
    for s in sorted(N):
        e=H.get(fnv(s))
        if not e or s.lower() in done: continue
        done.add(s.lower()); u=[v*w for v in e[1][0::2]]; v=[k*h for k in e[1][1::2]]
        im=P[e[2]][round(min(v)):round(max(v)),round(min(u)):round(max(u))]
        if abs(u[0]-u[1])>1:
            im=im.transpose(1,0,2)
            if v[0]>v[3]: im=im[:,::-1]
            if u[0]>u[1]: im=im[::-1]
        else:
            if u[0]>u[3]: im=im[:,::-1]
            if v[0]>v[1]: im=im[::-1]
        Image.fromarray(im.copy(),'RGBA').save(O+s+'.png'); n+=1
    print(n,'sprites')
def font(edge):
    d=open(R+'text/text/ds/fonts/_cmn/menu-default.cfon','rb').read(); n=struct.unpack_from('<H',d,10)[0]; G={}
    for k in range(n):
        o=14+44*k; c,=struct.unpack_from('<I',d,o); G.setdefault(c,(struct.unpack_from('<6h',d,o+4),struct.unpack_from('<4f',d,o+16)))
    F=Image.open(R+'textures_dds/text/ds/fonts/_cmn/_ps5/menu-default_pages.dds').convert('RGBA').getchannel('A')
    L=[]
    for k,em in enumerate(EM):
        W=1024 if em<62 else 2048 if em<140 else 4096; at=np.zeros((W,W),'u1'); x=y=1; row=0; z=em/33
        for c,(s,u) in sorted(G.items()):
            if c<32 or c>0x17f and c not in(0x2018,0x2019,0x201c,0x201d,0x2013,0x2014,0x2026,0x2122): continue
            xo,adv,yo,bw,bh,_=s; b=[v*2048 for v in u]
            if c==32: L.append((k,c,0,0,0,0,0,0,adv)); continue
            ss=4; gw,gh=round(bw*z),round(bh*z)
            g=np.asarray(F.crop([round(v) for v in b]).resize((gw*ss,gh*ss),Image.BICUBIC),'f4')
            g=np.clip((g-edge)/6+.5,0,1).reshape(gh,ss,gw,ss).mean((1,3))
            ys,xs=np.nonzero(g>.01); x0,x1,y0,y1=xs.min(),xs.max()+1,ys.min(),ys.max()+1; g=g[y0:y1,x0:x1]
            if x+g.shape[1]+2>W: x=1; y+=row+2; row=0
            at[y:y+g.shape[0],x:x+g.shape[1]]=(g*255+.5); L.append((k,c,x,y,g.shape[1],g.shape[0],(xo-8)+x0/z,(yo-8)+y0/z,adv)); x+=g.shape[1]+2; row=max(row,g.shape[0])
        assert y+row<W,(em,y+row)
        im=np.full((W,W,4),255,'u1'); im[...,3]=at; Image.fromarray(im,'RGBA').crop((0,0,W,y+row+2)).save(O+'font_%d.png'%em)
    open(O+'font.txt','w').write('\n'.join(['%d'%len(EM)]+['%d'%e for e in EM]+[' '.join('%g'%v for v in l) for l in L])); print(len(L),'glyphs')
def water():
    import io
    b=bytearray(open(R+'textures_dds/textures/water/caustics/_ps5/causticflipbook_2dgobo.dds','rb').read()); b[128:132]=struct.pack('<I',71)
    i=Image.open(io.BytesIO(bytes(b))).convert('RGB'); k=i.width//4; i.crop((0,0,k,k)).convert('L').convert('RGB').save(O+'water.png')
def ramp():
    i=Image.new('RGBA',(4,256)); i.putdata([(255,255,255,round(255*(1-(1-y/255)**1.7))) for y in range(256) for _ in range(4)]); i.save(O+'ramp.png')
def keys():
    from PIL import ImageDraw,ImageFont
    f='C:/Program Files/Epic Games/UE_5.7/Engine/Content/Slate/Fonts/Roboto-Bold.ttf'; z=4; n=100*z
    def cap():
        i=Image.new('RGBA',(n,n),(0,0,0,0)); d=ImageDraw.Draw(i); d.rounded_rectangle((3*z,3*z,97*z,97*z),16*z,(160,160,164,255)); d.rounded_rectangle((9*z,7*z,91*z,85*z),12*z,(240,241,242,255)); return i,d
    def out(i,k): i.resize((100,100),Image.LANCZOS).save(O+'key_%s.png'%k)
    for k in ('Q','T','1','2','3','4','shift','wasd'):
        i,d=cap(); d.text((50*z,46*z),{'shift':'Shift','wasd':'WASD'}.get(k,k),font=ImageFont.truetype(f,(62 if len(k)==1 else 27)*z),fill=(16,16,18,255),anchor='mm'); out(i,k)
    for k in ('mouse','wheel'):
        i=Image.new('RGBA',(n,n),(0,0,0,0)); d=ImageDraw.Draw(i); d.rounded_rectangle((24*z,2*z,76*z,98*z),26*z,(242,243,244,255)); d.rectangle((24*z,37*z,76*z,40*z),(30,30,32,255)); d.rectangle((49*z,2*z,51*z,37*z),(30,30,32,255)); d.rounded_rectangle((45*z,12*z,55*z,36*z),5*z,(38,190,130,255) if k=='wheel' else (30,30,32,255)); out(i,k)
    for k in 'EFGR': i,d=cap(); d.text((50*z,46*z),k,font=ImageFont.truetype(f,62*z),fill=(16,16,18,255),anchor='mm'); out(i,k)
    i,d=cap(); d.line([(26*z,40*z),(26*z,58*z),(74*z,58*z),(74*z,40*z)],(16,16,18,255),8*z); out(i,'space')
    for k,s in(('left',-1),('right',1)):
        i,d=cap(); x=lambda v:(50+s*v)*z; d.line([(x(-26),46*z),(x(8),46*z)],(16,16,18,255),11*z); d.polygon([(x(26),46*z),(x(2),26*z),(x(2),66*z)],(16,16,18,255)); out(i,k)
    i=Image.new('RGBA',(n,n),(0,0,0,0)); d=ImageDraw.Draw(i); c=(214,208,180,255); d.polygon([(6*z,52*z),(28*z,30*z),(50*z,24*z),(72*z,30*z),(94*z,52*z),(72*z,72*z),(50*z,78*z),(28*z,72*z)],outline=c,width=7*z); d.ellipse((33*z,34*z,67*z,68*z),outline=c,width=5*z); d.ellipse((42*z,43*z,58*z,59*z),outline=c,width=4*z); d.line([(12*z,12*z),(90*z,92*z)],(190,24,20,255),8*z); out(i,'hidden')
    for k,s in(('mouse_l',1),('mouse_r',-1)):
        i=Image.new('RGBA',(n,n),(0,0,0,0)); d=ImageDraw.Draw(i); d.rounded_rectangle((24*z,2*z,76*z,98*z),26*z,(242,243,244,255))
        m=Image.new('L',(n,n),0); ImageDraw.Draw(m).rounded_rectangle((24*z,2*z,76*z,98*z),26*z,255); q=Image.new('L',(n,n),0); ImageDraw.Draw(q).rectangle((50*z,0,n,38*z) if s>0 else (0,0,50*z,38*z),fill=255)
        g=Image.new('RGBA',(n,n),(38,190,130,255)); i.paste(g,(0,0),Image.composite(m,Image.new('L',(n,n),0),q)); d.rectangle((24*z,37*z,76*z,40*z),(30,30,32,255)); d.rounded_rectangle((45*z,12*z,55*z,36*z),5*z,(30,30,32,255)); out(i,k)
if __name__=='__main__': os.makedirs(O,exist_ok=True); water(); ramp(); keys(); art(); font(int(sys.argv[1]) if len(sys.argv)>1 else 127)
