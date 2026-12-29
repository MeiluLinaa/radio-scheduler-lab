"""Derive local road polylines and representative paths from an OSM XML extract."""
import heapq
import json
import math
import sys
import xml.etree.ElementTree as ET
from collections import defaultdict
from pathlib import Path

URL = "https://api.openstreetmap.org/api/0.6/map?bbox=18.055,59.33,18.066,59.338"
root = ET.parse(sys.argv[1]).getroot()
points = {n.get("id"): (round((float(n.get("lon"))-18.055)*56830,2),
                       round((59.338-float(n.get("lat")))*111200,2)) for n in root.findall("node")}
graphs = [defaultdict(dict),defaultdict(dict)]
lines = []
drive = set("primary secondary tertiary residential unclassified living_street service primary_link secondary_link tertiary_link".split())
walk = set("footway pedestrian steps path living_street residential".split())
for way in root.findall("way"):
    tags = {t.get("k"):t.get("v") for t in way.findall("tag")}
    kind = tags.get("highway")
    if kind not in drive | walk or tags.get("access") in ("private","no") or tags.get("area")=="yes":
        continue
    ids = [n.get("ref") for n in way.findall("nd")]
    for a,b in zip(ids,ids[1:]):
        if a not in points or b not in points: continue
        pa,pb = points[a],points[b]
        if not all(0<=x<=626 and 0<=y<=890 for x,y in [pa,pb]): continue
        length=math.dist(pa,pb)
        if length<.01: continue
        lines.append([*pa,*pb,int(kind in drive)])
        for graph,allowed in zip(graphs,[drive,walk]):
            if kind in allowed:
                graph[a][b]=graph[b][a]=length

def distances(g,source):
    q=[(0,source)]
    d={source:0}
    prev={}
    while q:
        cost,a=heapq.heappop(q)
        if cost>d[a]: continue
        for b,w in g[a].items():
            if cost+w<d.get(b,math.inf):
                d[b]=cost+w
                prev[b]=a
                heapq.heappush(q,(d[b],b))
    return d,prev

paths=[]
for g in graphs:
    unseen=set(g)
    components=[]
    while unseen:
        nodes=set(distances(g,min(unseen))[0])
        unseen-=nodes
        components.append(nodes)
    comp=max(components,key=len)
    for i in range(8):
        def nearest(angle):
            target=(313+390*math.cos(angle),445+540*math.sin(angle))
            return min(comp,key=lambda n:(math.dist(points[n],target),n))
        a=nearest(i*math.pi/8)
        b=nearest(i*math.pi/8+math.pi)
        d,prev=distances(g,a)
        route=[b]
        while route[-1]!=a: route.append(prev[route[-1]])
        paths.append([points[n] for n in reversed(route)])
        print(len(comp),round(d[b]))
Path("roads.json").write_text(json.dumps(lines,separators=(',',':')))
with open("paths.txt","w") as f:
    for path in paths:
        print(len(path),*(z for xy in path for z in xy),file=f)
print(len(lines))
