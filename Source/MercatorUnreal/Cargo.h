#pragma once

#include "CoreMinimal.h"

/** The goods of mercator, in the order of its GoodType. */
namespace MercatorGoods
{
	inline constexpr int32 Num = 4;
	inline const TCHAR* const Names[Num] = {TEXT("Food"), TEXT("Medicine"), TEXT("Media"), TEXT("Electronics")};
}

/** The 20 places for containers under the beam of a ship. Every container that is drawn is one container of cargo. */
struct FCargoHold
{
	static constexpr int32 Columns = 10;
	static constexpr int32 Size = 20;

	/** The good in every place. Filled from the front, the upper row first, because the lower row hangs on the upper one. */
	TArray<int32> Places;

	bool Put(int32 Good)
	{
		if (Places.Num() >= Size)
			return false;
		Places.Add(Good);
		return true;
	}

	/** Takes the last container off, INDEX_NONE if there is none. */
	int32 Take() { return Places.IsEmpty() ? INDEX_NONE : Places.Pop(); }

	int32 Count(int32 Good) const
	{
		int32 N = 0;
		for (int32 G : Places)
			N += G == Good;
		return N;
	}
};

/** One visit at a dock: first everything is unloaded, then the order is loaded, one container per step. */
struct FCargoExchange
{
	bool bUnloading = true;
	int32 Good = INDEX_NONE;
	int32 Wanted = 0;

	/** Moves one container between hold and stock. False if there is nothing left to do. */
	bool Step(FCargoHold& Hold, TArray<int32>& Stock)
	{
		if (bUnloading)
		{
			const int32 G = Hold.Take();
			if (G != INDEX_NONE)
			{
				++Stock[G];
				return true;
			}
			bUnloading = false;
		}
		if (Wanted <= 0 || !Stock.IsValidIndex(Good) || Stock[Good] <= 0 || !Hold.Put(Good))
			return false;
		--Stock[Good];
		--Wanted;
		return true;
	}
};
