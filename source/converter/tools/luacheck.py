import re,sys
def toks(t):
    L=[];n=1
    for m in re.finditer(r'(--\[\[.*?\]\]|--[^\n]*)|(\s+)|("(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\')|(\d+\.?\d*(?:[eE][-+]?\d+)?|\.\d+)|([A-Za-z_]\w*)|(\.\.\.|\.\.|==|~=|<=|>=|.)',t,re.S):
        s=m.group(0)
        if m.group(3): L.append(('s',s,n))
        elif m.group(4): L.append(('n',s,n))
        elif m.group(5): L.append(('k' if s in KW else 'i',s,n))
        elif m.group(6): L.append(('o',s,n))
        n+=s.count('\n')
    return L+[('e','<eof>',n)]
KW=set('and break do else elseif end false for function if in local nil not or repeat return then true until while'.split())
class P:
    def __init__(s,t): s.T=toks(t);s.p=0;s.err=[]
    def v(s): return s.T[s.p][1]
    def bad(s,w): raise SyntaxError(f'line {s.T[s.p][2]}: {w} at {s.v()!r}')
    def is_(s,x):
        if s.v()==x and s.T[s.p][0]!='s': s.p+=1; return True
    def need(s,x): s.is_(x) or s.bad('expected '+x)
    def name(s): 
        if s.T[s.p][0]!='i': s.bad('name expected')
        s.p+=1
    def block(s,*E):
        while not(s.v() in E and s.T[s.p][0]!='s'):
            if s.T[s.p][0]=='e': s.bad('unfinished') if E!=('<eof>',) else None; return
            s.stat()
    def stat(s):
        if s.is_(';'): return
        if s.is_('if'):
            s.exp(); s.need('then'); s.block('elseif','else','end')
            while s.is_('elseif'): s.exp(); s.need('then'); s.block('elseif','else','end')
            if s.is_('else'): s.block('end')
            s.need('end')
        elif s.is_('while'): s.exp(); s.need('do'); s.block('end'); s.need('end')
        elif s.is_('do'): s.block('end'); s.need('end')
        elif s.is_('repeat'): s.block('until'); s.need('until'); s.exp()
        elif s.is_('for'):
            s.name()
            if s.is_('='): s.exp(); s.need(','); s.exp(); s.is_(',') and s.exp()
            else:
                while s.is_(','): s.name()
                s.need('in'); s.exps()
            s.need('do'); s.block('end'); s.need('end')
        elif s.is_('function'):
            s.name()
            while s.is_('.') or s.is_(':'): s.name()
            s.body()
        elif s.is_('local'):
            if s.is_('function'): s.name(); s.body(); return
            s.name()
            while s.is_(','): s.name()
            s.is_('=') and s.exps()
        elif s.is_('return'):
            if s.v() not in('end','else','elseif','until',';','<eof>'): s.exps()
            s.is_(';')
        elif s.is_('break'): pass
        else:
            c=s.suf()
            if s.v() in(',','='):
                while s.is_(','): s.suf()
                s.need('='); s.exps()
            elif not c: s.bad('statement expected')
    def body(s):
        s.need('(')
        while not s.is_(')'): (s.is_('...') or s.name()); s.is_(',')
        s.block('end'); s.need('end')
    def exps(s):
        s.exp()
        while s.is_(','): s.exp()
    def suf(s):
        if s.is_('('): s.exp(); s.need(')')
        else: s.name()
        c=False
        while 1:
            if s.is_('.'): s.name(); c=False
            elif s.is_('['): s.exp(); s.need(']'); c=False
            elif s.is_(':'): s.name(); s.args(); c=True
            elif s.v() in('(','{') or s.T[s.p][0]=='s': s.args(); c=True
            else: return c
    def args(s):
        if s.T[s.p][0]=='s': s.p+=1
        elif s.v()=='{': s.table()
        else:
            s.need('(')
            if not s.is_(')'): s.exps(); s.need(')')
    def table(s):
        s.need('{')
        while not s.is_('}'):
            if s.is_('['): s.exp(); s.need(']'); s.need('='); s.exp()
            elif s.T[s.p][0]=='i' and s.T[s.p+1][1]=='=': s.p+=2; s.exp()
            else: s.exp()
            if not(s.is_(',') or s.is_(';')) and s.v()!='}': s.bad('expected }')
    def exp(s):
        while s.v() in('not','-','#') and s.T[s.p][0]!='s': s.p+=1
        k,v,_=s.T[s.p]
        if k in'sn' or v in('nil','true','false','...'): s.p+=1
        elif v=='{': s.table()
        elif v=='function': s.p+=1; s.body()
        else: s.suf()
        if s.T[s.p][0]!='s' and s.v() in('+','-','*','/','^','%','..','==','~=','<','>','<=','>=','and','or'): s.p+=1; s.exp()
t=open(sys.argv[1],encoding='utf8').read()
parts=re.split(r'(?m)^(?=function )',t); n=0
for q in parts:
    try: P(q).block('<eof>')
    except SyntaxError as x: 
        m=re.match(r'line (\d+)(.*)',str(x)); a=n+int(m[1]); print('line',a,m[2],'|',t.split('\n')[a-1].strip()[:140])
    n+=q.count('\n')
