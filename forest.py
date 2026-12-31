import time,pathlib as P,subprocess as sp,sys,statistics as st,json
name,pid=sys.argv[1:3]
d=P.Path(name);d.mkdir()
files=[P.Path('user/Logs/'+k+'_times.txt') for k in ('render','vblank')]
def snap(n):sp.run(['xwd','-silent','-root','-out',str(d/(n+'.xwd'))],check=True)
def key(*k):sp.run(['xdotool',*k],check=True)
def gpu():
 r={};seen=set()
 for f in P.Path('/proc/'+pid+'/fdinfo').glob('*'):
  try:
   lines=f.read_text().splitlines()
   client=next((line for line in lines if line.startswith('drm-client-id:')),None)
   if client is None or client in seen:continue
   seen.add(client)
   for line in lines:
    if line.startswith(('drm-engine-','drm-cycles-')):
     k,v=line.split(':');r[k]=r.get(k,0)+int(v.split()[0])
  except OSError:pass
 return r
snap('start')
pos=[p.stat().st_size for p in files]
t0=time.monotonic();g0=gpu();samples=[]
pidpath=P.Path('/proc/'+pid)
v=files[1].open('rb');v.seek(pos[1])
count=0; actions=[(0,'keydown','Up'),(95,'keydown','l'),(121,'keyup','l'),(225,'keydown','j'),(273,'keyup','j'),(370,'keydown','l'),(402,'keyup','l'),(490,'keydown','Right'),(548,'keyup','Right')]
sample=0
tasks={p.parent:p.read_text().strip() for p in (pidpath/'task').glob('*/comm')}
def mark():
 a=gpu()
 for p,name in tasks.items():
  if (p/'schedstat').exists():
   x=int((p/'schedstat').read_text().split()[0])
   a[name]=a.get(name,0)+x
 return [count,time.monotonic(),a]
marks=[mark()]
try:
 while count<600:
  if not pidpath.exists() or time.monotonic()-t0>110:raise RuntimeError('stopped after %d vblanks'%count)
  while actions and count>=actions[0][0]:
   _,a,k=actions.pop(0);key(a,k)
  if count>=50*len(marks):marks.append(mark())
  if time.monotonic()-t0>=sample:
   temp=max(int(p.read_text()) for p in P.Path('/sys/class/thermal').glob('thermal_zone*/temp'))
   samples.append([temp,int(next(P.Path('/sys/class/devfreq').glob('*gpu/cur_freq')).read_text())])
   if temp>83000:raise ValueError('thermal stop')
   sample+=1
  time.sleep(.008);count+=v.read().count(b'\n')
finally:
 key('keyup','Up','Right','l','j')
elapsed=time.monotonic()-t0
marks.append(mark())
(d/'marks.json').write_text(json.dumps(marks))
g=gpu()
for k in g:g[k]-=g0.get(k,0)
data={'seconds':elapsed,'gpu':g,'peak':max(s[0] for s in samples),'MHz':st.mean(s[1] for s in samples)/1e6}
for p,o in zip(files,pos):
 with p.open('rb') as f:
  f.seek(o);b=f.read()
 (d/p.name).write_bytes(b)
 v=list(map(float,b.splitlines()));data[p.stem]=[len(v),round(len(v)/elapsed,3),round(st.median(v),2),round(sorted(v)[int(.95*len(v))],2)]
print(data);(d/'result.json').write_text(json.dumps(data))
snap('end')
