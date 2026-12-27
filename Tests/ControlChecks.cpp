#include "Controls.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <numbers>

using namespace Weirline::Input;

int main()
{
    using enum Command;
    const Bindings Default;
    constexpr std::string_view Keys[]{
#define WL_COMMAND(Name, Key, Handler) #Key,
#include "Commands.inl"
#undef WL_COMMAND
        "F1"
    };
    static_assert(std::size(Keys)==int(Idle));
    for (int I=0; I<int(Idle); ++I)
    {
        assert(!Keys[I].empty());
        for (int J=0; J<I; ++J) assert(Keys[I]!=Keys[J]);
    }
    constexpr auto Field = Layer::Field;
    constexpr auto Clinic = Layer::Clinic;
    constexpr auto Rescue = Layer::Rescue;
    constexpr auto Lost = Layer::Lost;
    ActionPages Pages;
    for (int I=0; I<LayerCount; ++I)
        for (int J=0; J<Slots; ++J)
            Pages[I][J]=Default.Read(Layer(I),Button(J));
    assert(Reachable(Pages));
    auto Trial=Pages;
    Trial[int(Field)][int(Button::Left)]=Idle;
    assert(!Reachable(Trial));
    Trial=Pages;
    Trial[int(Clinic)][int(Button::RightTrigger)]=First;
    assert(!Reachable(Trial));
    Trial=Pages;
    Trial[int(Rescue)][int(Button::Menu)]=Idle;
    assert(!Reachable(Trial));
    Trial=Pages;
    Trial[int(Lost)][int(Button::RightShoulder)]=Command{255};
    assert(!Reachable(Trial));
    Trial=Pages;
    std::swap(Trial[int(Field)][int(Button::RightShoulder)],Trial[int(Field)][int(Button::Left)]);
    assert(Reachable(Trial));
    assert(Default.Read(Field,Button::RightTrigger)==Fire);
    assert(Default.Read(Clinic,Button::RightTrigger)==Idle);
    assert(Default.Read(Field,Button::West)==Reload);
    assert(Default.Read(Clinic,Button::West)==First);
    assert(Default.Read(Clinic,Button::North)==Second);
    assert(Default.Read(Field,Button::North)==Pack);
    assert(Default.Read(Field,Button::Left)==Refit);
    assert(Default.Read(Rescue,Button::Left)==Treat);
    assert(Default.Read(Field,Button::Right)==Depart);
    assert(Default.Read(Rescue,Button::Right)==Tow);
    assert(Default.Read(Lost,Button::West)==First);
    assert(Default.Read(Lost,Button::North)==Second);
    assert(Default.Read(Lost,Button::RightTrigger)==Idle);
    assert(!Default.Find(Field,Idle));
    assert(!Default.Find(Clinic,Depart));
    assert(!Default.Find(Rescue,Refit));
    assert(!Default.Find(Lost,Use));
    const auto CheckPage=[&](Layer Page, std::initializer_list<Command> Expected)
    {
        for (int I=0; I<int(Idle); ++I)
        {
            const auto What=Command(I);
            const auto Slot=Default.Find(Page,What);
            const bool Available=std::find(Expected.begin(),Expected.end(),What)!=Expected.end();
            assert(bool(Slot)==Available);
            if (!Slot) continue;
            assert(!std::string_view(Describe(What,Page)).empty());
            for (const bool Shapes : {false,true})
            {
                const std::string_view Label=Glyph(*Slot,Shapes);
                assert(!Label.empty() && Label!="?");
            }
        }
    };
    CheckPage(Field,{Use,Back,Reload,Pack,Sprint,Fire,Closer,Wider,Refit,Depart,Feedback,Options});
    CheckPage(Clinic,{Use,Back,First,Second,Desk,Landing,Cot,Taps,Feedback,Options});
    CheckPage(Rescue,{Use,Back,Reload,Pack,Sprint,Fire,Closer,Wider,Treat,Tow,Feedback,Options});
    CheckPage(Lost,{First,Second,Closer,Wider,Feedback,Options});
    assert(Default.Read(Layer{255},Button::North)==Idle);
    assert(Default.Read(Field,Button{255})==Idle);
    const auto Original = Default.Encode();
    assert(Bindings::Decode(Original)==Default);
    constexpr std::string_view Saved = "WL0117251111"
        "KBCDEFGHIJALMNO" "ABFLECGHIJKDMNO" "ABCDEFGHJIKLMNO" "CDABEFGHIJKLMNO";
    const auto Earlier = Bindings::Decode(Saved);
    assert(Earlier && Earlier->Encode()==Saved);
    assert(Earlier->WalkDead==17 && Earlier->AimDead==25);
    assert(Earlier->SwapSticks && Earlier->ReverseAimY && Earlier->ToggleSprint && Earlier->Shapes);
    assert(Earlier->Find(Field,Use)==Button::RightShoulder);
    assert(Earlier->Find(Clinic,First)==Button::RightTrigger);
    assert(Earlier->Find(Clinic,Second)==Button::LeftTrigger);
    assert(Earlier->Find(Rescue,Treat)==Button::Right);
    assert(Earlier->Find(Rescue,Tow)==Button::Left);
    assert(Earlier->Find(Lost,First)==Button::South);
    assert(Earlier->Find(Lost,Second)==Button::East);
    for (auto LayerId : {Field,Clinic,Rescue,Lost})
    {
        assert(Default.Read(LayerId,Button::Menu)==Options);
        assert(Default.Read(LayerId,Button::View)==Feedback);
        for (int I=0; I<Configurable; ++I)
        {
            const auto Old = Default.Read(LayerId,Button(I));
            if (Old==Idle) continue;
            assert(Default.Find(LayerId,Old)==Button(I));
            for (int J=0; J<Configurable; ++J)
            {
                auto Custom=Default;
                const auto Other = Custom.Read(LayerId,Button(J));
                assert(Custom.Assign(LayerId,Old,Button(J)));
                assert(Custom.Find(LayerId,Old)==Button(J));
                assert(Custom.Read(LayerId,Button(I))==Other);
                assert(Bindings::Decode(Custom.Encode())==Custom);
                for (auto Elsewhere : {Field,Clinic,Rescue,Lost})
                    if (Elsewhere!=LayerId)
                        assert(Default.Read(Elsewhere,Button(J))==Custom.Read(Elsewhere,Button(J)));
                assert(Custom.Assign(LayerId,Old,Button(I)) && Custom==Default);
            }
        }
    }
    auto Custom=Default;
    assert(!Custom.Assign(Clinic,Fire,Button::East));
    assert(!Custom.Assign(Field,Use,Button::Menu));
    assert(!Custom.Assign(Field,Options,Button::South));
    assert(Custom==Default);
    Custom.AimDead=DeadMin;
    Custom.WalkDead=DeadMax;
    Custom.Shapes=Custom.ReverseAimY=Custom.SwapSticks=Custom.ToggleSprint=true;
    assert(Bindings::Decode(Custom.Encode())==Custom);
    assert(!Bindings::Decode(Original+"A"));
    auto Duplicate=Original;
    Duplicate.back()=Duplicate[Original.size()-2];
    assert(!Bindings::Decode(Duplicate));
    for (std::size_t I=0; I<Original.size(); ++I)
    {
        auto Invalid=Original;
        Invalid[I]='?';
        assert(!Bindings::Decode(Invalid));
        assert(!Bindings::Decode(Original.substr(0,I)));
    }
    assert(!Bindings::Decode(Original.substr(0,4)+"04"+Original.substr(6)));
    assert(!Bindings::Decode(Original.substr(0,6)+"41"+Original.substr(8)));
    assert(!Trim({.12,.15},20).Active());
    assert(!Trim({.2,0},20).Active());
    assert(!Trim({std::numeric_limits<double>::quiet_NaN(),.8},20).Active());
    assert(!Trim({.7,std::numeric_limits<double>::infinity()},22).Active());
    assert(std::abs(Trim({.6,0},20).X-.5)<1e-10);
    assert(Axis(0)==0 && Axis(.34)==1 && Axis(-.91)==-1);
    for (bool Swap : {false,true})
    for (bool Reverse : {false,true})
    {
        Bindings Layout;
        Layout.AimDead=25;
        Layout.SwapSticks=Swap;
        Layout.ReverseAimY=Reverse;
        auto Move=Layout.Sample(StickUse::Move,{0,.2},{0,.625});
        auto Aim=Layout.Sample(StickUse::Aim,{0,.2},{0,.625});
        assert(Move.RightHand==Swap && Aim.RightHand!=Swap);
        assert(Move.Dead==20 && Aim.Dead==25);
        assert(Move.Raw.Y==(Swap?.625:.2) && Aim.Raw.Y==(Swap?.2:.625));
        assert(Move.Output.Active()==Swap && Aim.Output.Active()!=Swap);
        if (Swap) assert(std::abs(Move.Output.Y-.53125)<1e-10);
        else assert(std::abs(Aim.Output.Y-(Reverse?-.5:.5))<1e-10);
    }
    const auto Bad=Default.Sample(StickUse::Move,{.9,std::numeric_limits<double>::quiet_NaN()},{});
    assert(!Bad.Raw.Active() && !Bad.Output.Active());
    for (int Degree=0; Degree<360; ++Degree)
    {
        const double Radians = Degree*std::numbers::pi/180.;
        const double X = std::cos(Radians), Y = std::sin(Radians);
        assert(!Trim({.19*X,.19*Y},20).Active());
        for (const double C : {1.,.72,.46})
        {
            const auto World = Planar(Trim({X,Y},22),C);
            assert(std::abs(std::hypot(World.X,World.Y)-1.)<1e-9);
            assert(std::abs(World.X*C*X-World.Y*Y)<1e-9);
            assert(World.Y*X+World.X*C*Y>0);
        }
    }
    assert(std::abs(std::hypot(Trim({1,1},22).X,Trim({1,1},22).Y)-1.)<1e-9);
    std::cout << "Controller contexts, swaps, restoration, drift, proportional speed and screen direction passed.\n";
}
