"""Audit paired runs before generating a standalone comparison."""
import csv
from collections import defaultdict
from statistics import mean, stdev
from pathlib import Path

policies = ["RR", "MaxRate", "QueueAware", "PF"]
scenarios = ["light", "busy", "burst", "outage"]
groups = defaultdict(dict)
with open("runs.csv") as f:
    for r in csv.DictReader(f):
        key = r["scenario"], r["policy"]
        seed = int(r["seed"])
        assert seed not in groups[key]
        x = {k: float(v) for k, v in r.items() if k not in ("scenario", "policy")}
        assert x["offered"] == sum(x[k] for k in ("served", "expired", "overflow", "pending"))
        assert 0 < x["jain"] <= 1 and 1 <= x["p95_ms"] <= 50
        x["drop"] = (x["expired"] + x["overflow"]) / x["offered"]
        groups[key][seed] = x
assert len(groups) == 16
details = defaultdict(list)
with open("users.csv") as f:
    for r in csv.DictReader(f):
        details[r["scenario"], r["policy"], int(r["seed"])].append(r)
assert len(details) == 160
blocks = []
for scene in scenarios:
    for seed in range(1, 11):
        assert len({groups[scene, p][seed]["offered"] for p in policies}) == 1
        for p in policies:
            rows = details[scene, p, seed]
            assert len(rows) == 8 and {int(r["user"]) for r in rows} == set(range(8))
            for field in ("offered", "served", "pending", "expired", "overflow"):
                assert sum(int(r[field]) for r in rows) == groups[scene, p][seed][field]
    table = []
    for p in policies:
        assert len(groups[scene, p]) == 10
        runs = list(groups[scene, p].values())
        speed, fair, delay, drop = [mean(r[k] for r in runs) for k in ("mbps", "jain", "p95_ms", "drop")]
        sd = stdev(r["mbps"] for r in runs)
        print(scene, p, f"{speed:.3f} ± {sd:.3f} Mbps | {fair:.4f} | {delay:.1f} ms | {drop:.2%}")
        table.append(f"""<tr><th>{p}</th><td><meter value="{speed}" min="0" max="24"></meter> {speed:.2f} ± {sd:.2f}</td>
        <td>{fair:.3f}</td><td>{delay:.1f}</td><td>{drop:.2%}</td></tr>""")
    diff = [groups[scene,"QueueAware"][i]["mbps"] - groups[scene,"MaxRate"][i]["mbps"] for i in range(1,11)]
    blocks.append(f"""<details {'open' if scene == 'busy' else ''}><summary>{scene.title()} · QueueAware vs MaxRate {mean(diff):+.2f} Mbps</summary>
    <table><tr><th>Policy</th><th>Mbps ± SD</th><th>Jain</th><th>p95 ms</th><th>Dropped</th></tr>{''.join(table)}</table>
    <p>Paired throughput difference across seeds: {min(diff):+.2f} to {max(diff):+.2f} Mbps.</p></details>""")
Path("index.html").write_text("""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Radio scheduler | Policy comparison</title><style>
body{max-width:980px;margin:5% auto;padding:0 4%;font:16px/1.6 system-ui;color:#162540;background:#f4f3ee}
h1{font-size:clamp(34px,5vw,58px);letter-spacing:-.05em;line-height:1.04;margin:16px 0}
summary{cursor:pointer;font-weight:650}details{background:white;border-radius:12px;padding:20px;margin:12px 0;overflow:auto}
p{color:#485973}table{width:100%;margin:16px 0;text-align:right;font-variant-numeric:tabular-nums}
th:first-child{text-align:left}th,td{padding:9px;white-space:nowrap;border-bottom:1px solid #e6e9ec}
meter{width:110px;accent-color:#11635b}small{color:#167066;font-weight:bold;letter-spacing:.1em}</style>
<small>RADIO LAB / SIMULATED TRAFFIC</small><h1>Who gets the next slot?</h1>
<p>4 policies · 4 scenarios · 10 paired seeds · 1,600,000 simulated slots</p>""" +
"".join(blocks) + """<p>RR rotates users. MaxRate selects peak channel capacity. QueueAware caps capacity by backlog. PF divides capacity by recent throughput.</p>
<p>Jain approaches 1 for equal throughput. Delay only covers served packets. Dropped includes expired and overflow packets, excluding pending packets. All values are averages over seeds. Synthetic model, not measured 5G performance.</p></html>""", encoding="utf-8")
