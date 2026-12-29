import re
s=open('E:/DemonsSouls/source/nexus_ue/tools/nav_build.py',encoding='utf8').read(); s=s.replace("os.path.dirname(os.path.abspath(__file__))","'E:/DemonsSouls/source/nexus_ue/tools'")
s=s.replace("for m,key,off in(('m02_00_00_00','Boletaria',0),('m01_00_00_00','Nexus',480)):\n","for key,off in(('Tutorial',0),):\n V=[];T=[]; nv=0\n for m in('m08_00_00_00','m08_01_00_00'):\n").replace("V=[];T=[]; nv=0\n    b,S","pass\n    b,S")
s=s.replace("used={nm(b,e,struct.unpack_from('<Q',b,e)[0])[:7] for e in S['PARTS_PARAM_ST'] if struct.unpack_from('<I',b,e+8)[0]==8}","used={nm(b,e,struct.unpack_from('<Q',b,e)[0])[:7]:struct.unpack_from('<6f',b,e+0x20) for e in S['PARTS_PARAM_ST'] if struct.unpack_from('<I',b,e+8)[0]==8}")
s=s.replace("V+=v.tolist();","q=used[k[:7]]; a=np.radians(q[4])*SIGN; v=np.stack([v[:,0]*np.cos(a)+v[:,2]*np.sin(a),v[:,1],-v[:,0]*np.sin(a)+v[:,2]*np.cos(a)],1)+np.array(q[:3]) if len(v) else v; V+=v.tolist();")
i=s.index('    V=np.array(V)'); s=s[:i]+'\n'.join(l[3:] if l.startswith('    ') else l for l in s[i:].split('\n')); import sys
SIGN=float(sys.argv[1]); exec(compile(s,'nav','exec'))
