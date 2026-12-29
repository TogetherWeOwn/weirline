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
inline const auto Milk=Ink(0xF5EED8);
inline const auto Chalk=Ink(0xADC3BD);
inline const auto Aqua=Ink(0x7CE4CF);
inline const auto Gold=Ink(0xFFCA78);
inline const auto Vermilion=Ink(0xFF8168);
inline const auto ChartInk=Ink(0x112427);
inline const auto Coal=Ink(0x071417);
inline const auto PaleLine=Ink(0xC6E5D6,.18f);
inline FString Words(const std::string& Value) { return UTF8_TO_TCHAR(Value.c_str()); }
inline FString Words(const char* Value) { return UTF8_TO_TCHAR(Value); }
inline FString Number(int32 Value) { return FString::FromInt(Value); }
}
