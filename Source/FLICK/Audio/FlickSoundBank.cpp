#include "Audio/FlickSoundBank.h"
#include "Audio/FlickSoundSynthesis.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

namespace
{
	struct FFlickPcmBank
	{
		TMap<int32, TArray<int16>> Clips;

		FFlickPcmBank()
		{
			if (!Load())
			{
				Clips.Reset();
				UE_LOG(LogTemp, Warning, TEXT("FLICK sound bank missing or invalid. Using procedural fallback cues."));
			}
		}

		bool Load()
		{
			TArray<uint8> Bytes;
			if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("Audio/FLICK.sfx")))
				|| Bytes.Num() < 12 || FMemory::Memcmp(Bytes.GetData(), "FSX1", 4)) return false;
			FMemoryReader In(Bytes);
			In.Seek(4);
			int32 Rate, Count;
			In << Rate << Count;
			if (Rate != FlickSoundSynthesis::SampleRate || Count <= 0 || Count > 256) return false;
			for (int32 I = 0; I < Count; ++I)
			{
				if (In.TotalSize() - In.Tell() < 8) return false;
				int32 Id, N;
				In << Id << N;
				if (Id <= 0 || Clips.Contains(Id) || N <= 0 || N > Rate * 5 || 2 * N > In.TotalSize() - In.Tell())
					return false;
				auto& Samples = Clips.Add(Id);
				Samples.SetNumUninitialized(N);
				In.Serialize(Samples.GetData(), N * 2);
			}
			return !In.IsError() && In.AtEnd();
		}
	};
}

TConstArrayView<int16> FlickSoundBank::Get(int32 Id)
{
	static const FFlickPcmBank Bank;
	if (const auto* Samples = Bank.Clips.Find(Id)) return *Samples;
	return {};
}

float FlickSoundBank::Length(int32 Id)
{
	return float(Get(Id).Num()) / FlickSoundSynthesis::SampleRate;
}

int32 FlickSoundBank::Puck(EFlickPieceArchetype Type)
{
	switch (Type)
	{
	case EFlickPieceArchetype::Heavy: return 102;
	case EFlickPieceArchetype::Toppler: return 103;
	case EFlickPieceArchetype::Bouncer: return 104;
	case EFlickPieceArchetype::Compact: return 105;
	case EFlickPieceArchetype::Blocker: return 106;
	case EFlickPieceArchetype::Slider: return 107;
	case EFlickPieceArchetype::Grippy: return 108;
	case EFlickPieceArchetype::Striker: return 109;
	default: return 101;
	}
}

float FlickSoundBank::ContactStrength(float Impulse, float MassA, float MassB)
{
	// sqrt(2 * normal energy) is independent of which actor reported the hit.
	// An immovable surface has zero inverse mass. Calibrated to 4 kg pucks at 1450 cm/s.
	const float InverseMass = 1.f / FMath::Max(.1f, MassA) + (MassB > 0 ? 1.f / MassB : 0.f);
	const float Drive = Impulse * FMath::Sqrt(InverseMass);
	const float Full = MassB > 0 ? 3500.f : 4800.f;
	return FMath::Clamp((Drive - 75.f) / (Full - 75.f), 0.f, 1.f);
}

TArray<int16> FlickSoundBank::ContactSamples(int32 A, int32 B, float Strength)
{
	const auto First = Get(A);
	const auto Second = B && B != A ? Get(B) : TConstArrayView<int16>();
	TArray<int16> Out;
	if (First.IsEmpty()) return Out;
	// Mix both shells into one centered impact, never double a matching voice.
	// At low energy damp the top end and shorten the resonance.
	const int32 N = FMath::Max(First.Num(), Second.Num());
	const float Energy = FMath::Clamp(Strength, 0.f, 1.f);
	const int32 Count = FMath::RoundToInt(N * (.38f + .62f * Energy));
	const float Brightness = .12f + .88f * Energy;
	float Filtered = 0;
	Out.SetNumUninitialized(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		float X = First.IsValidIndex(I) ? First[I] : 0;
		if (!Second.IsEmpty()) X = .5f * (X + (Second.IsValidIndex(I) ? Second[I] : 0));
		Filtered += Brightness * (X - Filtered);
		const float Fade = FMath::Min(1.f, (Count - I - 1) / 420.f);
		Out[I] = static_cast<int16>(Filtered * Fade);
	}
	return Out;
}
