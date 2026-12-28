#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace Weirline::Local
{
struct Card
{
    const TCHAR* Name;
    const TCHAR* Tag;
    const TCHAR* Title;
    const TCHAR* Note;
    const TCHAR* Options;
};

inline constexpr Card Routes[] = {
    {TEXT("Return trip"), TEXT("FULL ROUTE"), TEXT("Bring the core home."), TEXT("Clinic, pressure line and a saved locker."), TEXT("Sluice=1?WLRun=home")},
    {TEXT("Crossing"), TEXT("ONE WAY"), TEXT("Reach the clinic."), TEXT("Move the motor past the lookout. No return leg."), TEXT("Sluice=1?WLRun=crossing")},
    {TEXT("Yard"), TEXT("PRACTICE"), TEXT("Learn the yard."), TEXT("Carry the motor to the pump. No lookout."), TEXT("WLRun=yard")},
    {TEXT("Sprint A"), TEXT("PACE STUDY"), TEXT("Take a long stride."), TEXT("Try the full sprint while carrying the motor."), TEXT("Pace=full?Sluice=1?WLRun=full")},
    {TEXT("Sprint B"), TEXT("PACE STUDY"), TEXT("Take a short stride."), TEXT("Try the short sprint while carrying the motor."), TEXT("Pace=short?Sluice=1?WLRun=short")},
    {TEXT("Salvage run"), TEXT("FIELD KIT"), TEXT("Two parts. One case."), TEXT("Power the intake. Salvage gear for your next trip."), TEXT("Sluice=1?WLRun=salvage")}
};

inline constexpr int32 FirstRoute = UE_ARRAY_COUNT(Routes)-1;
bool Selector(const UWorld& World);
bool Salvage(const UWorld& World);
bool Returning(const UWorld& World);
bool WithLookout(const UWorld& World);
}
