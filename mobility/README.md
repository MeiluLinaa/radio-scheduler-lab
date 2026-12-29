# Stockholm mobility lab | 5G-inspired scheduling

[Open the standalone map](index.html). Press Play or drag the timeline. Select a user to follow its trail and current serving cell. The animation shows one trial (QoS, seed 1, filtered handover). The table compares all trials.

## Reproduce from this directory

Requires CMake 3.16+, C++17 with threads, Python 3.9+. Standard libraries only.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ctest --test-dir build --output-on-failure
    ./build/city
    python3 dashboard.py

On macOS without CMake, compile with c++ -std=c++17 -O2 -pthread city.cpp -o city then run ./city --test and ./city followed by python3 dashboard.py. Do not mix new CSV results and stale dashboards.

## Evidence and data rights

Road extract © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), distributed under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The derived database is supplied here as roads.json and paths.txt. The former contains local x1,y1,x2,y2,vehicle-class segments. The latter stores one route per line as vertex count then local coordinates. Regenerate from the [OSM bounding box](https://api.openstreetmap.org/api/0.6/map?bbox=18.055,59.33,18.066,59.338) by saving the XML as map.osm and running python3 roads.py map.osm. Upstream edits can change results.

Origin 18.055° E, 59.338° N. Approximate local metres east and south, 56,830 and 111,200 metres per degree. 2,501 segments. Dijkstra selects eight paths each for vehicles and pedestrians on the largest connected components. Undirected, no turn restrictions, signals or traffic dynamics. Users reverse at endpoints. Not navigation data. Only geometry is sourced. Cells, movement, radio metrics and traffic are synthetic.

## Methods

48 users, five hypothetical sites, 180 seconds per trial at 100 ms resolution. Cars move at 8–14.9 m/s and pedestrians at 1–1.8 m/s. Constant power model in dBm: 30 − 38 − 30 log10(max(10, distance in metres)) plus independent ±2 dB jitter. Other cells interfere at full power, noise is −100 dBm. Quantize SINR in 2 dB steps to a 0–15 CQI proxy. No empirical calibration, beamforming or 3GPP link adaptation. A block is an abstract 100 ms budget, not an NR physical resource block. Each site has 18 budgets per tick. Nonzero CQI delivers 1 + floor(CQI / 3) packets per budget.

Compare instantaneous strongest-cell association with a 3 dB lead for three ticks. A handover blocks service for one tick. Returning to the previous cell within two seconds counts as a rapid return. Per-tick traffic is 1–5 packets per user plus two during seconds 60–119. Each packet is assumed to carry 500 bytes. One third of users have 300 ms deadlines, others 1200 ms. Expire before each tick. End-of-trial backlog counts as pending. Delivered throughput in decimal Mbps. Urgent expiry = expired urgent / offered urgent. Jain index uses delivered packet counts.

Rate ranks channel capacity. PF divides capacity by 0.1 plus recent service (EWMA weight 0.05). QoS multiplies PF by 1 + 6 × normalized head-of-line age squared and applies a 1.8 short-deadline weight. All divide by 1 + packets already served in this tick. Same initial conditions and random draws within each seed. Ten parallel C++ jobs, six cases each, deterministic result order. The interval is a paired Student t interval across ten seeds, not uncertainty about a real city.

## Findings and caveats

At identical filtered handover settings, urgent expiry averaged 10.41% (PF) and 6.52% (QoS). The paired reduction was 3.89 percentage points (95% interval 3.39–4.38). With QoS, filtering reduced mean handovers from 4586.8 to 116 while throughput fell from 6.54 to 6.47 Mbps. Independent fast jitter and the deliberately aggressive reference rule inflate handover churn. Do not extrapolate these figures to a deployed network. Next experiment: vary correlated shadowing and separate the hysteresis and timer effects.

Files: city.csv contains each trial, trace.csv contains 8,640 pre-service samples at 1 Hz, dashboard.py checks packet totals and generates the offline report. The original, finer time-step scheduler lives in the parent directory and uses different units and traffic.
