from pathlib import Path
import json, sys, math
d = Path(sys.argv[1])
data = json.loads((d/'result.json').read_text())
passed = True
for name in ('render', 'vblank'):
    values = list(map(float, (d/(name+'_times.txt')).read_text().split()))
    if len(values)<600 or any(not math.isfinite(x) or x<=0 for x in values):
        raise ValueError(name)
    blocks = [100000/sum(values[i:i+50]) for i in range(0,600,50)]
    print(name, len(values), round(2*len(values)/data['seconds'],2), [round(b,2) for b in blocks])
    passed &= min(blocks)>=60
print('peak C',data['peak']/1000,'timing gate',passed)
sys.exit(0 if passed else 2)
