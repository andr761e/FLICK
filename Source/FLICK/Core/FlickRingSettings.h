#pragma once

#include "Core/FlickVisualSettings.h"
#include "Misc/ConfigCacheIni.h"

namespace FlickRingSettings
{
	inline constexpr int32 PlayerCount = 5;
	inline constexpr int32 FirstAlly = 3;
	inline constexpr const TCHAR* Section = TEXT("FLICK.PlayerRings");

	struct FStyle
	{
		int32 Color = INDEX_NONE;
		int32 Width = 0;
		int32 Pattern = 0;
	};

	inline FStyle* Styles()
	{
		static FStyle Values[PlayerCount];
		static bool Loaded = false;
		if (!Loaded && GConfig && !GGameUserSettingsIni.IsEmpty())
		{
			for (int32 Index = 0; Index < PlayerCount; ++Index)
			{
				auto& Style = Values[Index];
				GConfig->GetInt(Section,*FString::Printf(TEXT("Color%d"),Index),Style.Color,GGameUserSettingsIni);
				GConfig->GetInt(Section,*FString::Printf(TEXT("Width%d"),Index),Style.Width,GGameUserSettingsIni);
				GConfig->GetInt(Section,*FString::Printf(TEXT("Pattern%d"),Index),Style.Pattern,GGameUserSettingsIni);
				Style.Color = FMath::Clamp(Style.Color, INDEX_NONE, FlickVisualSettings::OpponentRingColorCount-1);
				Style.Width = FMath::Clamp(Style.Width,0,3);
				Style.Pattern = FMath::Clamp(Style.Pattern,0,3);
			}
			Loaded = true;
		}
		return Values;
	}

	inline FStyle Get(int32 Index)
	{
		return Index >= 0 && Index < PlayerCount ? Styles()[Index] : FStyle{};
	}

	inline void Save(int32 Index, FStyle Style)
	{
		check(Index >= 0 && Index < PlayerCount);
		Styles()[Index] = Style;
		GConfig->SetInt(Section,*FString::Printf(TEXT("Color%d"),Index),Style.Color,GGameUserSettingsIni);
		GConfig->SetInt(Section,*FString::Printf(TEXT("Width%d"),Index),Style.Width,GGameUserSettingsIni);
		GConfig->SetInt(Section,*FString::Printf(TEXT("Pattern%d"),Index),Style.Pattern,GGameUserSettingsIni);
		GConfig->Flush(false,GGameUserSettingsIni);
	}
}
