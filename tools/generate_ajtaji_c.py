"""Experimental GNU C backend for ajtaji's semantic generator.

No PureMetal runtime is required. Upstream semantics remain vendored unchanged;
this adapter translates only the generated structured subset, failing closed
on unsupported expressions/statements. Initial build excludes Thumb fast paths.
"""
from pathlib import Path
import ast,re,sys,argparse
r=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(r/'third_party/ajtaji68k/tools'))
import gen_m68k as g
p=argparse.ArgumentParser();p.add_argument('--arm',action='store_true');a=p.parse_args()
original_bind=g.m68k_ops.bind
def bind(module):
    if a.arm:module.IW=32
    original_bind(module)
g.m68k_ops.bind=bind
source=g.generate('desktop')
source=re.sub(r'\$FFFFFF(?![0-9A-F])','$FFFFF',source).replace('$FFF000','$FF000')
source=source.replace('>> 12) & $FFF','>> 12) & $FF')
source=source.replace('#M68K_PAGES = 4096','#M68K_PAGES = 256')
arrays={};globals_={};prototypes=[];out=[];state_fields=[]
types={'i':'intptr_t','l':'int32_t','q':'int64_t','u':'uint16_t','a':'uint8_t','Label':'void *'}
def decls(s,scope):
    return [f'{scope}{types[t]} {n}=0;' for n,t in re.findall(r'(\w+)\.(\w+)',s)]
def normalize(s):
    s=re.sub(r'\$([0-9A-Fa-f]+)',r'0x\1',s)
    s=re.sub(r'#(\w+)',r'\1',s)
    s=re.sub(r'@(\w+)\(([^()]*)\)',r'Address(\1(\2))',s)
    s=s.replace('<>','!=').replace('!','^') # restore inequality below
    s=s.replace('^=','!=')
    s=re.sub(r'(?<![<>=!])=(?!=)','==',s)
    for x,y in [('And','and'),('Or','or'),('Not','not')]:s=re.sub(r'\b'+x+r'\b',y,s)
    return s.strip()
binary={ast.Add:'+',ast.Sub:'-',ast.Mult:'*',ast.Div:'/',ast.Mod:'%',ast.LShift:'<<',ast.RShift:'>>',ast.BitAnd:'&',ast.BitOr:'|',ast.BitXor:'^'}
compare={ast.Eq:'==',ast.NotEq:'!=',ast.Lt:'<',ast.LtE:'<=',ast.Gt:'>',ast.GtE:'>='}
def emit(n):
    if isinstance(n,ast.Constant):
        if n.value==4294967295:return 'UINT32_C(4294967295)'
        return '((intptr_t)UINT64_C('+str(n.value)+'))' if n.value>=2147483648 else str(n.value)
    if isinstance(n,ast.Name):return n.id
    if isinstance(n,ast.BinOp):
        if isinstance(n.op,ast.LShift):return '((intptr_t)((uintptr_t)'+emit(n.left)+'<<'+emit(n.right)+'))'
        if isinstance(n.op,ast.RShift):return '((intptr_t)'+emit(n.left)+'>>'+emit(n.right)+')'
        return '('+emit(n.left)+binary[type(n.op)]+emit(n.right)+')'
    if isinstance(n,ast.UnaryOp):return '('+{ast.USub:'-',ast.UAdd:'+',ast.Invert:'~',ast.Not:'!'}[type(n.op)]+emit(n.operand)+')'
    if isinstance(n,ast.BoolOp):return '('+('&&' if isinstance(n.op,ast.And) else '||').join(emit(x) for x in n.values)+')'
    if isinstance(n,ast.Compare):
        assert len(n.ops)==1
        return '('+emit(n.left)+compare[type(n.ops[0])]+emit(n.comparators[0])+')'
    if isinstance(n,ast.Call):
        name=n.func.id;args=[emit(x) for x in n.args]
        if name in arrays:return name+'['+args[0]+']'
        if name=='Address':return '((intptr_t)&'+args[0]+')'
        return name+'('+','.join(args)+')'
    raise ValueError(ast.dump(n))
def expr(s):return emit(ast.parse(normalize(s),mode='eval').body)
for line in source.splitlines():
    s=line.split(';',1)[0].strip() if not line.lstrip().startswith('!') else line.strip()
    if not s or s=='EnableExplicit':continue
    if s.startswith('Declare'):continue
    if s.startswith('#'):
        n,v=s[1:].split('=',1);out.append('#define '+n.strip()+' '+expr(v));continue
    if s.startswith('Global Dim '):
        n,t,size=re.fullmatch(r'Global Dim (\w+)\.(\w+)\((.*)\)',s).groups();arrays[n]=t
        if n=='Reg':out.append('#define Reg ((int32_t*)active->d_regs)')
        else:
            count=257 if n in ('PageR','PageW','PageK') else int(size)+1
            state_fields.append(f'{types[t]} {n}[{count}];')
            out.append(f'#define {n} (active->core.{n})')
        continue
    if s.startswith('Global '):
        for n,t in re.findall(r'(\w+)\.(\w+)',s):
            state_fields.append(f'{types[t]} {n};')
            out.append(f'#define {n} (active->core.{n})')
        continue
    if re.match(r'^Procedure(?:RAM)?[ .]',s):
        m=re.fullmatch(r'Procedure(?:RAM)?(?:\.(\w+))? (\w+)\((.*)\)',s)
        if not m:raise ValueError(s)
        ret,name,args=m.groups();ret=types[ret] if ret else 'void'
        args=','.join(types[t]+' '+n for n,t in re.findall(r'(\w+)\.(\w+)',args)) or 'void'
        signature=f'static {ret} {name}({args})';prototypes.append(signature+';')
        out.append(signature+' {');continue
    if s=='EndProcedure':out.append('}');continue
    if s.startswith('Protected '):out.extend(decls(s,''));continue
    if s.startswith('!'):
        x=s[1:].strip().replace('g_pip','PIP').replace('v_op','op')
        if x.startswith('goto *m68k_dsp'):
            x='if(AjInstructionCount>=AjInstructionLimit) goto ll_m68krun_done; AjInstructionCount++; '+x
        if 'static void *m68k_' in x and '[' in x:x=x.replace('static void *','static void *const ')
        if x=='static void *m68k_earet;':x='void *m68k_earet;'
        out.append(x);continue
    if re.fullmatch(r'\w+:',s):out.append('ll_m68krun_'+s[:-1].lower()+':;');continue
    if s.startswith('Goto '):out.append('goto ll_m68krun_'+s[5:].lower()+';');continue
    if s.startswith('If '):out.append('if('+expr(s[3:])+'){');continue
    if s.startswith('ElseIf '):out.append('}else if('+expr(s[7:])+'){');continue
    if s=='Else':out.append('}else{');continue
    if s=='EndIf':out.append('}');continue
    if s.startswith('While '):out.append('while('+expr(s[6:])+'){');continue
    if s=='Wend':out.append('}');continue
    if s.startswith('For '):
        n,start,end,step=re.fullmatch(r'For (\w+) = (.*?) To (.*?)(?: Step (.*))?',s).groups();step=step or '1'
        out.append(f'for({n}={expr(start)};{n}{">=" if step.startswith("-") else "<="}{expr(end)};{n}+={expr(step)})'+'{');continue
    if s=='Next':out.append('}');continue
    if s.startswith('ProcedureReturn'):
        v=s[len('ProcedureReturn'):].strip();out.append('return'+(' '+expr(v) if v else '')+';');continue
    if s=='Break':out.append('break;');continue
    m=re.match(r'^(\w+(?:\(.*?\))?) = (.*)$',s)
    if m:out.append(expr(m[1])+'='+expr(m[2])+';');continue
    if re.match(r'^\w+\(.*\)$',s):out.append(expr(s)+';');continue
    raise ValueError('Unsupported statement: '+s)
head='''/* Generated from ajtaji's MIT core; see third_party/ajtaji68k/LICENSE. */
#include "ajtaji_compat.h"
static M68kCpu *active;
#define AjInstructionCount (active->core.AjInstructionCount)
#define AjInstructionLimit (active->core.AjInstructionLimit)
#ifdef QL_68008_BUS
static inline __attribute__((always_inline)) intptr_t AjPeekA(uintptr_t);
static inline __attribute__((always_inline)) void AjPokeA(uintptr_t,uint8_t);
#define PeekA(a) AjPeekA((uintptr_t)(a))
#define PeekB(a) ((intptr_t)(int8_t)AjPeekA((uintptr_t)(a)))
#define PokeA(a,v) AjPokeA((uintptr_t)(a),(uint8_t)(v))
#else
#define PeekA(a) ((intptr_t)*(uint8_t*)(uintptr_t)(a))
#define PeekB(a) ((intptr_t)*(int8_t*)(uintptr_t)(a))
#define PokeA(a,v) (*(uint8_t*)(uintptr_t)(a)=(uint8_t)(v))
#endif
#ifdef QL_68008_BUS
static uintptr_t AjRomBase,AjRamBase;
static inline __attribute__((always_inline)) intptr_t AjPeekU(uintptr_t);
static inline __attribute__((always_inline)) void AjPokeU(uintptr_t,uint16_t);
#define PeekU(a) AjPeekU((uintptr_t)(a))
#else
#define PeekU(a) ((intptr_t)*(uint16_t*)(uintptr_t)(a))
#endif
#define PeekW(a) ((intptr_t)(int16_t)PeekU(a))
#ifdef QL_68008_BUS
#define PokeU(a,v) AjPokeU((uintptr_t)(a),(uint16_t)(v))
#else
#define PokeU(a,v) (*(uint16_t*)(uintptr_t)(a)=(uint16_t)(v))
#endif
#define Bool(a) (!!(a))
#define Abs(a) ((a)<0?-(a):(a))
static intptr_t M68kHookRd8(intptr_t a);
static intptr_t M68kHookRd16(intptr_t a);
static void M68kHookWr8(intptr_t a,intptr_t v);
static void M68kHookWr16(intptr_t a,intptr_t v);
static void M68kResetHook(void);
'''
# Prototypes must precede bodies but follow declarations/macros (types only).
text=head+'\n'.join(prototypes)+'\n'+'\n'.join(out)+'\n#include "ajtaji_bridge.inc"\n'
(r/'build/ajtaji_state.h').write_text('#pragma once\n#include <stdint.h>\ntypedef struct {\n'+'\n'.join(state_fields)+'\nuint32_t AjInstructionCount,AjInstructionLimit;\n} AjState;\n')
path=r/('build/ajtaji-core-arm.c' if a.arm else 'build/ajtaji-core-native.c');path.write_text(text)
print(path.name,len(text),'bytes')
