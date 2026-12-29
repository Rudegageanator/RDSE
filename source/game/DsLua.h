#pragma once
#include "CoreMinimal.h"

struct FDsTab;
struct FDsVal
{
	enum ET : uint8 { Nil, Bool, Num, Str, Func, Obj, Tab } T = Nil;
	double N = 0; FString S; TSharedPtr<FDsTab> Tb;
	FDsVal() {}
	FDsVal(double V) : T(Num), N(V) {}
	FDsVal(bool V) : T(Bool), N(V ? 1 : 0) {}
	static FDsVal Make(ET InT, double V) { FDsVal R; R.T = InT; R.N = V; return R; }
	bool True() const { return !(T == Nil || (T == Bool && N == 0)); }
	int32 I() const { return (int32)N; }
};

struct FDsTab { TArray<FDsVal> A; TMap<FString, FDsVal> H; };

class FDsLua
{
public:

	typedef TFunction<FDsVal(int32 Obj, const FString& Method, const TArray<FDsVal>& Args)> FHost;
	FHost Host;
	TFunction<bool(const FString& Name, const TArray<FDsVal>& Args)> Own;
	TMap<int32, FString> Goals;
	  bool bLoops = false;
	bool Load(const FString& Text);
	void Put(const FString& Name, const FDsVal& V) { Globals.Add(Name, V); }
	const TMap<FString, FDsVal>& Vars() const { return Globals; }
	const FDsVal* Global(const FString& Name) const { return Globals.Find(Name); }
	bool Has(const FString& Name) const { return Funcs.Contains(Name); }
	FDsVal Call(const FString& Name, const TArray<FDsVal>& Args);
	FString Error;
private:
	struct FNode { uint8 K = 0; FString S; double N = 0; TArray<int32> C; TArray<int32> D; TArray<FString> Names; };
	struct FTok { uint8 K = 0; FString S; double N = 0; };
	struct FFunc { TArray<FString> Params; TArray<int32> Body; };
	struct FScope { TArray<TPair<FString, FDsVal>> L; };
	FDsVal Get(const FDsVal& T, const FDsVal& K) const; void PutAt(const FDsVal& T, const FDsVal& K, const FDsVal& V); bool bBreak = false;
	TArray<FTok> Toks; int32 P = 0; TArray<FNode> Nodes; TArray<FFunc> All; TMap<FString, int32> Funcs; TMap<FString, FDsVal> Globals; int32 Depth = 0;
	void Tok(uint8 K, const FString& S, double N = 0) { FTok T; T.K = K; T.S = S; T.N = N; Toks.Add(T); }
	bool Is(const TCHAR* S) const { return Toks[P].K != 3 && Toks[P].S.Equals(S); }
	bool Take(const TCHAR* S) { if (Is(S)) { ++P; return true; } return false; }
	void Need(const TCHAR* S) { if (!Take(S) && Error.IsEmpty()) Error = FString::Printf(TEXT("expected %s near '%s' (token %d)"), S, *Toks[P].S, P); }
	int32 New(uint8 K, const FString& S = FString(), double N = 0) { const int32 I = Nodes.AddDefaulted(); Nodes[I].K = K; Nodes[I].S = S; Nodes[I].N = N; return I; }
	void Block(TArray<int32>& Out); int32 Stat(); int32 Expr(int32 Level = 0); int32 Unary(); int32 Primary(); int32 FuncBody();
	FDsVal Eval(int32 I, FScope& S); bool Run(const TArray<int32>& B, FScope& S, FDsVal& Ret); FDsVal Invoke(const FString& Name, const TArray<FDsVal>& A); FDsVal CallF(int32 F, const TArray<FDsVal>& A);
};
