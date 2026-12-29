#pragma once
#include "CoreMinimal.h"

struct FDsFlags
{
	  static inline int32 World = 0;
	static bool Own(int32 F) { return (F >= 0 && F < 3200) || (F >= 8192 && F < 12288); } static int32 Key(int32 F, int32 W) { return Own(F) && W >= 1 && W <= 8 ? 2000000 + 100000 * W + F : F; }
	bool Contains(int32 F) const { return Set.Contains(Key(F, World)); } void Add(int32 F) { Set.Add(Key(F, World)); } void Remove(int32 F) { Set.Remove(Key(F, World)); }
	  void Put(int32 W, int32 F, bool b) { if (b) Set.Add(Key(F, W)); else Set.Remove(Key(F, W)); }
	  void Append(const TArray<int32>& A) { for (const int32 F : A) if (Own(F)) for (int32 W = 1; W <= 8; ++W) Set.Add(Key(F, W)); else Set.Add(F); }
	TArray<int32> Array() const { return Set.Array(); } int32 Num() const { return Set.Num(); } void Empty() { Set.Empty(); } auto begin() const { return Set.begin(); } auto end() const { return Set.end(); }
private: TSet<int32> Set;
};
