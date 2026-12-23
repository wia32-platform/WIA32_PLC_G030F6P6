import re,subprocess,sys
img=sys.argv[1]; det=sys.argv[2]; Ks=[int(x) for x in sys.argv[3].split(',')]; sim=sys.argv[4] if len(sys.argv)>4 else '12000'
d=open(img+'_dump.txt',encoding='utf-8',errors='ignore').read()
sym={m.group(2).strip():int(m.group(1),16) for m in re.finditer(r'0x([0-9A-F]{8}) \| (\S+)\s+\|',d)}
b=lambda n:sym[n]
v={'pass':b('diag.Pass'),'viol':b('diag.PrioViol'),'code':b('diag.Code'),'chunk':b('chunk'),'w3':b('thread.work[3]'),'w4':b('thread.work[4]')}
for i in (0,1,2,5): v[f'lat{i}']=b('thread.latmax[1]')+4*(i-1)
for i in (1,2):
    v[f'st{i}']=b('thread.starts[1]')+4*(i-1); v[f'resp{i}']=b('thread.respmax[1]')+4*(i-1); v[f'miss{i}']=b('thread.miss[1]')+4*(i-1); v[f'ovr{i}']=b('thread.over[1]')+4*(i-1)
env=','.join(f'{k}={a}' for k,a in v.items())
print(f"{'K':>5} {'ok':>2} {'code':>4} {'viol':>4} {'chunk':>5} | H: n lat resp miss ovr | M: n lat resp miss ovr | IO lat | L1/L2")
for K in Ks:
    r=subprocess.run([det,img,str(K),sim],env={'DUMP':env},capture_output=True,text=True)
    m={k:int(x) for k,x in re.findall(r'(\w+)=(\d+)',r.stderr.strip().split('\n')[-1])}
    ratio=max(m['w3'],m['w4'])/max(1,min(m['w3'],m['w4']))
    print(f"{K:>5} {m['pass']:>2} {m['code']:>4} {m['viol']:>4} {m['chunk']:>5} | {m['st1']:>5} {m['lat1']:>3} {m['resp1']:>4} {m['miss1']:>3} {m['ovr1']:>3} | {m['st2']:>4} {m['lat2']:>3} {m['resp2']:>4} {m['miss2']:>3} {m['ovr2']:>3} | {m['lat0']:>3} | x{ratio:.2f}")
