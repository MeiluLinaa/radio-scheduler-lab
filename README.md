# Stockholm mobility and scheduling experiments

**Start here:** [GIS mobility experiment](mobility/README.md) · [Offline map](mobility/index.html). The original queue benchmark below is a separate baseline.

# Radio Scheduler Lab

Which user should get the next transmission opportunity? A C++17 discrete-time queue simulator with a Python experiment audit. This is a simplified model, not an implementation of a 3GPP stack.

## Reproduce

With Make, a C++17 compiler and Python 3.9+, run:

    make demo

Open index.html in a browser. The demo rebuilds runs.csv (160 runs), users.csv (1,280 user results) and the report. Run make test for just the 11 C++ checks. No external dependencies. Keep Python assertions enabled for the CSV audit.

## Busy traffic results

Means across 10 paired seeds, with sample standard deviation for throughput.

| Policy | Mbps ± SD | Jain index | Mean run p95 (ms) | Dropped |
|---|---:|---:|---:|---:|
| Round robin | 14.002 ± 0.037 | 0.908 | 50.0 | 32.21% |
| Max rate | 10.225 ± 0.052 | 0.541 | 47.6 | 50.49% |
| Queue aware | 15.916 ± 0.017 | 0.794 | 45.0 | 23.26% |
| Proportional fair | 15.819 ± 0.071 | 0.945 | 50.0 | 23.55% |

MaxRate can select a channel with capacity for six packets when only one is waiting. QueueAware scores the smaller of capacity and backlog, improving useful throughput here. PF gives up about 0.10 Mbps relative to QueueAware but distributes throughput more evenly. Under light load throughput is essentially identical. These outcomes depend on the simulation assumptions.

## Experimental design

- Four policies replay each immutable arrival and capacity trace. Each of 10 seeds generates 10,000 one-millisecond slots for eight users. One user per slot, fixed 500-byte packets. No retransmissions, interference model, signaling overhead or partial packets.
- Independent arrivals per user with probabilities 0.09 (light), 0.65 (busy), 0.95 for 125 slots then 0.20 for 375 (burst). Outage uses busy traffic and disables the first four channels from slot 3333 through 4999. Capacity is 1 + floor(user ID / 2) plus a pseudo-random integer from 0 to 2 packets per slot.
- Expire packets aged 50 slots before arrival. Enqueue up to 40 packets per user, discard excess, then transmit FIFO. Each slot rotates tie priority after service. PF uses capacity divided by a throughput moving average initialized at 1, with weight 0.01 on new service and denominator floor 0.001.
- Jain index = sum(x)^2 / (8 * sum(x^2)) for per-user delivered packets. Delay includes the serving slot and only counts delivered packets. A low delay can hide starvation. Drops count expiry and overflow, not pending packets. All users must satisfy offered = served + expired + overflow + pending.
- Scheduling scans all users per slot. The trace uses O(slots × users) memory for reproducibility. Exact delay percentiles require sorting delivered delays. Results include startup and no final draining.
