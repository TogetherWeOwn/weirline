#include "ReachEconomy.h"
#include <cassert>
#include <cstdio>
using namespace Weirline::Reach;
struct Light : Register
{
    Camp disk{};
    bool up=true;
    bool write(const Camp& next) override
    {
        if(!up || disk.revision+1!=next.revision) return false;
        disk=next;
        return true;
    }
};
int main()
{
    Light light;
    Camp world;
    Bag bag;
    const auto request=[&](Deal d,int n,int actor=1){return transact(world,bag,light,{world.revision,d,n,actor});};
    assert(!world.has(Winch));
    assert(request(Deal::Make,Winch)==Result::Short);
    assert(request(Deal::Accept,0)==Result::Good);
    assert(request(Deal::Submit,0)==Result::Short);
    assert(bag.put(Cable,3,world) && bag.put(Scrap,2,world));
    auto before=world;
    auto held=bag;
    light.up=false;
    assert(request(Deal::Bank,0)==Result::Offline && bag==held && world==before);
    light.up=true;
    assert(request(Deal::Bank,0)==Result::Good);
    assert(world.stock[Cable]==3 && world.stock[Scrap]==2 && bag.empty());
    assert(request(Deal::Submit,0)==Result::Good);
    assert(request(Deal::Submit,0)!=Result::Good);
    assert(world.stock[Cable]>=1);
    auto previous=world.revision;
    assert(request(Deal::Make,Winch)==Result::Good);
    assert(world.has(Winch));
    assert(world.makers[Winch-Armor]==1);
    assert(transact(world,bag,light,{previous,Deal::Make,Winch,2})==Result::Stale);
    assert(world.makers[Winch-Armor]==1);
    assert(transact(world,bag,light,{previous,Deal::Make,Winch,1})==Result::Stale);
    assert(request(Deal::Make,Winch)==Result::Known);
    const auto encoded=pack(world);
    auto restored=unpack(encoded);
    assert(restored && *restored==light.disk && restored->has(Winch));
    assert(!unpack(encoded.substr(0,encoded.size()-1)));
    assert(!unpack(encoded+"0"));
    assert(!unpack(""));
    assert(!unpack("2;9;-1;"));
    for(int id:{-1,999})
        for(Deal d:{Deal::Accept,Deal::Make,Deal::Buy,Deal::Sell,Deal::Submit,Deal::Withdraw})
        {
            assert(request(d,id)!=Result::Good);
            assert(world==light.disk && bag.empty());
        }
    Camp capped;
    capped.stock[Wrap]=capped.room();
    capped.stock[Spirit]=1; capped.stock[Cloth]=1;
    Light backup; backup.disk=capped;
    Bag one;
    assert(transact(capped,one,backup,{0,Deal::Make,Wrap,1})==Result::Space);
    assert(capped==backup.disk && capped.stock[Spirit]==1 && capped.stock[Cloth]==1);
    assert(one.put(Wrap,1,capped));
    assert(transact(capped,one,backup,{0,Deal::Bank,0,1})==Result::Space);
    assert(one.count[Wrap]==1 && capped==backup.disk);
    Camp funded;
    for(int i=0;i<Goods;++i) funded.stock[i]=100;
    funded.coins=5000;
    Light shop;
    shop.disk=funded;
    Bag full;
    for(const auto& recipe:plans())
    {
        auto check=transact(funded,full,shop,{funded.revision,Deal::Make,recipe.product,1});
        if(check!=Result::Good) std::fprintf(stderr,"Failed recipe %d : %d\n",recipe.product,int(check));
        assert(check==Result::Good);
    }
    for(int i=0;i<int(jobs().size());++i)
    {
        assert(transact(funded,full,shop,{funded.revision,Deal::Accept,i,1})==Result::Good);
        assert(transact(funded,full,shop,{funded.revision,Deal::Submit,i,1})==Result::Good);
    }
    auto balance=funded.coins;
    assert(transact(funded,full,shop,{funded.revision,Deal::Buy,Cloth,1})==Result::Good);
    assert(transact(funded,full,shop,{funded.revision,Deal::Sell,Cloth,1})==Result::Good);
    assert(funded.coins<balance);
    auto heavy=full;
    assert(!heavy.put(Scrap,1000,funded) && heavy==full);
    assert(!heavy.put(Cable,-1,funded) && heavy==full);
    std::printf("Reached every recipe and order, with recovery after a failed transfer. %zu recipes and %zu jobs.\n",
                plans().size(),jobs().size());
}
