"""Compare sliced G-code files: Cura's time, filament, retractions, peak melt rate per feature.

Usage: python3 tools/cura_slice/compare.py A.gcode B.gcode ...
Peak mm^3/s is the most plastic per second any move of that feature asks the hotend to melt.
"""
import sys,re,math,collections
A=math.pi*0.875**2
def stats(G):
    e=0;f=1500;x=y=0;ty=None;ret=0;last_t=0;fil=0;q=collections.defaultdict(float);qd=collections.Counter()
    for line in open(G):
        if line.startswith(';TYPE:'): ty=line[6:].strip(); continue
        if line.startswith(';TIME_ELAPSED:'): last_t=float(line[14:]); continue
        if line.startswith('G91'): break
        if line.startswith('G92'): e=0; continue
        if line[:2] not in('G0','G1'): continue
        d={k:float(v) for k,v in re.findall(r'([XYZEF])([-\d.]+)',line.split(';')[0])}
        if 'F' in d: f=d['F']
        nx,ny=d.get('X',x),d.get('Y',y); dist=math.hypot(nx-x,ny-y); x,y=nx,ny
        if 'E' in d:
            de=d['E']-e; e=d['E']
            if de<-0.5: ret+=1; fil+=de
            elif de>0:
                fil+=de
                if dist>0.5:
                    Q=de*A/(dist/(f/60)); q[ty]=max(q[ty],Q); qd[(ty,round(Q))]+=dist
    return last_t,fil,ret,q,qd
rows=[]
for G in sys.argv[1:]:
    t,fil,ret,q,qd=stats(G)
    print(f"{G.split('/')[-1]:28s} time {int(t//3600)}h{int(t%3600//60):02d}  filament {fil/1000:5.2f} m  retractions {ret:5d}")
    print("   peak mm3/s by feature:", {k:round(v,1) for k,v in sorted(q.items(), key=lambda kv:-kv[1]) if k})
