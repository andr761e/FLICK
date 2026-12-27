#include "Audio/FlickSoundMix.h"
#include "Audio/FlickSoundBank.h"
#include "Misc/ConfigCacheIni.h"

namespace FlickSoundMix
{
	constexpr const TCHAR* Keys[] = {
		TEXT("Trails"), TEXT("Spawns"), TEXT("Knockouts"), TEXT("Launch"), TEXT("Contacts"),
		TEXT("Switches"), TEXT("Barriers"), TEXT("RingOut"), TEXT("Rails"), TEXT("Pockets"), TEXT("Results"),
		TEXT("Menu"), TEXT("Equip"), TEXT("MatchFound"), TEXT("Turns"), TEXT("OwnTurn"),
		TEXT("TeamPing"), TEXT("Promotion"), TEXT("Challenge")
	};
	static_assert(UE_ARRAY_COUNT(Keys) == int32(EGroup::Count));
	constexpr auto EnabledSection = TEXT("FLICK.AudioEnabled");
	constexpr auto VolumeSection = TEXT("FLICK.CosmeticVolume");

	FMix::FMix(const FString& Ini) : Filename(Ini)
	{
		for (int32 I = 0; I < int32(EGroup::Count); ++I)
		{
			Active[I] = true;
			GConfig->GetBool(EnabledSection, Keys[I], Active[I], Filename);
			float LevelValue = .8f;
			if (I <= int32(EGroup::Knockouts))
				GConfig->GetFloat(VolumeSection, Keys[I], LevelValue, Filename);
			Levels[I] = FMath::IsFinite(LevelValue) ? FMath::Clamp(LevelValue, 0.f, 1.f) : .8f;
		}
	}

	FMix& Local()
	{
		static FMix Mix(GGameUserSettingsIni);
		return Mix;
	}

	float FMix::Gain(EGroup Group) const
	{
		if (!Enabled(Group)) return 0.f;
		// 80% defaults leave room to boost the authored mix further.
		switch (Group)
		{
		case EGroup::Trails: return 2.8f * Level(Group);
		case EGroup::Spawns: return 2.2f * Level(Group);
		case EGroup::Knockouts: return 2.1f * Level(Group);
		default: return 1.f;
		}
	}

	void FMix::SetEnabled(EGroup Group, bool bEnabled)
	{
		if (Enabled(Group) == bEnabled) return;
		Active[int32(Group)] = bEnabled;
		GConfig->SetBool(EnabledSection, Keys[int32(Group)], bEnabled, Filename);
		GConfig->Flush(false, Filename);
	}

	void FMix::SetLevel(EGroup Group, float Value)
	{
		if (Group > EGroup::Knockouts || !FMath::IsFinite(Value)) return;
		Value = FMath::Clamp(Value, 0.f, 1.f);
		if (Value == Level(Group)) return;
		Levels[int32(Group)] = Value;
		GConfig->SetFloat(VolumeSection, Keys[int32(Group)], Value, Filename);
		GConfig->Flush(false, Filename);
	}

	EGroup SampleGroup(int32 Id)
	{
		using namespace FlickSoundBank;
		if (Id >= LeadIn) Id -= LeadIn;
		if (Id >= FirstKnockout && Id < 700) return EGroup::Knockouts;
		if (Id >= FirstSpawn && Id < 600) return EGroup::Spawns;
		if (Id >= FirstTrail && Id < 500) return EGroup::Trails;
		switch (Id)
		{
		case Switch: return EGroup::Switches;
		case Raise: case Lower: case Barrier: return EGroup::Barriers;
		case RingOut: return EGroup::RingOut;
		case Rail: return EGroup::Rails;
		case Pocket: return EGroup::Pockets;
		case Select: return EGroup::Menu;
		case Equip: return EGroup::Equip;
		case MatchFound: return EGroup::MatchFound;
		case Promotion: return EGroup::Promotion;
		case Challenge: return EGroup::Challenge;
		case Victory: return EGroup::Results;
		default: return EGroup::Contacts;
		}
	}

	EGroup GeneratedGroup(EFlickGeneratedSoundKind Kind)
	{
		using K = EFlickGeneratedSoundKind;
		switch (Kind)
		{
		case K::UiNavigate: case K::UiConfirm: return EGroup::Menu;
		case K::Launch: return EGroup::Launch;
		case K::RingOut: return EGroup::RingOut;
		case K::Turn: return EGroup::Turns;
		case K::RoundWin: case K::MatchWin: return EGroup::Results;
		case K::Switch: return EGroup::Switches;
		case K::Divider: return EGroup::Barriers;
		case K::Pocket: return EGroup::Pockets;
		case K::TeamPing: return EGroup::TeamPing;
		case K::OwnTurn: return EGroup::OwnTurn;
		default: return EGroup::Contacts;
		}
	}
}

