#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsQuads.h"
#include "DsDust.h"
#include "DsEach.h"
#include "DsField.generated.h"
class UProceduralMeshComponent; class UInstancedStaticMeshComponent; class UPointLightComponent; class USkeletalMeshComponent; class UMaterialInstanceDynamic;

class UTexture2D;
UCLASS()
class NEXUSUE_API ADsField : public AActor
{
	GENERATED_BODY()
public:
	ADsField(); void Init(const FString& Map); virtual void Tick(float Dt) override;   void Anew(); FString Count() const;

	static float Self;   static bool bSelfSet; static float Lit; static float Cap;   static float Within; static int32 Shown;   static float Grow;
	struct FKey { float T, W, H, Op; FVector3f Rgb, Move; };
	struct FEm {   float Kp = -0.45f; int32 Tx = 1; float Kn() const { return Kp * (Tx <= 0 ? 0.99375f : Tx == 1 ? 0.9875f : Tx == 2 ? 0.975f : 0.95f);   } float Bulge() const { return Tx <= 0 ? 0.90625f : Tx == 1 ? 0.8125f : Tx == 2 ? 0.625f : 0.f;   } void Shade(const FString& Set, const TArray<FString>& Row);   int32 Join = 0; FString Tex2; float Win[10] = {}; bool Two() const { return Join > 0 && Lay != 3 && Lay != 4; } void Second(uint64 Key);   int32 Turn = -1; void Third(uint64 Key); int32 Gale = -1; void Fourth(uint64 Key);
		TArray<FVector3f> Bolt; int32 BoltN = 0; float BoltStep = 0, BoltOff = 0, BoltBow = 0;
		FString Tex; int32 Cols = 1, Rows = 1, N = 0; bool bLit = false, bFace = true, bDust = false, bDist = false,   bFog = false;   float Thick = -0.5f, Dens = 0; float Add = 0, L0 = 1, L1 = 1, S0 = 1, S1 = 1, F0 = 0, F1 = 0, G0 = 0, G1 = 0, Q0 = 0, Q1 = 0, Na = 0, Nb = 1, Soft = 0, D0 = 60, D1 = 80, Drag = 2, Far = 1000; FVector3f A0, A1, V0, V1; TArray<FKey> K; int32 Msh = -1; float Gap = 1; bool bCard = false, bBoth = false; TArray<FVector2f> By;

		  bool bPelvis = false;   float PelLag = 0, Pull = 0; bool bFlow = false; float Fl[13] = {}; float PerA = 0, CapA = 0; int32 MostA = 0, FoL = 0, FoU = 0; TArray<float> Fo; FVector2f Shown(float Lasts, float T) const { if (!Fo.Num()) return FVector2f(-1, -1); int32 a = 0, b = 0; while (a + 2 < FoL && Fo[a + 1] < Lasts) ++a; while (b + 2 < FoU && Fo[FoL + b + 1] < T) ++b; const float U = FMath::Clamp((Lasts - Fo[a]) / (Fo[a + 1] - Fo[a]), 0.f, 1.f), V = FMath::Clamp((T - Fo[FoL + b]) / (Fo[FoL + b + 1] - Fo[FoL + b]), 0.f, 1.f); auto G = [this](int32 i, int32 j) { const int32 q = FoL + FoU + 2 * (i * FoU + j); return FVector2f(Fo[q], Fo[q + 1]); }; return FMath::Lerp(FMath::Lerp(G(a, b), G(a, b + 1), V), FMath::Lerp(G(a + 1, b), G(a + 1, b + 1), V), U); } bool bPlay = false, bAlong = false, bSkin = false, bChild = false, bGhost = false, bParent = false; float Rate = 0, PerM = 0, R0 = -1, Rv = 0;   bool Edge() const { return !(R0 == -1.f && Rv == 0.f); } TArray<FVector2f> Born;   double Tail() const { return bChild ? 0 : Slope(); } double Slope() const { const int32 k = Born.Num() - 1; return k > 0 && Born[k].X > 9.9f && Born[k].Y > Born[k - 1].Y ? double(Born[k].Y - Born[k - 1].Y) / (Born[k].X - Born[k - 1].X) : 0; }
		  int32 Lay = 0; FVector4f Strip = FVector4f(0, 0, 0, 0); FVector3f Vs = FVector3f(1, 1, 1); bool bStays = false; FVector4f Smooth = FVector4f(0, 0, 0, 0); FVector LayN = FVector(0), LayX = FVector(0); bool bLocal = false, bThin = false;   bool bWith = false; float Out = -1;
		  FString Mdl; int32 Axis = 0; int32 Fire = -1; bool bLava = false;   int32 Way = -1;
		  TArray<uint8> Mask; float MaskUp = -2;   int32 Mark = -1;   bool bByNr = false;   uint8 In = 0; FVector2f InR = FVector2f(0, 0), InE = FVector2f(0, 0); TArray<float> LifeQ; TArray<FVector4f> Sweep; float SweepH = 0, SweepK = 1; FVector4f Swept(float V) const { int32 k = 0; while (k + 2 < Sweep.Num() && Sweep[k + 1].X < V) ++k; const FVector4f& Qa = Sweep[k]; const FVector4f& Qb = Sweep[FMath::Min(k + 1, Sweep.Num() - 1)]; return FMath::Lerp(Qa, Qb, Qb.X > Qa.X ? FMath::Clamp((V - Qa.X) / (Qb.X - Qa.X), 0.f, 1.f) : 0.f); } float Stride = 0; TArray<FVector2f> Ages, Ao, Aw; float First(float R) const { return Stride > 0 ? G0 + Stride * FMath::Min(FMath::FloorToFloat(R * (FMath::RoundToFloat((G1 - G0) / Stride) + 1)), FMath::RoundToFloat((G1 - G0) / Stride)) : FMath::Lerp(G0, G1, R); } float Lasts(float U) const { if (LifeQ.Num() < 2) return FMath::Max(0.02f, FMath::Lerp(L0, L1, U)); const float F = FMath::Clamp(U, 0.f, 1.f) * (LifeQ.Num() - 1); const int32 a = FMath::Min(int32(F), LifeQ.Num() - 2); return FMath::Max(0.02f, FMath::Lerp(LifeQ[a], LifeQ[a + 1], F - a)); }   bool bNor = false, bStay = false, bHome = false, bNorY = false, bFlat = false; FVector2f NorS = FVector2f(0, 0), NorR = FVector2f(1, 1);   float NorP = 1; TArray<FVector2f> NorK; float NorWay(float T) const { if (!NorK.Num()) return 0; int32 k = 0; while (k + 2 < NorK.Num() && NorK[k + 1].X < T) ++k; const FVector2f& Ka = NorK[k]; const FVector2f& Kc = NorK[FMath::Min(k + 1, NorK.Num() - 1)]; return Kc.X > Ka.X ? FMath::Lerp(Ka.Y, Kc.Y, FMath::Clamp((T - Ka.X) / (Kc.X - Ka.X), 0.f, 1.f)) : Ka.Y; }
		  bool bGround = false;
		  int32 Fixed = 0; float FixAt = 0; TArray<FVector2f> Fall; bool Upright() const { return Fixed || FixAt != 0 || Fall.Num() > 1; } FVector3f World(const FVector3f& Birth, const FVector3f& Since, float Sec) const;
		  FVector3f Ra = FVector3f(-1), Rb = FVector3f(-1); };
	FVector Day(const FVector& O, int32 Nq); TMap<FIntVector, FVector> Days;
	  struct FNear { int32 K[4] = { -1, -1, -1, -1 }; float W[4] = {}; };
	struct FSpot { FVector Wind = FVector(0); bool bWide = false, bBlow = true;   bool bKeep = false;   bool bPlain = false; FVector At; FVector X, Y, Z; int32 Em; float Reach; uint32 Seed; FVector Amb = FVector(0); TWeakObjectPtr<UDsQuads> C; TWeakObjectPtr<UInstancedStaticMeshComponent> Im; int32 Door = -1; int32 Live = 0, Par = -1; TArray<FVector2f> Al; FVector Off = FVector(0); TArray<FVector3f> SkP,   SkN;   TArray<float> SkB; double FlowAt = -1; int64 SkNo = 0; int32 SkTop = 0; TArray<int32> SkK, SkV, SkA; int32 SkT = 0; bool bSkA = false; TArray<float> SkD,   SkS; TArray<FNear> SkW;   double Done = -9, Fresh = -9;   TSharedPtr<FDsDust> Dust; FBox DustBox = FBox(ForceInit);   double Since = -1e9;   TArray<int16, TInlineAllocator<2>> Rooms; bool bOut = false; };
	  void RoomsSeen(); int32 RoomTurn = -1;

	  static FRotator ShakeAt(const UObject* In, const FVector& Cam);
	  static void After(const UObject* In, double Wait, TFunction<void(UWorld*)> Do);
	static int32 Play(const UObject* In, const FString& Kit, const FVector& At, const FRotator& Rot = FRotator::ZeroRotator, USceneComponent* On = nullptr, FName Sock = NAME_None, float Size = 1);
	bool Cutting(FVector& P) const { for (const FBlade& X : Blades) if (Now - X.Last < 0.1 && X.Last > 0 && X.Was.Num() > 1) { P = X.Was[1]; return true; } return false; }
	  static bool bOnlySwing;   static bool bHoldParent;   static bool Alive(const UObject* In, int32 Nr);
	  static void Edges(const UObject* In, int32 Nr, const TArray<FVector3f>& E, float Spawn = 1, FVector2f Thick = FVector2f(3.5f, 1.f));
	void Around(const FVector& P, float R) const;
#if !UE_BUILD_SHIPPING
	void FillTold(bool bStart) const;
#endif
	FString Sounding() const; static void End(const UObject* In, int32& Nr);   static void Kill(const UObject* In, int32& Nr);   static int32 Wait(const UObject* In, const FString& Cfg, const FVector& At, bool bOn);   static void Hush(const UObject* In, const FVector& At, float R, bool bGone); static ADsField* Of(const UObject* In);   static bool Knows(const UObject* In, const FString& Kit);

	static bool Felt(const class UStaticMesh* M); static bool Feet(const UWorld* W, FHitResult& H, const FVector& A, const FVector& B, const FCollisionQueryParams& Q);
	static FString Ground(const UWorld* W, const FHitResult& H);   static int32 Stuff(TCHAR Kind, int32 Id);
	struct FFly { int32 Sfx = -1, HitSfx = -1; float AccIn = 0, AccOut = 0, VMax = 100, VMin = 0, Up = 0; int32 Of = 0, How = 0; }; static const FFly* Fly(int32 Bullet); static FString Named(int32 Sfx);

	static void Step(class ADsFighter* F, const FString& Cue, FName Bone); static void Clip(class ADsFighter* F, double T0, double T1, int32 Key);

	struct FHang { FName Bone; FVector Off = FVector::ZeroVector; FQuat Turn = FQuat::Identity; bool bPlace = false, bOn = false; };
	  static FHang Hung(const FString& Row);
	  static int32 PlayHung(class ADsFighter* F, const FString& Kit, const FHang& H, int32 Clip, double T);   TMap<int32, FQuat> Upright;
	static void Struck(class ADsFighter* V, class ADsFighter* By, const FString& Blow, const FVector& At, const FVector& From, bool bBlocked);
	static void Hit(const UObject* In, const FString& On, const FString& Blow, const FVector& At, const FVector& Normal);

	struct FGate { FString Name; FVector At, Front, Col; float W = 0, H = 0, Cd = 0, Range = 0, LampZ = 0, Stop = -1; bool bShow = true, bWalk = false, bGone = false; TArray<int32> Near; bool bAsked = false; }; void FarDoors(const class UDsParts* Pa, const FVector& Eye);
	void Walk(int32 Door, bool b) { if (Doors.IsValidIndex(Door)) Doors[Door].bWalk = b; }
	TArray<FGate> Gates; int32 Gate(const FVector& Near, float W) const; int32 Open(int32 G); void Stop(int32 Door) { if (Doors.IsValidIndex(Door) && Doors[Door].Stop < 0) Doors[Door].Stop = Now; }   void Again(int32 Door) { if (Doors.IsValidIndex(Door)) Doors[Door].Stop = -1; } void Show(int32 Door, bool b) { if (Doors.IsValidIndex(Door)) Doors[Door].bShow = b; }
private:
	TArray<TWeakObjectPtr<UTexture2D>> Sharp; double SharpAt = 0;
	struct FPast { double T; FVector P; FQuat Q; double D; }; struct FKitLamp { TArray<FVector4f> Hue; FVector P, Col; float Cd = 0, R = 0; bool bWave = false, bFull = false;   bool bFog = true; float Ref = 0; TArray<FVector2f> K, Up, Wide;   TArray<TPair<float, FVector>> Go;   }; struct FKitMark { FString Kind; FVector P, S, Z, X; TArray<FVector2f> K; }; struct FKit { TArray<TPair<FString, FVector>> Fx; TArray<FKitLamp> L; TArray<FKitMark> M;   FQuat Turn = FQuat::Identity;   bool bBody = false; bool bEye = false; TArray<FVector2f> Sz; FVector2f Any = FVector2f(1, 1); TMap<int32, TArray<FVector2f>> Al; }; struct FMark { TWeakObjectPtr<class UDecalComponent> C; TWeakObjectPtr<class UMaterialInstanceDynamic> Mi; TArray<FVector2f> K; double Start; }; TArray<FMark> Marks;
	struct FLive { TSharedPtr<TArray<float>> Gnd; bool bBody = false;   double Feet = 0; bool bFeet = false; TSharedPtr<FDsDust> Dust; FBox DustBox = FBox(ForceInit); FVector DustAt = FVector::ZeroVector;   FName SkBone; float Floor = -1e9f; FVector Amb = FVector(0); double Start = 0, Stop = -1, Ends = 0; bool bLoop = false, bEye = false, bHold = false; TArray<FVector2f> Sz; FVector2f Thick = FVector2f(1, 1); float Size0 = 1; float Size = 1;   float Wide = 1; FVector At; FQuat Rot; FVector Off; TWeakObjectPtr<USceneComponent> On; FName Sock; bool bOn = false; TArray<FPast> Past; TArray<TPair<TWeakObjectPtr<UPointLightComponent>, FKitLamp>> Lamps; TWeakObjectPtr<USkeletalMeshComponent> Skin;   TArray<FVector3f> Edge;   bool bStaged = false; float StageN = 1, StageL = 1;   bool bFront = false; FVector FadeC = FVector(0); float FadeR = -1;   bool bGround = false, bSlope = false;   float Spawn = 1; };
	  void OnFloor(const FSpot& S, const FEm& E, const FLive& L, FVector& P) const;
	TMap<FString, FKit> Kits; TMap<FString, TArray<FString>> Hits; TMap<int32, FLive> Lives; int32 NextLive = 1; UPROPERTY() TArray<TObjectPtr<UObject>> Warm; TArray<TWeakObjectPtr<UProceduralMeshComponent>> Pool;
	struct FDue { double At; TFunction<void(UWorld*)> Do; }; TArray<FDue> Due;
	void SmoothFire(); void LoadPlay(); void TickLive(float Dt); int32 Start(const FString& Kit, const FVector& At, const FRotator& Rot, USceneComponent* On, FName Sock, float Size);
	struct FBlow { FVector V[33]; double T0 = 0, Dt = 1; FVector At(double T) const { const double F = FMath::Clamp((T - T0) / Dt, 0.0, 31.999); const int32 k = int32(F); return FMath::Lerp(V[k], V[k + 1], F - k); } }; bool Birth(const FSpot& S, const FEm& E, const FLive& L, int32 I, int32& K, double& At, float& Life, const FBlow* Bw = nullptr) const; bool Birth0(const FSpot& S, const FEm& E, const FLive& L, int32 I, int32& K, double& At, float& Life) const; FVector Blown(const FLive& L, double At) const; FPast Where(const FLive& L, double At, double Dist) const; bool Trip(const FSpot& S, const FEm& E, int32 I, int32 K, float T, float Life, FVector3f& Lo, const FQuat* Q = nullptr, bool bNoEdge = false, bool bFree = false) const;
	float Wide = 1;   float Px = 1.f / 3840; TArray<FGate> Doors; TMap<FString, TArray<int32>> Conf;
	  struct FWay {   TSharedPtr<struct FDsDense> De; int32 K = 0, M = 0;   TConstArrayView<float> V; TArray<float> Own, Born, Life;   bool bAged = false;   bool bSteady = false;   bool bEarly = false;   bool bTurn = false; int32 Row = 0, Side = 1; bool bApart = false; TArray<FIntPoint> Kin; float Flow = 0; float Share(float T) const { T = FMath::Clamp(T, 0.f, 1.f); return bEarly ? FMath::Sqrt(T) : T; }   TArray<FVector3f> At; float Lit = 1; }; void NearWays(const FWay& Wy, const FVector3f& P, FNear& O) const;   int32 WayOf(const FEm& E, int32 I, double& Bt, float& Life) const; struct FWoven { int32 N = 0; int32 K[8]; float W[8]; }; static void Weave(const FWay& Wy, int32 I, double Bt, FWoven& O); static void Kinship(FWay& Wy); TArray<FWay> Ways;
	TArray<FEm> Ems; TArray<TArray<FVector3f>> Meshes; TArray<FSpot> Spots; double Now = 0; TArray<FVector> Pos, Nor; TArray<FVector2D> A, B, C2, D;

	struct FSea { static constexpr int32 N = 256; static constexpr float Cell = 4; TArray<float> H, V, P0, P1; int32 X = 0, Y = 0; bool bLive = false; double Calm = 0, Left = 0; } Sea; UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> SeaTex; UPROPERTY() TObjectPtr<class UMaterialParameterCollection> SeaAt;
	void Push(const FSpot& S, float Dt); void Waves(float Dt); bool One(const FSpot& S, const FEm& E, int32 I, FVector& P, float& T) const;

	struct FDot { FVector P; double Born; float Life; }; struct FBlade { TWeakObjectPtr<class ADsFighter> Of; TWeakObjectPtr<UProceduralMeshComponent> C; TArray<FVector> Was; TArray<FDot> Dots; int32 Next = 0; double Debt = 0, Last = -9; FVector At; bool bHuge = false; }; TArray<FBlade> Blades;
	void Trail(class ADsFighter* F, float Dt); void DrawTrails(const FVector& Eye, const FRotationMatrix& View);

	struct FDrop { FVector P; double T0 = -99; float Life = 0, Op = 1, Sz = 1; }; struct FGust { FVector P; double End = 0; };
	struct FRain { FString Part; int32 Kind = 0, N = 0, Next = 0; float Rate = 0, D0 = 0, D1 = 0, Hx = 0, Hy = 0, Fall = 0, O0 = 1, O1 = 1; FEm E; TArray<FDrop> P; double Debt = 0; TWeakObjectPtr<UDsQuads> C; TSharedPtr<FDsDust> Dust; };
	struct FRoof { float Z = 0,   Lid = -1e9f; FVector3f N = FVector3f(0, 0, 1); }; TArray<FRain> Rains; TArray<FGust> Gusts; TMap<FIntPoint, FRoof> Roofs; FString RainPart; double RainAt = -9; FVector RainAmb = FVector(0); int32 RoofBudget = 0; uint32 RainSeed = 77777;
	TMap<FIntVector, TSharedPtr<TArray<float>>> Gnds; int32 GndLeft = 0; float Down(const FVector& P, float Up, float Dn, const FCollisionQueryParams& Q) const; void Ground(const FLive& L); static float GroundAt(const FLive& L, const FVector& P);
	TMap<FIntPoint, FVector2f> Slopes; void Slope(const FLive& L); float SlopeAt(const FVector& P) const; const FRoof* Roof(const FVector& P, const FCollisionQueryParams& Q);   static float RainLid(const FString& World, double X, double Y); void RainPartNow(); void Raining(float Dt, const FVector& Eye, const FRotationMatrix& View); void ReadyRain(FRain& R, const FVector& Eye);
	TMap<TPair<const void*, int32>, TArray<int32>> MaskV; const TArray<int32>* Masked(USkeletalMeshComponent* Sk, int32 Em); int32 Num(const FSpot& S, const FEm& E) const; void Below(FLive& L) const; void Phase(FLive& L, int32 Nr); double PhaseAt = -9;
	void DrawModel(FSpot& S, bool bShow); void SkinSpots(FSpot& S, const FEm& E); int32 Sized(int32 Em, const USkeletalMeshComponent* Sk); TMap<TPair<int32, TWeakObjectPtr<const USkeletalMesh>>, int32> SizedEms;
	    bool Dusty(const FSpot& S, const FEm& E) const { return bDustOn && E.bLit && !E.bDist && !S.bKeep && !(S.bPlain && (E.bFog || S.Door >= 0)); } bool bDustOn = false; int32 DustLeft = 0; void DustFor(FSpot& S, const FEm& E); void DustSeen(FSpot& S, const FBox3f& B);
	struct FSheet {   FBox3f Box = FBox3f(ForceInit); int32 N = 0, Seen = 0; float Fade = 1; TArray<FDsCorner> V; }; TArray<FSheet> Sheets;   struct FTodo { int32 Spot; const FRain* R; float Fade; UDsQuads* M; }; TArray<FTodo> Todo; TArray<UDsQuads*> Drawn; double FxTold = 0;
	struct FLate { FString Kit; FVector At; FQuat Q; int32 Nr = 0; }; TArray<FLate> Airs; TMap<FIntVector, TArray<FLate>> Bursts; struct FHits { float T = 0; FLate X; }; TMap<FString, TArray<FHits>> RoomBlows; struct FCold { int32 Slot = 0; FVector At, X, Y, Z, S, E; double Share(const FVector& P) const; }; TArray<FCold> Colds; TMap<TWeakObjectPtr<ADsFighter>, FIntPoint> Breath; void ColdTick(); void RoomHit(const FString& Key, double T0, double T1); double AirNext = 0, ColdNext = 0; void LoadLate(const FString& Map); void AirTick();
public:
	static bool InRain(const UObject* In, const FVector& P); static void Broke(const UObject* In, const FBox& Space);
private:
#if !UE_BUILD_SHIPPING
	void Audit(); void AuditSee(const FSpot& S, const FSheet& Sh);
public:
	static bool bLook; static bool AuditGo(const UObject* In, const FString& Part); static bool AuditAll(const UObject* In); void AuditAdd(int32 Nr, const FString& Name);
private:
#endif
	void FillRain(const FRain& R, const FVector& Eye, const FRotationMatrix& View, FSheet& Sh) const; bool Ready(FSpot& S); void Fill(const FSpot& S, const FVector& Eye, const FRotationMatrix& View, FSheet& Sh) const;
};
DS_EACH(ADsField);

FString DsWorldsKit(int32 Sfx);
