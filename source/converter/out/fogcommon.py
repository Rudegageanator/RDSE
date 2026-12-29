import lt_dump as L,os,json,re
src=open('lt_export.py',encoding='utf8').read(); i=src.index('def fog_box'); g={'L':L,'math':__import__('math')}
pre=src[:src.index('import skydome as SD')]
exec(compile(pre,'lt_export_head','exec'),g)
O={}
for w,k in (('Boletaria','m02'),('Storms','m03'),('Latria','m04'),('Valley','m05'),('Stonefang','m06'),('NexusM01','m01_00_00_00/_cmn')):
    R=[]
    for f,x,dis,d in g['comps']('worlds/%s/**/*.cgpr'%k,'FogVolume','Box'):
        T=None; t,s=L.B.xform(x); R.append(dict(name=x.n,room=f,flags=x.fl,disabled=dis,center_cm=g['ue'](t[9:]),size_cm=[round(s[0]*100,1),round(s[2]*100,1),round(s[1]*100,1)],axis_x=g['uv'](t[0:3]),axis_y=g['uv'](t[6:9]),axis_z=g['uv'](t[3:6]),settings=d,**g['fog_box'](d)))
    O[w]=R; print(w,len(R),'off',sum(bool(r['disabled']) for r in R),'replace',sum(r['blend']!='add' for r in R if not r['disabled']))
json.dump(O,open('../export_light/fogboxes_common.json','w'),indent=0)
for w in O:
    print('==',w)
    for r in O[w]:
        if r['disabled']: continue
        c=[round(v/100) for v in r['center_cm']]; s=[round(v/100) for v in r['size_cm']]; print('  %-34s %-7s prio %-4s c %s size %s ext %.4g scat %s fl %s'%(r['name'][:34],r['blend'],r['settings'].get('Priority','-'),c,s,r['extinction_per_m'],['%.3g'%a for a in r['scatter_per_m']],r['flags']))
