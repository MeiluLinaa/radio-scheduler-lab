import csv,json,statistics as st
from pathlib import Path
from collections import defaultdict

groups=defaultdict(list)
volumes=defaultdict(set)
for row in csv.DictReader(open("city.csv")):
    p=row.pop("policy")
    r={k:float(v) for k,v in row.items()}
    assert r['offered']==r['sent']+r['expired']+r['pending']
    volumes[r["seed"]].add(r["offered"])
    groups[p,int(r["hold"])].append(r)
assert len(groups)==6 and len(volumes)==10 and all(len(x)==1 for x in volumes.values())
table=""
for (p,h),rows in groups.items():
    assert len(rows)==10
    avg=lambda k:st.mean(x[k] for x in rows)
    table+=f'<tr><td>{p}</td><td>{"3 dB / 300 ms" if h==3 else "Immediate"}</td><td>{avg("handovers"):.0f}</td><td>{avg("pingpong"):.1f}</td><td>{avg("urgent_miss"):.2%}</td><td>{avg("sent")*4000/180e6:.3f}</td><td>{avg("jain"):.4f}</td><td>{avg("utilization"):.1%}</td></tr>'
    print(p,h,avg('handovers'),avg('urgent_miss'),avg('sent')*4000/180e6)
def series(p,h,k):
    return [x[k] for x in sorted(groups[p,h],key=lambda x:x["seed"])]
delta=[100*(a-b) for a,b in zip(series("PF",3,"urgent_miss"),series("QoS",3,"urgent_miss"))]
ci=2.262*st.stdev(delta)/10**.5
frames=[[] for i in range(180)]
for row in csv.reader(open("trace.csv")):
    frames[int(row[0])].append([round(float(v),2) for v in row[1:]])
assert all(len(frame)==48 for frame in frames)
Path("index.html").write_text(Path("map.template").read_text().replace("@ROADS@",Path("roads.json").read_text()).replace("@FRAMES@",json.dumps(frames,separators=(',',':'))).replace("@TABLE@",table).replace("@DELTA@",f"{st.mean(delta):.2f} pp (paired 95% t interval ± {ci:.2f} pp)"))
print(st.mean(delta),ci)
