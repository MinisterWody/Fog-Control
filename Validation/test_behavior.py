import math, random

def clamp(v,lo,hi): return max(lo,min(hi,v))
def blend(cfg,inf): return 1+(cfg-1)*inf
def power_mul(b):
    x=clamp(b,-100,100)/100
    return 1+3*x if x>=0 else 1/(1-3*x)

def old_distance(n,f,start,length,inf):
    span=f-n
    if not math.isfinite(span) or span<=0: return n,f
    nn=n+start*inf
    ns=span*blend(length,inf)
    ff=nn+ns
    if all(map(math.isfinite,(nn,ns,ff))) and ns>0.001 and ns<=5_000_000 and -5_000_000<=nn<=5_000_000 and -5_000_000<=ff<=5_000_000:
        return nn,ff
    return n,f

def new_distance(n,f,start,end,length,inf):
    span=f-n
    if not math.isfinite(span) or span<=0: return n,f
    nn=n+start*inf
    ns=span*blend(length,inf)
    ff=nn+ns+end*inf
    fs=ff-nn
    if all(map(math.isfinite,(nn,ns,ff,fs))) and fs>0.001 and fs<=5_000_000 and -5_000_000<=nn<=5_000_000 and -5_000_000<=ff<=5_000_000:
        return nn,ff
    return n,f

assert power_mul(-100)==0.25
assert power_mul(0)==1.0
assert power_mul(100)==4.0
for _ in range(10000):
    n=random.uniform(-10000,50000); span=random.uniform(10,500000); f=n+span
    s=random.uniform(-5000,5000); m=random.uniform(.1,4); inf=random.random()
    assert old_distance(n,f,s,m,inf)==new_distance(n,f,s,0.0,m,inf)
# Compatibility example: Fog End neutral leaves the established relative-distance output untouched.
n,f=new_distance(10000,50000,1000,0,0.25,1.0)
assert (n,f)==(11000,21000)
# Fog End is applied after relative Fog Distance and blends with influence.
n,f=new_distance(10000,50000,1000,2000,0.25,1.0)
assert (n,f)==(11000,23000)
n,f=new_distance(10000,50000,1000,2000,0.25,0.5)
# span multiplier at 0.5 influence = 0.625; +500 start and +1000 end
assert (n,f)==(10500,36500)
print('PASS: Fog End is post-distance additive and neutral=0 exactly preserves established relative Fog Distance behavior')
