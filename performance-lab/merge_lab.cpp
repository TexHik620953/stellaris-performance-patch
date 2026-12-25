// Standalone C++17 model: first-match lookup for a filtered stream of modifiers.
// No game code, ABI assumptions or access to another process.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

struct Entry {
    uint32_t type;
    int64_t value;
    bool operator==(const Entry& b) const { return type == b.type && value == b.value; }
};
using List = std::vector<Entry>;

static void linear(List& out, Entry e) {
    for (auto& old : out) {
        if (old.type == e.type) {
            old.value += e.value;
            return;
        }
    }
    out.push_back(e);
}

// One scratch table per active merge, never shared between threads. Reset
// lazily: stale slots cannot match unless the current list has that type
// at that position. begin() initializes first occurrences of existing keys.
class Index {
    static constexpr size_t size = 8192;
    std::array<uint32_t,size> slots{};
public:
    void begin(const List& out) {
        for (size_t i=out.size(); i!=0; --i) {
            const auto t=out[i-1].type;
            if (t<size) slots[t]=static_cast<uint32_t>(i-1);
        }
    }
    void add(List& out, Entry e) {
        if (e.type>=size) return linear(out,e);
        auto& slot=slots[e.type];
        if (slot<out.size() && out[slot].type==e.type) {
            out[slot].value+=e.value;
        } else {
            slot=static_cast<uint32_t>(out.size());
            out.push_back(e);
        }
    }
};

static List make(std::mt19937& rng, size_t n, uint32_t types) {
    List list;
    for (size_t i=0; i<n; ++i)
        list.push_back({static_cast<uint32_t>(rng()%types),int64_t(rng()%200001)-100000});
    return list;
}

class Hybrid {
    Index index;
    bool active=false;
public:
    void begin() { active=false; }
    void add(List& out, Entry e) {
        if (!active) {
            if (out.size()<8) return linear(out,e);
            index.begin(out);
            active=true;
        }
        index.add(out,e);
    }
};

static void verify() {
    std::mt19937 rng(214);
    Index idx;
    Hybrid hybrid;
    for(int k=0; k<10000; ++k) {
        auto n=rng()%100;
        auto a=make(rng,n,16);
        auto b=a;
        auto c=a;
        hybrid.begin();
        idx.begin(b);
        auto len=rng()%257;
        auto types=1+rng()%10000;
        for(auto e:make(rng,len,types)) {
            linear(a,e);
            idx.add(b,e);
            hybrid.add(c,e);
        }
        if (a!=b || a!=c) throw std::runtime_error("Different output or order");
    }
}

static volatile int64_t sink;
template<int indexed>
static double bench(const std::vector<List>& inputs,int rounds) {
    Index idx;
    Hybrid hybrid;
    List out;
    out.reserve(inputs.front().size());
    const auto t=std::chrono::steady_clock::now();
    for(int i=0;i<rounds;++i) {
        const auto& input=inputs[i%inputs.size()];
        out.clear();
        if constexpr(indexed==1) idx.begin(out);
        if constexpr(indexed==2) hybrid.begin();
        for(auto e:input) {
            if constexpr(indexed==2) hybrid.add(out,e);
            else if constexpr(indexed==1) idx.add(out,e);
            else linear(out,e);
        }
        sink=out[i%out.size()].value;
    }
    return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/rounds;
}

int main() {
    verify();
    std::mt19937 rng(911);
    std::cout<<"10000 equivalence tests passed\nentries,types,linear_ns,index_ns,hybrid_ns,linear_over_hybrid\n";
    for(int n:{4,8,16,32,64,128,256}) {
        std::vector<List> inputs;
        for(int i=0;i<128;++i) inputs.push_back(make(rng,n,n/2));
        const int rounds=1000000/n;
        std::array<double,5> a,b,c;
        for(int i=0;i<5;++i) {
            if(i%2==0) a[i]=bench<false>(inputs,rounds);
            b[i]=bench<true>(inputs,rounds);
            c[i]=bench<2>(inputs,rounds);
            if(i%2!=0) a[i]=bench<false>(inputs,rounds);
        }
        std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());
        std::sort(c.begin(),c.end());
        std::cout<<n<<','<<n/2<<','<<a[2]<<','<<b[2]<<','<<c[2]<<','<<a[2]/c[2]<<'\n';
    }
}
