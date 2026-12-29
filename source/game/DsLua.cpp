#include "DsLua.h"

static const TCHAR* DsOps[6][6] = { { TEXT("or") }, { TEXT("and") }, { TEXT("<"), TEXT(">"), TEXT("<="), TEXT(">="), TEXT("=="), TEXT("~=") }, { TEXT("..") }, { TEXT("+"), TEXT("-") }, { TEXT("*"), TEXT("/"), TEXT("%") } };

bool FDsLua::Load(const FString& T)
{
	const int32 N = T.Len(); int32 i = 0;
	while (i < N)
	{
		const TCHAR c = T[i];
		if (FChar::IsWhitespace(c) || c == ';') { ++i; continue; }
		if (c == '-' && i + 1 < N && T[i + 1] == '-') { while (i < N && T[i] != '\n') ++i; continue; }
		if (FChar::IsAlpha(c) || c == '_') { int32 j = i; while (j < N && (FChar::IsAlnum(T[j]) || T[j] == '_')) ++j; Tok(1, T.Mid(i, j - i)); i = j; continue; }
		if (FChar::IsDigit(c) || (c == '.' && i + 1 < N && FChar::IsDigit(T[i + 1]))) { int32 j = i; while (j < N && (FChar::IsDigit(T[j]) || T[j] == '.')) ++j; const FString S = T.Mid(i, j - i); Tok(2, S, FCString::Atod(*S)); i = j; continue; }
		if (c == '"' || c == '\'') { int32 j = i + 1; while (j < N && T[j] != c) ++j; Tok(3, T.Mid(i + 1, j - i - 1)); i = j + 1; continue; }
		const FString Two = T.Mid(i, 2);
		if (Two == TEXT("==") || Two == TEXT("~=") || Two == TEXT("<=") || Two == TEXT(">=") || Two == TEXT("..")) { Tok(4, Two); i += 2; continue; }
		Tok(4, T.Mid(i, 1)); ++i;
	}
	Tok(0, TEXT("<end>"));
	TArray<int32> Main; Block(Main);
	if (Error.IsEmpty() && Toks[P].K != 0) Error = FString::Printf(TEXT("stopped at '%s' (token %d)"), *Toks[P].S, P);
	if (!Error.IsEmpty()) return false;
	FScope S; FDsVal R; Run(Main, S, R);
	return true;
}

void FDsLua::Block(TArray<int32>& Out)
{
	while (Error.IsEmpty() && Toks[P].K != 0 && !Is(TEXT("end")) && !Is(TEXT("else")) && !Is(TEXT("elseif"))) { const int32 S = Stat(); if (S >= 0) Out.Add(S); }
}

int32 FDsLua::FuncBody()
{
	FFunc F; Need(TEXT("("));
	while (Error.IsEmpty() && !Is(TEXT(")"))) { F.Params.Add(Toks[P++].S); if (!Take(TEXT(","))) break; }
	Need(TEXT(")")); Block(F.Body); Need(TEXT("end"));
	return All.Add(MoveTemp(F));
}

int32 FDsLua::Stat()
{
	if (Take(TEXT("function"))) { const FString Name = Toks[P++].S; const int32 F = FuncBody(); Funcs.Add(Name, F); return -1; }
	if (Take(TEXT("local")))
	{
		TArray<FString> Names; do { Names.Add(Toks[P++].S); } while (Take(TEXT(",")));
		TArray<int32> V; if (Take(TEXT("="))) do { V.Add(Expr()); } while (Take(TEXT(",")));
		const int32 I = New(20); Nodes[I].Names = Names; Nodes[I].C = V; return I;
	}
	if (Take(TEXT("if")))
	{
		TArray<int32> C, D;
		do { C.Add(Expr()); Need(TEXT("then")); TArray<int32> B; Block(B); const int32 I = New(25); Nodes[I].C = B; D.Add(I); } while (Take(TEXT("elseif")));
		if (Take(TEXT("else"))) { TArray<int32> B; Block(B); const int32 I = New(25); Nodes[I].C = B; D.Add(I); }
		Need(TEXT("end")); const int32 I = New(22); Nodes[I].C = C; Nodes[I].D = D; return I;
	}
	if (bLoops && Take(TEXT("for")))
	{
		TArray<FString> Names; do { Names.Add(Toks[P++].S); } while (Take(TEXT(",")));
		TArray<int32> C, B; const bool bIn = Take(TEXT("in")); if (!bIn) Need(TEXT("="));
		do { C.Add(Expr()); } while (Take(TEXT(","))); Need(TEXT("do")); Block(B); Need(TEXT("end"));
		const int32 I = New(bIn ? 27 : 26); Nodes[I].Names = Names; Nodes[I].C = C; Nodes[I].D = B; return I;
	}
	if (bLoops && Take(TEXT("while"))) { const int32 C = Expr(); TArray<int32> B; Need(TEXT("do")); Block(B); Need(TEXT("end")); const int32 I = New(28); Nodes[I].C = { C }; Nodes[I].D = B; return I; }
	if (bLoops && Take(TEXT("break"))) return New(29);
	if (Take(TEXT("for")))
	{

		int32 Deep = 1; while (Toks[P].K != 0 && Deep > 0) { if (Is(TEXT("function")) || Is(TEXT("if")) || Is(TEXT("do"))) ++Deep; if (Is(TEXT("do")) && Deep == 2) --Deep; if (Is(TEXT("end"))) --Deep; ++P; } return -1;
	}
	if (Take(TEXT("return")))
	{
		int32 V = -1; if (!Is(TEXT("end")) && !Is(TEXT("else")) && !Is(TEXT("elseif")) && Toks[P].K != 0) V = Expr();
		const int32 I = New(23); if (V >= 0) Nodes[I].C.Add(V); return I;
	}
	const int32 E = Expr();
	if (Take(TEXT("="))) { const int32 V = Expr(); const FString Name = Nodes[E].S; const int32 I = New(21, Name); Nodes[I].C.Add(V); if (Nodes[E].K == 14) Nodes[I].D.Add(E); return I; }
	const int32 I = New(24); Nodes[I].C.Add(E); return I;
}

int32 FDsLua::Expr(int32 Level)
{
	if (Level > 5) return Unary();
	int32 A = Expr(Level + 1);
	for (bool bGo = true; bGo && Error.IsEmpty();)
	{
		bGo = false;
		for (const TCHAR* O : DsOps[Level]) if (O && Is(O)) { ++P; const int32 B = Expr(Level + 1); const int32 I = New(9, O); Nodes[I].C = { A, B }; A = I; bGo = true; break; }
	}
	return A;
}

int32 FDsLua::Unary()
{
	if (Take(TEXT("not"))) { const int32 A = Unary(); const int32 I = New(10); Nodes[I].C.Add(A); return I; }
	if (Take(TEXT("-"))) { const int32 A = Unary(); const int32 I = New(11); Nodes[I].C.Add(A); return I; }
	return Primary();
}

int32 FDsLua::Primary()
{
	const FTok T = Toks[P]; if (T.K != 0) ++P; int32 A;
	if (T.K == 2) return New(1, FString(), T.N);
	if (T.K == 3) return New(2, T.S);
	if (T.K == 4 && T.S == TEXT("(")) { A = Expr(); Need(TEXT(")")); return A; }
	if (T.K == 4 && T.S == TEXT("{"))
	{
		TArray<int32> C, D; TArray<FString> Names;
		while (Error.IsEmpty() && !Is(TEXT("}")))
		{

			int32 At = -1; if (Take(TEXT("["))) { At = Expr(); Need(TEXT("]")); Need(TEXT("=")); }
			FString Key; if (At < 0 && Toks[P].K == 1 && Toks[P + 1].K == 4 && Toks[P + 1].S == TEXT("=")) { Key = Toks[P].S; P += 2; }
			C.Add(Expr()); D.Add(At); Names.Add(Key); if (!Take(TEXT(",")) ) break;
		}
		Need(TEXT("}")); A = New(13); Nodes[A].C = C; Nodes[A].D = D; Nodes[A].Names = Names; return A;
	}
	if (T.K != 1) { if (Error.IsEmpty()) Error = FString::Printf(TEXT("unexpected '%s' (token %d)"), *T.S, P - 1); return New(3); }
	if (T.S == TEXT("nil")) return New(3);
	if (T.S == TEXT("true")) return New(4);
	if (T.S == TEXT("false")) return New(5);
	if (T.S == TEXT("function")) { const int32 F = FuncBody(); return New(12, FString(), F); }
	A = New(6, T.S);
	for (;;)
	{
		if (Take(TEXT("."))) { const FString Full = Nodes[A].S + TEXT(".") + Toks[P++].S; A = New(6, Full); continue; }
		if (Take(TEXT("["))) { const int32 K = Expr(); Need(TEXT("]")); const int32 I = New(14); Nodes[I].C = { A, K }; A = I; continue; }
		FString M; const bool bM = Take(TEXT(":")); if (bM) M = Toks[P++].S;
		if (!Take(TEXT("("))) break;
		TArray<int32> Args; while (Error.IsEmpty() && !Is(TEXT(")"))) { Args.Add(Expr()); if (!Take(TEXT(","))) break; }
		Need(TEXT(")"));
		const FString Name = bM ? M : Nodes[A].S; const int32 I = New(bM ? 8 : 7, Name); Nodes[I].C = Args; if (bM) Nodes[I].D.Add(A); A = I;
	}
	return A;
}

FDsVal FDsLua::Eval(int32 I, FScope& S)
{
	const FNode& Nd = Nodes[I];
	switch (Nd.K)
	{
	case 1: return FDsVal(Nd.N);
	case 2: { FDsVal V; V.T = FDsVal::Str; V.S = Nd.S; return V; }
	case 4: return FDsVal(true);
	case 5: return FDsVal(false);
	case 6:
	{
		for (int32 j = S.L.Num() - 1; j >= 0; --j) if (S.L[j].Key.Equals(Nd.S)) return S.L[j].Value;
		if (const FDsVal* G = Globals.Find(Nd.S)) return *G;
		return FDsVal();
	}
	case 13:
	{
		FDsVal V; V.T = FDsVal::Tab; V.Tb = MakeShared<FDsTab>(); const TArray<int32> C = Nd.C, D = Nd.D; const TArray<FString> Names = Nd.Names;
		for (int32 j = 0; j < C.Num(); ++j) { const FDsVal X = Eval(C[j], S); if (D[j] >= 0) PutAt(V, Eval(D[j], S), X); else if (Names[j].IsEmpty()) V.Tb->A.Add(X); else V.Tb->H.Add(Names[j], X); }
		return V;
	}
	case 14: { const int32 X = Nd.C[0], Y = Nd.C[1]; return Get(Eval(X, S), Eval(Y, S)); }
	case 7: case 8:
	{
		TArray<FDsVal> A; for (int32 C : Nd.C) A.Add(Eval(C, S));
		if (Nd.K == 7) return Invoke(Nd.S, A);
		const FDsVal O = Eval(Nd.D[0], S);
		return Host ? Host(O.I(), Nd.S, A) : FDsVal();
	}
	case 9:
	{
		const FString& O = Nd.S; const int32 L = Nd.C[0], R = Nd.C[1];
		const FDsVal A = Eval(L, S);
		if (O == TEXT("and")) return A.True() ? Eval(R, S) : A;
		if (O == TEXT("or")) return A.True() ? A : Eval(R, S);
		const FDsVal B = Eval(R, S);
		if (O == TEXT("..")) { FDsVal V; V.T = FDsVal::Str; auto W = [](const FDsVal& X) { return X.T == FDsVal::Str ? X.S : X.T == FDsVal::Num ? (X.N == FMath::RoundToDouble(X.N) ? FString::Printf(TEXT("%lld"), (long long)X.N) : FString::SanitizeFloat(X.N)) : FString(); }; V.S = W(A) + W(B); return V; }
		if (O == TEXT("%")) return FDsVal(B.N != 0 ? FMath::Fmod(A.N, B.N) : 0.0);
		if (O == TEXT("==") || O == TEXT("~=")) { const bool bE = A.T == B.T && A.N == B.N && A.S.Equals(B.S); return FDsVal((O[0] == '=') == bE); }
		if (O == TEXT("<")) return FDsVal(A.N < B.N);
		if (O == TEXT(">")) return FDsVal(A.N > B.N);
		if (O == TEXT("<=")) return FDsVal(A.N <= B.N);
		if (O == TEXT(">=")) return FDsVal(A.N >= B.N);
		if (O == TEXT("+")) return FDsVal(A.N + B.N);
		if (O == TEXT("-")) return FDsVal(A.N - B.N);
		if (O == TEXT("*")) return FDsVal(A.N * B.N);
		if (O == TEXT("/")) return FDsVal(B.N != 0 ? A.N / B.N : 0.0);
		return FDsVal();
	}
	case 10: return FDsVal(!Eval(Nd.C[0], S).True());
	case 11: return FDsVal(-Eval(Nd.C[0], S).N);
	case 12: return FDsVal::Make(FDsVal::Func, Nd.N);
	}
	return FDsVal();
}

bool FDsLua::Run(const TArray<int32>& B, FScope& S, FDsVal& Ret)
{
	const int32 Mark = S.L.Num(); bool bRet = false;
	for (int32 I : B)
	{
		const FNode& N = Nodes[I];
		if (N.K == 20) { TArray<FDsVal> V; for (int32 C : N.C) V.Add(Eval(C, S)); for (int32 j = 0; j < N.Names.Num(); ++j) S.L.Emplace(N.Names[j], V.IsValidIndex(j) ? V[j] : FDsVal()); }
		else if (N.K == 21)
		{
			if (N.D.Num()) { const int32 X = Nodes[N.D[0]].C[0], Y = Nodes[N.D[0]].C[1], Z = N.C[0]; const FDsVal T = Eval(X, S), K = Eval(Y, S); PutAt(T, K, Eval(Z, S)); continue; }
			const FDsVal V = Eval(N.C[0], S); bool bL = false;
			for (int32 j = S.L.Num() - 1; j >= 0 && !bL; --j) if (S.L[j].Key.Equals(N.S)) { S.L[j].Value = V; bL = true; }
			if (!bL) Globals.Add(N.S, V);
		}
		else if (N.K == 22)
		{
			int32 j = 0; for (; j < N.C.Num(); ++j) if (Eval(N.C[j], S).True()) break;
			if (N.D.IsValidIndex(j) && Run(Nodes[N.D[j]].C, S, Ret)) { bRet = true; break; }
			if (bBreak) break;
		}
		else if (N.K == 26)
		{
			const double A = Eval(N.C[0], S).N, Z = Eval(N.C[1], S).N, St = N.C.IsValidIndex(2) ? Eval(N.C[2], S).N : 1; const int32 At = S.L.Num(); int32 Guard = 0;
			for (double X = A; St > 0 ? X <= Z : X >= Z; X += St) { if (++Guard > 100000 || St == 0) break; S.L.SetNum(At); S.L.Emplace(N.Names[0], FDsVal(X)); if (Run(N.D, S, Ret)) { bRet = true; break; } if (bBreak) { bBreak = false; break; } }
			S.L.SetNum(At); if (bRet) break;
		}
		else if (N.K == 27)
		{
			const FDsVal T = Eval(N.C[0], S); const int32 At = S.L.Num(); if (!T.Tb) continue; const FDsTab Copy = *T.Tb;
			for (int32 j = 0; j < Copy.A.Num() && !bRet; ++j) { if (Copy.A[j].T == FDsVal::Nil) continue; S.L.SetNum(At); S.L.Emplace(N.Names[0], FDsVal((double)(j + 1))); if (N.Names.IsValidIndex(1)) S.L.Emplace(N.Names[1], Copy.A[j]); if (Run(N.D, S, Ret)) bRet = true; if (bBreak) { bBreak = false; break; } }
			S.L.SetNum(At); if (bRet) break;
		}
		else if (N.K == 28) { int32 Guard = 0; while (++Guard < 100000 && Eval(N.C[0], S).True()) { if (Run(N.D, S, Ret)) { bRet = true; break; } if (bBreak) { bBreak = false; break; } } if (bRet) break; }
		else if (N.K == 29) { bBreak = true; break; }
		else if (N.K == 23) { if (N.C.Num()) Ret = Eval(N.C[0], S); bRet = true; break; }
		else if (N.K == 24) Eval(N.C[0], S);
	}
	S.L.SetNum(Mark); return bRet;
}

FDsVal FDsLua::CallF(int32 F, const TArray<FDsVal>& A)
{
	if (Depth > 40) return FDsVal();
	++Depth; FScope S; FDsVal R; for (int32 j = 0; j < All[F].Params.Num(); ++j) S.L.Emplace(All[F].Params[j], A.IsValidIndex(j) ? A[j] : FDsVal());
	Run(All[F].Body, S, R); --Depth; return R;
}

FDsVal FDsLua::Invoke(const FString& Name, const TArray<FDsVal>& A)
{
	if (Own && Own(Name, A)) return FDsVal();
	if (const int32* F = Funcs.Find(Name)) return CallF(*F, A);
	if (Name == TEXT("pairs") || Name == TEXT("ipairs")) return A.Num() ? A[0] : FDsVal();
	if (Name == TEXT("table.getn")) return FDsVal((double)(A.Num() && A[0].Tb ? A[0].Tb->A.Num() : 0));
	if (Name == TEXT("table.insert") && A.Num() > 1 && A[0].Tb) { if (A.Num() > 2) A[0].Tb->A.Insert(A[2], FMath::Clamp(A[1].I() - 1, 0, A[0].Tb->A.Num())); else A[0].Tb->A.Add(A[1]); return FDsVal(); }
	if (Name == TEXT("table.remove") && A.Num() && A[0].Tb && A[0].Tb->A.Num()) { const int32 K = A.Num() > 1 ? A[1].I() - 1 : A[0].Tb->A.Num() - 1; if (!A[0].Tb->A.IsValidIndex(K)) return FDsVal(); const FDsVal V = A[0].Tb->A[K]; A[0].Tb->A.RemoveAt(K); return V; }
	if (Name == TEXT("REGISTER_GOAL") && A.Num() > 1) { Goals.Add(A[0].I(), A[1].S); return FDsVal(); }
	if (Name == TEXT("os.clock")) return FDsVal(FPlatformTime::Seconds());
	if (Name == TEXT("math.floor") && A.Num()) return FDsVal((double)FMath::FloorToDouble(A[0].N));
	if (Name == TEXT("math.mod") && A.Num() > 1) return FDsVal((double)FMath::Fmod(A[0].N, A[1].N));
	return FDsVal();
}

FDsVal FDsLua::Call(const FString& Name, const TArray<FDsVal>& A) { const int32* F = Funcs.Find(Name); return F ? CallF(*F, A) : FDsVal(); }

FDsVal FDsLua::Get(const FDsVal& T, const FDsVal& K) const
{
	if (!T.Tb) return FDsVal();
	if (K.T == FDsVal::Str) { const FDsVal* V = T.Tb->H.Find(K.S); return V ? *V : FDsVal(); }
	return T.Tb->A.IsValidIndex(K.I() - 1) ? T.Tb->A[K.I() - 1] : FDsVal();
}

void FDsLua::PutAt(const FDsVal& T, const FDsVal& K, const FDsVal& V)
{
	if (!T.Tb) return; if (K.T == FDsVal::Str) { T.Tb->H.Add(K.S, V); return; }
	const int32 I = K.I() - 1; if (I < 0 || I > 100000) return; if (I >= T.Tb->A.Num()) T.Tb->A.SetNum(I + 1); T.Tb->A[I] = V;
}
