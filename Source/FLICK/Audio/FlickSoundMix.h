#pragma once

#include "CoreMinimal.h"
#include "Audio/FlickSoundSynthesis.h"

namespace FlickSoundMix
{
	enum class EGroup : uint8
	{
		Trails, Spawns, Knockouts, Launch, Contacts, Switches, Barriers, RingOut, Rails, Pockets, Results,
		Menu, Equip, MatchFound, Turns, OwnTurn, TeamPing, Promotion, Challenge, Count
	};

	// Per-machine mix. Only resolved at playback, never on a sending peer.
	struct FMix
	{
		explicit FMix(const FString& Ini);
		bool Enabled(EGroup Group) const { return Active[int32(Group)]; }
		float Level(EGroup Group) const { return Levels[int32(Group)]; }
		float Gain(EGroup Group) const;
		void SetEnabled(EGroup Group, bool bEnabled);
		void SetLevel(EGroup Group, float Value);
	private:
		FString Filename;
		bool Active[int32(EGroup::Count)];
		float Levels[int32(EGroup::Count)];
	};
	FMix& Local();
	EGroup SampleGroup(int32 Id);
	EGroup GeneratedGroup(EFlickGeneratedSoundKind Kind);
}

