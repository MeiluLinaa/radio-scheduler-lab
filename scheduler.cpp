// Discrete-time, single-server model. Each slot grants one user a byte budget.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;
constexpr int packet_bytes = 500;
constexpr int queue_limit = 40;
constexpr int deadline = 50; // slots of 1 ms
constexpr int users = 8;
using Trace = vector<vector<int>>; // each row stores arrival counts then rates

struct User {
    deque<int> arrivals;
    double average = 1.0;
    int offered = 0, served = 0, expired = 0, overflow = 0;
    vector<int> delays;
    void receive(int t, int count) {
        while (!arrivals.empty() && t - arrivals.front() >= deadline) {
            arrivals.pop_front();
            ++expired;
        }
        offered += count;
        while (count-- > 0) {
            if (arrivals.size() == queue_limit) ++overflow;
            else arrivals.push_back(t);
        }
    }
    int transmit(int t, int capacity) {
        int sent = min(capacity, int(arrivals.size()));
        for (int i = 0; i < sent; ++i) {
            delays.push_back(t - arrivals.front() + 1);
            arrivals.pop_front();
        }
        served += sent;
        return sent;
    }
};

enum class Policy { RoundRobin, MaxRate, QueueAware, ProportionalFair };

int choose(const vector<User>& queues, const vector<int>& rates,
           Policy policy, int cursor) {
    int selected = -1;
    double best = -1;
    int n = int(queues.size());
    for (int k = 0; k < n; ++k) {
        int i = (cursor + k) % n;
        if (queues[i].arrivals.empty() || !rates[i]) continue;
        if (policy == Policy::RoundRobin) return i;
        double score = rates[i];
        if (policy == Policy::QueueAware)
            score = min(rates[i], int(queues[i].arrivals.size()));
        if (policy == Policy::ProportionalFair)
            score /= max(queues[i].average, 0.001);
        if (score > best) {
            selected = i;
            best = score;
        }
    }
    return selected;
}

Trace make_trace(int slots, uint32_t seed, const string& scenario) {
    mt19937 rng(seed);
    Trace trace;
    for (int t = 0; t < slots; ++t) {
        vector<int> row(2 * users);
        for (int i = 0; i < users; ++i) {
            int chance = scenario == "light" ? 9 : 65;
            if (scenario == "burst") chance = t % 500 < 125 ? 95 : 20;
            row[i] = int(rng() % 100) < chance;
            int base = 1 + i / 2;
            row[users+i] = base + int(rng() % 3);
            if (scenario == "outage" && t >= slots/3 && t < slots/2 && i < 4)
                row[users+i] = 0;
        }
        trace.push_back(row);
    }
    return trace;
}

vector<User> simulate(const Trace& trace, Policy policy) {
    vector<User> queues(users);
    int cursor = 0;
    vector<int> rates(users);
    for (int t = 0; t < int(trace.size()); ++t) {
        for (int i = 0; i < users; ++i) {
            queues[i].receive(t, trace[t][i]);
            rates[i] = trace[t][users+i];
        }
        int id = choose(queues, rates, policy, cursor);
        int sent = 0;
        if (id >= 0) {
            sent = queues[id].transmit(t, rates[id]);
            cursor = (id + 1) % users;
        }
        for (int i = 0; i < users; ++i)
            queues[i].average = .99 * queues[i].average + .01 * (id == i ? sent : 0);
    }
    return queues;
}

double fairness(const vector<User>& queues) {
    double sum = 0, squares = 0;
    for (const auto& q : queues) {
        sum += q.served;
        squares += double(q.served) * q.served;
    }
    return squares ? sum * sum / (queues.size() * squares) : 0;
}

void check(bool ok, const string& message) {
    if (!ok) throw runtime_error(message);
}

void tests() {
    vector<User> q(2);
    check(choose(q, {1,2}, Policy::MaxRate, 0) == -1, "idle");
    q[0].receive(0, 41);
    q[1].receive(0, 1);
    check(q[0].overflow == 1, "capacity");
    check(choose(q, {1,2}, Policy::RoundRobin, 0) == 0, "rotation");
    check(choose(q, {1,2}, Policy::MaxRate, 0) == 1, "rate");
    check(choose(q, {2,5}, Policy::QueueAware, 0) == 0, "useful capacity");
    q[0].average = .1;
    check(choose(q, {1,2}, Policy::ProportionalFair, 0) == 0, "history");
    check(choose(q, {0,0}, Policy::RoundRobin, 0) == -1, "outage");
    q[0].receive(49, 0);
    check(q[0].transmit(49, 1) == 1 && q[0].delays.front() == 50, "last slot");
    q[0].receive(50, 0);
    check(q[0].expired == 39, "timeout");
    q[1].transmit(0, 1);
    check(fairness(q) == 1, "equal throughput");
    check(make_trace(100, 1, "burst") == make_trace(100, 1, "burst"), "seed");
    cout << "11 scheduler checks passed\n";
}

int main(int argc, char** argv) {
    if (argc == 2 && string(argv[1]) == "--test") { tests(); return 0; }
    constexpr int slots = 10000;
    ofstream out("runs.csv"), detail("users.csv");
    out << "scenario,seed,policy,mbps,jain,p95_ms,offered,served,expired,overflow,pending\n";
    detail << "scenario,seed,policy,user,mbps,offered,served,expired,overflow,pending\n";
    out << fixed << setprecision(7);
    for (string scenario : {"light", "busy", "burst", "outage"}) {
        for (unsigned seed = 1; seed <= 10; ++seed) {
            const Trace trace = make_trace(slots, seed, scenario);
            for (auto policy : {Policy::RoundRobin, Policy::MaxRate, Policy::QueueAware, Policy::ProportionalFair}) {
                string name = policy == Policy::RoundRobin ? "RR" :
                              policy == Policy::MaxRate ? "MaxRate" :
                              policy == Policy::QueueAware ? "QueueAware" : "PF";
                auto queues = simulate(trace, policy);
                vector<int> waits;
                int offered=0, served=0, expired=0, overflow=0, pending=0;
                double factor = packet_bytes * 8.0 / (slots * 1000.0);
                for (int i = 0; i < users; ++i) {
                    const User& q = queues[i];
                    check(q.offered == q.served + q.expired + q.overflow + int(q.arrivals.size()), "conservation");
                    offered += q.offered;
                    served += q.served;
                    expired += q.expired;
                    overflow += q.overflow;
                    pending += int(q.arrivals.size());
                    waits.insert(waits.end(), q.delays.begin(), q.delays.end());
                    detail << scenario << ',' << seed << ',' << name << ',' << i << ','
                           << q.served*factor << ',' << q.offered << ',' << q.served << ','
                           << q.expired << ',' << q.overflow << ',' << q.arrivals.size() << '\n';
                }
                sort(waits.begin(), waits.end());
                int p95 = waits.empty() ? 0 : waits[(95*waits.size()-1)/100];
                out << scenario << ',' << seed << ',' << name << ',' << served*factor
                    << ',' << fairness(queues) << ',' << p95 << ',' << offered << ','
                    << served << ',' << expired << ',' << overflow << ',' << pending << '\n';
            }
        }
    }
    out.close(); detail.close();
    check(out.good() && detail.good(), "Cannot write experiment results");
}
