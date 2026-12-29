#pragma once
#include "CoreMinimal.h"
#include "EngineUtils.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "UObject/UObjectHash.h"

template<class T> class TDsEach
{
public:
	explicit TDsEach(const UWorld* In)
	{
		TArray<UObject*> O; GetObjectsOfClass(T::StaticClass(), O, true, RF_ClassDefaultObject, EInternalObjectFlags::Garbage); L.Reserve(O.Num());
		for (UObject* X : O) { T* A = static_cast<T*>(X); const ULevel* Lv = A->GetLevel(); if (Lv && Lv->OwningWorld == In && ((Lv->bIsVisible && !Lv->bIsBeingRemoved) || Lv->bIsAssociatingLevel || Lv->bIsDisassociatingLevel)) L.Add(A); }

		if (L.Num() > 1) L.Sort([](const T& A, const T& B) { return A.GetUniqueID() < B.GetUniqueID(); });
		Skip();
	}
	explicit operator bool() const { return I < L.Num(); }
	void operator++() { ++I; Skip(); }
	T* operator*() const { return L[I]; }
	T* operator->() const { return L[I]; }
private:
	void Skip() { while (I < L.Num() && !IsValid(L[I])) ++I; }
	TArray<T*, TInlineAllocator<32>> L; int32 I = 0;
};
#define DS_EACH(X) template<> class TActorIterator<X> : public TDsEach<X> { public: explicit TActorIterator(const UWorld* In) : TDsEach<X>(In) {} }
