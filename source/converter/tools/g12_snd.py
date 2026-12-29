import sys,os; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T); s=open(T+'snd_build.py',encoding='utf8').read()
def sub(a,b,n=1):
    global s
    assert s.count(a)>=1,a; s=s.replace(a,b)
sub("export_bol/snd/'","export_b12/game/snd/'")
i=s.index("    al=lambda n:True; has="); j=s.index("    return J\ndef build"); s=s[:i]+'''    al=lambda n:True; has=lambda *p:(lambda n:n.lstrip('_').startswith(p)); J=[]
    for e in('c5010_towerknight','c2080_fatofficial','c3010_dog'):
        for f in sorted(glob.glob(B+'enemies/'+e+'/*.bnk')): J.append((os.path.relpath(f,B).replace('\\\\','/')[:-4],e[:5],al))
    J+=[('music/music','music',has('m14')),('ambience/amb_str_general','ambience',has('amb_bol_2','amb_bol_1_2','arc_bol_2'))]
'''+s[j:]
sub("J=json.load(open(OUT+'snd.json',encoding='utf-8'))","J={**json.load(open('E:/DemonsSouls/source/nexus_ue/export_bol/snd/snd.json',encoding='utf-8')),**json.load(open(OUT+'snd.json',encoding='utf-8'))}")
i=s.index("for lv,pat in(("); j=s.index(":\n",i); s=s[:i]+"for lv,pat in(('boletaria12',['m02_01_00_00']),)"+s[j:]
i=s.index("WHO={"); j=s.index("}",i); s=s[:i]+"WHO={'c5010':'c5010_towerknight','c2080':'c2080_fatofficial','c3010':'c3010_dog'}"+s[j+1:]
exec(compile(s,'snd_build','exec'))
