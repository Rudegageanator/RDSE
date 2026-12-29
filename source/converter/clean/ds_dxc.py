import ctypes as C,os,sys,uuid
from ctypes import wintypes as W
_L={}
def folder():
    H=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')
    for d in (os.path.dirname(sys.executable),H+'/native',H+'/..','C:/Program Files (x86)/Windows Kits/10/Redist/D3D/x64'):
        if os.path.exists(d+'/dxcompiler.dll') and os.path.exists(d+'/dxil.dll'): return d.replace('\\','/')
    raise FileNotFoundError('dxcompiler.dll, dxil.dll')
def _g(s): return (C.c_ubyte*16)(*uuid.UUID(s).bytes_le)
def _call(o,i,*a,types=()):
    v=C.cast(o,C.POINTER(C.c_void_p))[0]; f=C.cast(v+8*i,C.POINTER(C.c_void_p))[0]; return C.WINFUNCTYPE(C.c_long,C.c_void_p,*types)(f)(o,*a)
def _new(dll,cls,iid):
    if dll not in _L:
        d=folder(); os.add_dll_directory(d); _L[dll]=C.WinDLL(d+'/'+dll)
    o=C.c_void_p(); r=_L[dll].DxcCreateInstance(_g(cls),_g(iid),C.byref(o))
    if r: raise OSError('%s: %08x'%(dll,r&0xffffffff))
    return o
def _tools():
    if 'T' not in _L: _L['T']=dict(lib=_new('dxcompiler.dll','6245d6af-66e0-48fd-80b4-4d271796748c','e5204dc7-d18c-4c3c-bdfb-851673980fe7'),comp=_new('dxcompiler.dll','73e22d93-e6ce-47f3-b5bf-f0664f39c1b0','8c210bf3-011f-4422-8d70-6f9acb8db617'),
        asm=_new('dxcompiler.dll','d728db68-f903-4f80-94cd-dccf76ec7151','091f7a26-1c1f-4948-904b-e6e3a8a771d5'),val=_new('dxil.dll','8ca3e215-f728-4cf3-8cdd-88af917587a1','a6e82bd2-1fd7-4826-9811-2857e797f49a'))
    return _L['T']
def _free(o): 
    if o: _call(o,2)
def _blob(b,cp=0): o=C.c_void_p(); r=_call(_tools()['lib'],7,b,len(b),cp,C.byref(o),types=(C.c_char_p,C.c_uint32,C.c_uint32,C.c_void_p)); assert not r,hex(r); return o
def _bytes(o):
    v=C.cast(o,C.POINTER(C.c_void_p))[0]; t=C.cast(v,C.POINTER(C.c_void_p)); return C.string_at(C.WINFUNCTYPE(C.c_void_p,C.c_void_p)(t[3])(o),C.WINFUNCTYPE(C.c_size_t,C.c_void_p)(t[4])(o))
def _done(r):
    s=C.c_long(); _call(r,3,C.byref(s),types=(C.c_void_p,)); o=C.c_void_p(); _call(r,4 if s.value==0 else 5,C.byref(o),types=(C.c_void_p,)); b=_bytes(o) if o else b''; _free(o); _free(r); return (b,None) if s.value==0 else (None,b.decode('utf8','replace').strip('\0') or hex(s.value&0xffffffff))
def text(code):
    b=_blob(code); o=C.c_void_p(); r=_call(_tools()['comp'],5,b,C.byref(o),types=(C.c_void_p,C.c_void_p)); _free(b)
    if r: raise ValueError('not readable: %08x'%(r&0xffffffff))
    t=_bytes(o).decode('utf8','replace').rstrip('\0'); _free(o); return t
def code(t):
    b=_blob(t.encode(),65001); o=C.c_void_p(); r=_call(_tools()['asm'],3,b,C.byref(o),types=(C.c_void_p,C.c_void_p)); _free(b)
    if r: return None,'assembler %08x'%(r&0xffffffff)
    c,e=_done(o)
    if e: return None,e
    b=_blob(c); o=C.c_void_p(); r=_call(_tools()['val'],3,b,1,C.byref(o),types=(C.c_void_p,C.c_uint32,C.c_void_p))
    if r: _free(b); return None,'validator %08x'%(r&0xffffffff)
    c,e=_done(o); s=_bytes(b); _free(b); return (s,None) if not e else (None,e)
def version(): return folder()
