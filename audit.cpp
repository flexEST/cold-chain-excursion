#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using I=long long;
enum State {OK,LOW,HIGH,MISSING};
const char* names[]={"ok","low","high","missing"};
struct Span { I start,end; State state; };
struct Reading { I time; double value; };

I integer(const std::string& s) {
    I v=0;
    auto r=std::from_chars(s.data(),s.data()+s.size(),v);
    if (r.ec!=std::errc{} || r.ptr!=s.data()+s.size() || v<0 || v>1000000000000LL)
        throw std::runtime_error("expected integer 0..1000000000000: "+s);
    return v;
}
double temperature(const std::string& s) {
    if(s.empty() || s.find_first_not_of("0123456789-.")!=std::string::npos)
        throw std::runtime_error("invalid temperature: "+s);
    size_t end=0;
    double x=std::stod(s,&end);
    if(end!=s.size() || !std::isfinite(x) || x < -273.15 || x > 1000)
        throw std::runtime_error("invalid temperature: "+s);
    return x;
}

std::vector<Reading> load(const char* path) {
    std::ifstream input(path);
    if(!input) throw std::runtime_error("cannot read sample file");
    std::string line;
    std::vector<Reading> readings;
    auto get=[&]{
        if(!std::getline(input,line)) return false;
        if(!line.empty() && line.back()=='\r') line.pop_back();
        return true;
    };
    if(!get() || line!="epoch_s,temp_c") throw std::runtime_error("expected epoch_s,temp_c header");
    I row=1;
    while(get()){
        ++row;
        try {
            const auto comma=line.find(',');
            if(comma==std::string::npos) throw std::runtime_error("missing comma");
            const I t=integer(line.substr(0,comma));
            if(!readings.empty() && t<=readings.back().time)
                throw std::runtime_error("timestamps must increase strictly");
            readings.push_back({t,temperature(line.substr(comma+1))});
        }catch(const std::exception& e) {
            throw std::runtime_error("row "+std::to_string(row)+": "+e.what());
        }
    }
    if(input.bad()) throw std::runtime_error("I/O error reading samples");
    return readings;
}
int main(int argc,char** argv) {
    try{
        if(argc!=10) throw std::runtime_error("usage: cold-audit SAMPLES START END MIN_C MAX_C MAX_HOLD_S MAX_EXCURSION_S MAX_OUTSIDE_S MAX_MISSING_S");
        const I start=integer(argv[2]), end=integer(argv[3]), hold=integer(argv[6]);
        const I excursionLimit=integer(argv[7]), outsideLimit=integer(argv[8]), missingLimit=integer(argv[9]);
        const double lo=temperature(argv[4]), hi=temperature(argv[5]);
        if(start>=end || lo>hi || !hold) throw std::runtime_error("invalid window, temperature range or hold");
        auto readings=load(argv[1]);
        std::vector<Span> spans;
        I cursor=start;
        auto add=[&](I e,State s){
            if (e<=cursor) return;
            if (!spans.empty() && spans.back().state==s) spans.back().end=e;
            else spans.push_back({cursor,e,s});
            cursor=e;
        };
        for(size_t i=0;i<readings.size();++i) {
            auto r=readings[i];
            if(r.time>=end) break;
            I validEnd=std::min(end,r.time+hold);
            if(i+1<readings.size()) validEnd=std::min(validEnd,readings[i+1].time);
            if(validEnd<=start) continue;
            add(r.time,MISSING);
            add(validEnd,r.value<lo ? LOW : r.value>hi ? HIGH : OK);
        }
        add(end,MISSING);
        std::array<I,4> durations{};
        I excStart=0, excRun=0, maxExc=0;
        std::vector<std::pair<I,I>> excursions;
        auto flush=[&]{
            if(excRun) excursions.emplace_back(excStart,excStart+excRun);
            maxExc=std::max(maxExc,excRun);
            excRun=0;
        };
        std::cout<<"start_epoch_s,end_epoch_s,state,duration_s\n";
        for(auto s:spans){
            const I d=s.end-s.start;
            durations.at(s.state)+=d;
            if(s.state==LOW || s.state==HIGH){
                if(!excRun) excStart=s.start;
                excRun+=d;
            } else flush();
            std::cout<<s.start<<','<<s.end<<','<<names[s.state]<<','<<d<<'\n';
        }
        flush();
        const I outside=durations[LOW]+durations[HIGH];
        const bool continuousFailed=maxExc>excursionLimit;
        const bool totalFailed=outside>outsideLimit;
        const bool coverageFailed=durations[MISSING]>missingLimit;
        for(auto [s,e]:excursions)
            std::cout<<"# excursion_start_s="<<s<<" end_s="<<e<<" duration_s="<<e-s<<'\n';
        std::cout<<"# ok_s="<<durations[OK]<<" low_s="<<durations[LOW]<<" high_s="<<durations[HIGH]
                 <<" missing_s="<<durations[MISSING]<<" max_excursion_s="<<maxExc<<'\n';
        if(continuousFailed) std::cout<<"# finding=continuous_excursion_over_budget\n";
        if(totalFailed) std::cout<<"# finding=total_outside_over_budget\n";
        if(coverageFailed) std::cout<<"# finding=missing_evidence_over_budget\n";
        std::cout<<"# decision="<<(continuousFailed||totalFailed ? "OUTSIDE_BUDGET" : coverageFailed ? "INSUFFICIENT_EVIDENCE" : "WITHIN_CONFIGURED_BUDGETS")<<'\n';
        return continuousFailed||totalFailed||coverageFailed ? 1 : 0;
    }catch(const std::exception& e) {
        std::cerr<<"error: "<<e.what()<<'\n';
        return 2;
    }
}
