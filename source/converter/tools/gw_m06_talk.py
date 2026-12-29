import sys,os; T='E:/DemonsSouls/source/nexus_ue/tools/'; sys.path.insert(0,T)
O='E:/DemonsSouls/source/nexus_ue/export_m06_00/game/_build/talk/'; os.makedirs(O,exist_ok=True); s=open(T+'talk_build.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert s.count(a)==1,a; s=s.replace(a,b)
sub("O=R+'export_bol/talk/'","O=%r"%O); sub("for mp in('m02','m01'):","for mp in('m06',):")
g={'__file__':T+'talk_build.py','__name__':'__main__'}; exec(compile(s,T+'talk_build.py','exec'),g)
