# gen_programs.py - prints a random, well-typed Mini-Lang program.
#   usage: python3 tests/fuzz/gen_programs.py <seed>
# Used by scripts/fuzz.sh to check that mlc and mlrun never crash.
import random,sys
random.seed(int(sys.argv[1]))
vars_i=['a','b','c']; vars_b=['p','q']
def ie(d):
    if d<=0 or random.random()<0.3: return random.choice(vars_i+[str(random.randint(0,20))])
    op=random.choice(['+','-','*','/','%'])
    return f"({ie(d-1)} {op} {ie(d-1)})" if random.random()<.8 else f"-{ie(d-1)}"
def be(d):
    if d<=0 or random.random()<0.3: return random.choice(vars_b+['true','false'])
    r=random.random()
    if r<.4: return f"({ie(d-1)} {random.choice(['<','<=','>','>=','==','!='])} {ie(d-1)})"
    if r<.8: return f"({be(d-1)} {random.choice(['&&','||'])} {be(d-1)})"
    return f"!{be(d-1)}"
def st(d):
    r=random.random()
    if d<=0 or r<.4: return f"{random.choice(vars_i)} = {ie(3)};" if random.random()<.6 else f"print({random.choice([ie(2),be(2)])});"
    if r<.7: return f"if ({be(2)}) {{ {st(d-1)} {st(d-1)} }} else {{ {st(d-1)} }}"
    return f"{{ int a = {ie(1)}; {st(d-1)} {st(d-1)} }}"
print("int a = 1; int b = 2; int c = 3; bool p = true; bool q = false;")
for _ in range(8): print(st(3))
