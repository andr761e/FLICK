#pragma once

#include "CoreMinimal.h"

namespace FlickWave
{
	enum class EField { Pressure = 1, Spiral, Plasma };

	// Reuse the ring draw section. Only this quad uses the extended U range
	// decoded by FlickWave.hlsl. Time is supplied by the existing mask scalar.
	template<typename TBatch>
	void Append(TBatch& Rings, EField Field, float Radius, FLinearColor Color)
	{
		const int32 Start = Rings.UVs.Num();
		Rings.Quad(FVector(0,0,3), FVector::ForwardVector, FVector::RightVector, Radius, Radius, Color);
		for (int32 I = Start; I < Rings.UVs.Num(); ++I)
			Rings.UVs[I].X += 2 * static_cast<int32>(Field);
	}
}
