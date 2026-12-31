#include "WeirlineYard.h"

#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "WeirlineAcoustics.h"
#include "WeirlineRoutes.h"

void AWeirlineYard::LoadRound()
{
    const FString Root = FPaths::ProjectDir() / TEXT("Local/Round");
    if (!IFileManager::Get().DirectoryExists(*Root)) return;

    TArray<FString> Entries;
    if (!FFileHelper::LoadFileToStringArray(Entries, *(Root / TEXT("Book.txt")))) return;
    for (const auto& Line : Entries)
    {
        TArray<FString> Fields;
        if (Line.ParseIntoArray(Fields,TEXT("|"),false) != 3 || Fields[0].IsEmpty() ||
            Fields[1].IsEmpty() || Fields[2].IsEmpty() || Fields[1].Len() > 25 || Fields[2].Len() > 180) return;
        Pages.Add(FName(*Fields[0]), FWardPage{Fields[1],Fields[2]});
    }
    const TCHAR* Keys[] = {
        TEXT("Arrival"), TEXT("Off"), TEXT("On"), TEXT("Full"), TEXT("Tag"), TEXT("Easy"), TEXT("Tight"),
        TEXT("Sign"), TEXT("Signed"), TEXT("Lock"), TEXT("Morning"), TEXT("Read"), TEXT("Mismatch"),
        TEXT("Listen"), TEXT("Drunk"), TEXT("Untouched"), TEXT("Pipe"), TEXT("Cup"), TEXT("FoundPipe"),
        TEXT("FoundCup"), TEXT("Reserve"), TEXT("Audit"), TEXT("Taps"), TEXT("Cot"), TEXT("Desk"), TEXT("Dock")
    };
    for (const TCHAR* Key : Keys) if (!Pages.Contains(FName(Key))) return;

    TArray<TArray<int16>> Clips;
    const TCHAR* Cues[] = {TEXT("prime"),TEXT("fill"),TEXT("cap"),TEXT("tally"),TEXT("latch"),
        TEXT("paper"),TEXT("cup"),TEXT("boot")};
    const TCHAR* Effects[] = {TEXT("pressure"),TEXT("release"),TEXT("membrane"),
        TEXT("shelter"),TEXT("bench"),TEXT("strap")};
    static_assert(UE_ARRAY_COUNT(Cues) == int32(EWardCue::Pressure));
    static_assert(UE_ARRAY_COUNT(Cues) + UE_ARRAY_COUNT(Effects) == int32(EWardCue::Count));
    const auto ReadClip = [&Clips](const FString& File)
    {
        const int64 Count = IFileManager::Get().FileSize(*File);
        TArray<uint8> Bytes;
        if (Count < 2 || Count > 960000 || Count % 2 ||
            !FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.Num() != Count) return false;
        auto& Clip = Clips.AddDefaulted_GetRef();
        Clip.SetNumUninitialized(Bytes.Num()/2);
        FMemory::Memcpy(Clip.GetData(),Bytes.GetData(),Bytes.Num());
        return true;
    };
    for (const TCHAR* Cue : Cues)
        if (!ReadClip(Root / (FString(Cue) + TEXT(".pcm")))) return;
    if (IFileManager::Get().DirectoryExists(*(Root / TEXT("Pressure"))))
    {
        for (const TCHAR* EffectName : Effects)
        {
            if (ReadClip(Root / TEXT("Pressure") / (FString(EffectName) + TEXT(".pcm")))) continue;
            Clips.SetNum(int32(EWardCue::Pressure));
            break;
        }
    }

    TMap<FName,TObjectPtr<UTexture2D>> Loaded;
    for (const TCHAR* Key : {TEXT("Dry"),TEXT("Flow"),TEXT("Rise"),TEXT("Book"),TEXT("New"),
        TEXT("Beds"),TEXT("Off"),TEXT("On"),TEXT("porter"),TEXT("flask"),TEXT("tight"),TEXT("loose"),
        TEXT("drunk"),TEXT("key"),TEXT("tag"),TEXT("cup")})
    {
        const FString File = Root / (FString(Key) + TEXT(".png"));
        const int64 Bytes = IFileManager::Get().FileSize(*File);
        if (Bytes < 32 || Bytes > 6500000) return;
        UTexture2D* PictureAsset = FImageUtils::ImportFileAsTexture2D(File);
        if (!PictureAsset || PictureAsset->GetSizeX() > 2048 || PictureAsset->GetSizeY() > 2048) return;
        Loaded.Add(FName(Key),PictureAsset);
    }
    const FString FilterPath = Root / TEXT("filter.png");
    if (IFileManager::Get().FileSize(*FilterPath) > 0 && IFileManager::Get().FileSize(*FilterPath) <= 500000)
        if (auto* ItemIcon = FImageUtils::ImportFileAsTexture2D(FilterPath))
            Loaded.Add(FName(TEXT("filter")),ItemIcon);
    RoomArt = MoveTemp(Loaded);
    UE_LOG(LogTemp, Display, TEXT("WL pressure cues=%d filter=%d"),
        Clips.Num()-int32(EWardCue::Pressure),int32(RoomArt.Contains(FName(TEXT("filter")))));
    Ambience->PrimeRoom(MoveTemp(Clips));
    UE_LOG(LogTemp, Display, TEXT("WL round images=%d pages=%d sounds=%d"),
        RoomArt.Num() - int32(RoomArt.Contains(FName(TEXT("filter")))), Pages.Num(), int32(EWardCue::Pressure));
    if (!Weirline::Local::Salvage(*GetWorld())) return;
    for (const TCHAR* Name : {TEXT("plate"),TEXT("filter"),TEXT("crate")})
    {
        const FString File = FPaths::ProjectDir() / TEXT("Local/Salvage") / (FString(Name)+TEXT(".png"));
        const int64 Size = IFileManager::Get().FileSize(*File);
        if (Size < 32 || Size > 500000) continue;
        auto* Icon = FImageUtils::ImportFileAsTexture2D(File);
        if (Icon && Icon->GetSizeX()==192 && Icon->GetSizeY()==192)
        {
            Icon->Filter = TF_Nearest;
            Icon->UpdateResource();
            RoomArt.Add(FName(Name),Icon);
            UE_LOG(LogTemp,Display,TEXT("WL salvage icon=%s"),Name);
        }
    }
}

void AWeirlineYard::Sound(EWardCue Cue) const
{
    Ambience->PlayRoom(Cue);
}
