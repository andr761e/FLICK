#pragma once

#include "CoreMinimal.h"
#include "Core/FlickTypes.h"

// IDs in Tools/Bake-FlickSoundBank.py. Zero means no sample.
namespace FlickSoundBank
{
	constexpr int32 Switch = 201, Raise = 202, Lower = 203, Barrier = 204, RingOut = 206;
	constexpr int32 Rail = 302, Pocket = 304;
	constexpr int32 FirstTrail = 401, FirstSpawn = 501, FirstKnockout = 601;
	constexpr int32 Select = 702, Equip = 703, MatchFound = 705, Promotion = 707, Challenge = 708, Victory = 709;
	constexpr int32 LeadIn = 1000;
	int32 Puck(EFlickPieceArchetype Type);
	TConstArrayView<int16> Get(int32 Id);
	float Length(int32 Id);

	// Normal impulse in kg cm/s. A grazing hit sheds little normal energy.
	float ContactStrength(float Impulse, float MassA, float MassB);
	TArray<int16> ContactSamples(int32 A, int32 B, float Strength);
}
