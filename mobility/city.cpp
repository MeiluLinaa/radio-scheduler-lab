#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <fstream>
#include <future>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;
struct Point { double x, y; };
constexpr array<Point,5> sites{{{115,152},{514,195},{301,440},{122,755},{528,731}}};
constexpr int ticks=1800, clients=48, blocks=18;
void require(bool ok) { if (!ok) throw runtime_error("simulation invariant failed"); }

struct Path {
    vector<Point> points;
    vector<double> lengths;
    void add(Point p) {
        double d=0;
        if(!points.empty()) d=lengths.back()+hypot(p.x-points.back().x,p.y-points.back().y);
        points.push_back(p); lengths.push_back(d);
    }
    Point at(double distance) const {
        double L=lengths.back(), d=L-abs(fmod(distance,2*L)-L);
        auto j=lower_bound(lengths.begin()+1,lengths.end(),d)-lengths.begin();
        double a=(d-lengths[j-1])/(lengths[j]-lengths[j-1]);
        auto p=points[j-1],q=points[j];
        return {p.x+a*(q.x-p.x),p.y+a*(q.y-p.y)};
    }
};
struct Association {
    int cell=-1, candidate=-1, streak=0, changes=0, previous=-1, last=-999, ping=0;
    bool update(const array<double,5>& db,int t,double margin,int hold) {
        int best=int(max_element(db.begin(),db.end())-db.begin());
        if(cell<0) cell=best;
        if(best==cell || db[best]-db[cell]<margin) { streak=0; return false; }
        streak=(best==candidate ? streak+1 : 1);
        candidate=best;
        if(streak<hold) return false;
        if(best==previous && t-last<=20) ++ping;
        last=t; previous=cell; cell=best; streak=0; ++changes;
        return true;
    }
};
struct UE {
    Association link;
    deque<int> queue;
    double average=1, speed=0, start=0, sinr=0;
    int cqi=0, sent=0, expired=0, offered=0, cap=0, served=0, ttl=0;
};
struct Trial {
    string policy;
    int seed;
    double margin;
    int hold;
    const vector<Path>& paths;
    array<UE,clients> u{};
    vector<int> delays;
    int used=0;
    Trial(string mode,int n,double m,int h,const vector<Path>& p):
        policy(mode),seed(n),margin(m),hold(h),paths(p) {}
    double priority(const UE& x,int t) const {
        double pf=x.cap/(.1+x.average);
        if(policy=="Rate") return x.cap;
        if(policy=="PF") return pf;
        double age=double(t-x.queue.front()+1)/x.ttl;
        return pf*(1+6*age*age)*(x.ttl==3 ? 1.8 : 1);
    }
    void allocate(int t) {
        for(int cell=0;cell<5;++cell) {
            for(int rb=0;rb<blocks;++rb) {
                int best=-1;
                double score=-1;
                for(int i=0;i<clients;++i) {
                    auto& x=u[(i+t)%clients];
                    if(x.link.cell!=cell || !x.cap || x.queue.empty()) continue;
                    double s=priority(x,t)/(1+x.served);
                    if(s>score) { score=s; best=(i+t)%clients; }
                }
                if(best<0) break;
                ++used;
                UE& x=u[best];
                for(int n=0;n<x.cap && !x.queue.empty();++n) {
                    delays.push_back(100*(t-x.queue.front()+1));
                    x.queue.pop_front(); ++x.sent; ++x.served;
                }
            }
        }
        for(auto& x:u) x.average=.95*x.average+.05*x.served;
    }
    string run(bool record) {
        mt19937 rng(seed);
        ofstream trace;
        if(record) trace.open("trace.csv");
        for(int i=0;i<clients;++i) {
            auto& x=u[i];
            x.start=paths[i%16].lengths.back()*(rng()%1000)/1000.;
            x.speed=i%16<8 ? 8+(rng()%70)/10. : 1+(rng()%9)/10.;
            x.ttl=i%3==0 ? 3 : 12;
        }
        for(int t=0;t<ticks;++t) {
            for(int i=0;i<clients;++i) {
                auto& x=u[i]; x.served=0;
                Point p=paths[i%16].at(x.start+t*.1*x.speed);
                array<double,5> db{};
                double total=0;
                for(int j=0;j<5;++j) {
                    double d=max(10.,hypot(p.x-sites[j].x,p.y-sites[j].y));
                    db[j]=30-38-30*log10(d)+(int(rng()%401)-200)/100.;
                    total+=pow(10.,db[j]/10);
                }
                bool switched=x.link.update(db,t,margin,hold);
                double signal=pow(10.,db[x.link.cell]/10);
                x.sinr=10*log10(signal/(total-signal+1e-10));
                x.cqi=clamp(int(floor((x.sinr+7)/2)),0,15);
                x.cap=switched || !x.cqi ? 0 : 1+x.cqi/3;
                while(!x.queue.empty() && t-x.queue.front()>=x.ttl) {
                    ++x.expired; x.queue.pop_front();
                }
                int load=1+int(rng()%5)+(t>=600 && t<1200 ? 2:0);
                x.offered+=load;
                while(load--) x.queue.push_back(t);
                if(record && t%10==0)
                    trace<<t/10<<','<<i<<','<<p.x<<','<<p.y<<','<<x.link.cell<<','<<x.sinr<<','<<x.cqi<<','<<x.queue.size()<<','<<x.link.changes<<'\n';
            }
            allocate(t);
        }
        if(record) {trace.close();require(trace.good());}
        int hand=0,ping=0,sent=0,expired=0,pending=0,total=0,urgent=0,miss=0;
        double sq=0;
        for(auto& x:u) {
            require(x.offered==x.sent+x.expired+int(x.queue.size()));
            total+=x.offered; pending+=int(x.queue.size());
            hand+=x.link.changes; ping+=x.link.ping;
            sent+=x.sent; expired+=x.expired; sq+=double(x.sent)*x.sent;
            if(x.ttl==3) {urgent+=x.offered;miss+=x.expired;}
        }
        sort(delays.begin(),delays.end());
        require(sent>0 && used<=ticks*blocks*5);
        return policy+","+to_string(seed)+","+to_string(margin)+","+to_string(hold)+","+
            to_string(hand)+","+to_string(ping)+","+to_string(total)+","+to_string(sent)+","+
            to_string(expired)+","+to_string(pending)+","+to_string(double(miss)/urgent)+","+
            to_string(double(sent)*sent/(clients*sq))+","+to_string(delays[(95*sent-1)/100])+","+
            to_string(double(used)/(ticks*blocks*5))+"\n";
    }
};
int main(int argc,char** argv) {
    if(argc==2 && string(argv[1])=="--test") {
        Path p; p.add({0,0}); p.add({3,4});
        require(p.at(5).x==3 && p.at(10).y==0 && p.at(7.5).y==2);
        Association l; l.update({10,0,0,0,0},0,3,2);
        require(!l.update({8,10,0,0,0},1,3,2));
        require(!l.update({5,10,0,0,0},2,3,2));
        require(l.update({5,10,0,0,0},3,3,2));
        require(l.update({10,0,0,0,0},4,0,1) && l.ping==1);
        cout<<"Geometry, hysteresis, time-to-trigger and return tests passed\n";
        return 0;
    }
    ifstream input("paths.txt");
    vector<Path> paths(16);
    for(auto& p:paths) {
        int n=0;input>>n;require(n>=2 && n<10000);
        for(int j=0;j<n;++j) {Point a{};input>>a.x>>a.y;require(input.good());p.add(a);}
    }
    vector<future<string>> jobs;
    for(int seed=1;seed<=10;++seed) jobs.push_back(async(launch::async,[&,seed]{
        string rows;
        for(string policy:{"Rate","PF","QoS"}) for(int h:{1,3}) {
            Trial exp(policy,seed,h==1?0:3,h,paths);
            rows+=exp.run(seed==1 && policy=="QoS" && h==3);
        }
        return rows;
    }));
    ofstream out("city.csv");
    out<<"policy,seed,margin,hold,handovers,pingpong,offered,sent,expired,pending,urgent_miss,jain,p95_ms,utilization\n";
    for(auto& job:jobs) out<<job.get();
    out.close();require(out.good());
}
