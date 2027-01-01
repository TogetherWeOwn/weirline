#include "LockKit.h"
#include "WeirlineSite.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>

using namespace Weirline::Crossing;

namespace
{
using Bytes = std::vector<std::uint8_t>;
void Check(bool Good, const char* What)
{
    if (!Good)
    {
        std::cerr << "FAIL " << What << '\n';
        std::exit(1);
    }
}

void Word(Bytes& B, std::uint32_t Number)
{
    const auto Offset = B.size();
    B.resize(Offset+4);
    std::memcpy(B.data()+Offset, &Number, 4);
}

Bytes Fixture()
{
    Bytes B{'W','L','S','1'};
    Word(B, Weirline::SiteLayout);
    Word(B, 48000);
    Word(B, SlotCount);
    for (const int Side : {192,96})
    {
        const auto At = B.size();
        const int W = Side*6;
        const int H = Side*(Side==192 ? 5 : 6);
        B.resize(At + std::size_t(W) * H * 4);
        for (int Y = 0; Y<H; Y+=Side)
        {
            for (int X = 0; X<W; X+=Side)
            {
                for (int I = 0; I<20; ++I) B[At+4*(Y*W+X+I)+3]=230;
            }
        }
    }
    for (std::size_t I = 0; I < SlotCount; ++I)
    {
        Word(B, 960);
        for (int J = 0; J<480; ++J) Word(B,J==479 ? 0u : (0x10001000u + unsigned(I)*65537));
    }
    return B;
}

void Playback(const Waves& Sounds)
{
    for (const int Rate : {16000,44100,48000,96000,192000})
    {
        Returns Mix(Rate);
        Mix.Fire(Sounds,{Sample::Close,0,1,.71f,.05f});
        std::vector<float> A(Rate*2);
        Mix.Mix(A);
        double L=0,R=0;
        for (int I=0; I<Rate; ++I)
        {
            L+=std::abs(A[I*2]);
            R+=std::abs(A[I*2+1]);
            if (I<Rate/21) Check(!A[I*2] && !A[I*2+1],"early sound");
        }
        Check(R>L*3 && L>0,"stereo and delay");
        for (int I = 0; I<50; ++I) Mix.Fire(Sounds,{Sample::Close,0,1.f,0.f,0});
        Mix.Mix(A);
        Check(std::all_of(A.begin(),A.end(),[](float V) { return std::abs(V)<1; }),"headroom");
    }
    Returns Left(44100),Right(44100);
    std::vector<float> All(200000),Split(200000);
    for (auto* Player : {&Left,&Right})
    {
        Player->Fire(Sounds,{Sample::Water,19,.75f,-.2f,.011f});
        Player->Fire(Sounds,{Sample::Close,5,.95f,.56f,0});
    }
    Left.Mix(All);
    for (std::size_t At=0; At<Split.size(); At+=200) Right.Mix(std::span(Split).subspan(At,200));
    Check(All==Split,"buffer boundaries changed audio");
    Check(std::all_of(All.end()-1000,All.end(),[](float V){return V==0;}),"voice leaked");
}
}

int main(int argc,char** argv)
{
    if (argc>1)
    {
        std::ifstream File(argv[1],std::ios::binary);
        Check(File.good(),"private bank unavailable");
        const Bytes Data(std::istreambuf_iterator<char>(File),{});
        const auto Art=ReadLockKit(Data);
        Check(Art.has_value(),"private bank");
        Playback(Art->Clips);
        std::cout << "PASS private lock bank and playback\n";
        return 0;
    }
    auto B=Fixture();
    const auto Kit=ReadLockKit(B);
    Check(Kit.has_value(),"fixture");
    Playback(Kit->Clips);
    for (int I : {0,4,8,12,16+4*(1152*960+576*576)})
    {
        B[I]^=0x40;
        Check(!ReadLockKit(B),"damaged header or clip length");
        B[I]^=0x40;
    }
    B.push_back(1);
    Check(!ReadLockKit(B),"excess data");
    B.pop_back();
    B.pop_back();
    Check(!ReadLockKit(B),"truncation");
    B.push_back(0);
    std::fill(B.end()-1920,B.end(),std::uint8_t{0});
    Check(!ReadLockKit(B),"silent take");
    B=Fixture();
    std::fill_n(B.begin()+16, 192*4, std::uint8_t{0});
    Check(!ReadLockKit(B),"missing pose");
    std::cout << "PASS lock kit, channel timing, placement and overlap\n";
}
