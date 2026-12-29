#pragma once

#include "CoreMinimal.h"

namespace ReachPalette
{
inline FLinearColor Ink(uint32 Code,float Alpha=1)
{
    FLinearColor C=FLinearColor::FromSRGBColor(FColor(uint8(Code>>16),uint8(Code>>8),uint8(Code),255));
    C.A=Alpha;
    return C;
}
inline const auto Milk=Ink(0xF5F2E9);
inline const auto Chalk=Ink(0xBFC6C8);
inline const auto Aqua=Ink(0x9BC8D6);
inline const auto Gold=Ink(0xEDBA73);
inline const auto Vermilion=Ink(0xF18767);
inline const auto ChartInk=Ink(0x212629);
inline const auto Coal=Ink(0x121619);
inline const auto PaleLine=Ink(0xD5DADF,.18f);
inline FString Words(const std::string& Value) { return UTF8_TO_TCHAR(Value.c_str()); }
inline FString Words(const char* Value) { return UTF8_TO_TCHAR(Value); }
inline FString Number(int32 Value) { return FString::FromInt(Value); }
}
