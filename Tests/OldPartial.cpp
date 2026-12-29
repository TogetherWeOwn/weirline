#include "ReachEconomy.h"
#include <cassert>
#include <cstdio>

using namespace Weirline::Reach;

int main()
{
    Camp c;
    c.visited.mark(77);
    auto old=pack(c);
    assert(old.ends_with("0/"));
    old.replace(old.size()-2,2,"1/12/0/1/1/2/48/");
    c.partial[12][Cable]=1;
    c.partial[12][Scrap]=2;
    assert(unpack(old)==c);
    assert(pack(c)==old);
    c.partial[12][Flare]=1;
    auto newer=pack(c);
    assert(newer.starts_with("WL3/") && unpack(newer)==c);
    newer[2]='2';
    assert(!unpack(newer));
    c.stock[Helix]=1;
    c.signal=bit(11);
    assert(unpack(pack(c))==c);
    std::puts("Crate records from earlier shifts read unchanged. New items have distinct record boundaries.");
}
