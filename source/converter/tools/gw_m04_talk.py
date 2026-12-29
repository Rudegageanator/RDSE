import sys; T='E:/DemonsSouls/source/nexus_ue/tools/'; R='E:/DemonsSouls/source/nexus_ue/'
s=open(T+'talk_build.py',encoding='utf8').read()
def sub(a,b):
    global s
    assert s.count(a)==1,a; s=s.replace(a,b)
O=R+'export_m04_00/game/_build/talk/'
sub("O=R+'export_bol/talk/'","O=%r"%O); sub("for mp in('m02','m01'):","for mp in('m04',):")
exec(compile(s,T+'talk_build.py','exec'),{'__name__':'__main__','__file__':T+'talk_build.py'})
