#include "ReachNetwork.h"
#include <cassert>
#include <cstdio>

using namespace Weirline::Reach;
struct Copy: Register { Camp result{}; bool write(const Camp& c) override {result=c;return true;} };
int main()
{
    Camp c;
    auto first=pack(c);
    assert(first.starts_with("WL1/"));
    assert(unpack(first)==c);
    assert(!c.visited.test(1));
    for(int site:{65,127,254}) c.visited.mark(site);
    for(int patrol:{69,134}) c.cleared.mark(patrol);
    assert(!c.visited.test(1) && c.visited.test(65) && c.visited.test(127));
    assert(!c.cleared.test(5) && c.cleared.test(69) && c.cleared.test(134));
    auto record=pack(c);
    assert(record.starts_with("WL2/") && unpack(record)==c);
    for(std::size_t n=0;n<record.size();++n) assert(!unpack(record.substr(0,n)));
    auto malformed=record;
    malformed[2]='1';
    assert(!unpack(malformed));
    Copy file;
    Game g(file,c);
    int who=g.join();
    Frame view;
    assert(decode(encode(g.state,who),g.land,view) && view.state.camp==c);
    assert(transact(c,g.state.crew[who].bag,file,{0,Deal::Rest,0,1})==Result::Good);
    assert(!file.result.visited.test(65) && !file.result.cleared.test(134));
    std::puts("Extended field records survive save and replication. Shift change clears all search and patrol records.");
}
