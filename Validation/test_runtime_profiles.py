import zipfile,struct,pathlib
root=pathlib.Path(__file__).resolve().parents[1]
corpus=pathlib.Path('/mnt/data/Fallout exe+bin.zip')
if not corpus.exists():
    print('SKIP: external exe+bin corpus not present')
    raise SystemExit(0)
z=zipfile.ZipFile(corpus)
profiles={
'OG 1.10.163.0':(153929,412034,1037177,1447162,1244028),
'NG 1.10.980.0':(2208850,2690919,2208849,2208855,2208859),
'NG 1.10.984.0':(2208850,2690919,2208849,2208855,2208859),
'AE 1.11.137.0':(2208850,4798212,2208849,2208855,2208859),
'AE 1.11.191.0':(2208850,4798212,2208849,2208855,2208859),
'AE 1.11.221.0':(2208850,4798212,2208849,2208855,2208859),
'AE 1.11.240.0':(2208850,4798212,2208849,2208855,2208859),
}
def amap(data):
    n=struct.unpack_from('<Q',data,0)[0]; out={}; o=8
    for _ in range(n):
        i,r=struct.unpack_from('<QQ',data,o); o+=16; out[i]=r
    return out
def pe(exe):
    po=struct.unpack_from('<I',exe,0x3c)[0]; coff=po+4; ns=struct.unpack_from('<H',exe,coff+2)[0]; os=struct.unpack_from('<H',exe,coff+16)[0]; opt=coff+20; sec=opt+os
    ss=[]
    for i in range(ns):
        q=sec+i*40; vs,va,rs,rp=struct.unpack_from('<IIII',exe,q+8); ss.append((va,vs,rp,rs))
    return opt,ss
def off(exe,rva):
    opt,ss=pe(exe)
    for va,vs,rp,rs in ss:
        if va<=rva<va+max(vs,rs): return rp+rva-va
    raise AssertionError(hex(rva))
def unwind(exe,rva):
    opt,ss=pe(exe); dd=opt+112; er,es=struct.unpack_from('<II',exe,dd+24); eo=off(exe,er); n=es//12
    lo,hi=0,n
    while lo<hi:
        m=(lo+hi)//2; b=struct.unpack_from('<I',exe,eo+m*12)[0]
        if b<rva: lo=m+1
        else: hi=m
    b,e,u=struct.unpack_from('<III',exe,eo+lo*12); assert b==rva
    return exe[off(exe,u):off(exe,u)+8]
expected=b'\x01\x06\x02\x00\x06\xd2\x02\x30'
for folder,ids in profiles.items():
    bn=next(n for n in z.namelist() if folder in n and n.endswith('.bin'))
    en=next(n for n in z.namelist() if folder in n and n.endswith('Fallout4.exe'))
    m=amap(z.read(bn)); vals=[m[i] for i in ids]
    assert vals[2] < vals[0] < vals[3] < vals[4], (folder,vals)
    assert unwind(z.read(en),vals[0])==expected,folder
print('PASS: OG/NG/AE semantic IDs, ordering and shared unwind header match all seven supplied corpus builds')
