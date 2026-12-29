#include "DsFxNiagara.h"
#include "DsFxRun.h"
#include "NiagaraCompileHashVisitor.h"
#include "NiagaraShaderParametersBuilder.h"
#include "NiagaraTypes.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SystemTextures.h"
#include UE_INLINE_GENERATED_CPP_BY_NAME(DsFxNiagara)

namespace DsFxNiagaraInternal
{
	BEGIN_SHADER_PARAMETER_STRUCT(FShaderParameters, )
		SHADER_PARAMETER_RDG_BUFFER_SRV(ByteAddressBuffer, Quads)
		SHADER_PARAMETER(uint32, HaveQuads)
	END_SHADER_PARAMETER_STRUCT()
	static const FName GetQuadName(TEXT("GetQuad"));
	static const FName GetMaxQuadsName(TEXT("GetMaxQuads"));

	static const TCHAR* Hlsl = TEXT(R"(
ByteAddressBuffer {P}_Quads;
uint {P}_HaveQuads;
void GetMaxQuads_{P}(out int OutMaxQuads) { OutMaxQuads = {CAP}; }
void GetQuad_{P}(int Index, out bool OutValid, out float3 OutP0, out float3 OutP1, out float3 OutP2, out float3 OutP3,
	out float4 OutA0, out float4 OutA1, out float4 OutA2, out float4 OutA3, out float4 OutA4, out float4 OutA5, out float4 OutA6, out float4 OutUV3)
{
	OutValid = false; OutP0 = OutP1 = OutP2 = OutP3 = 0; OutA0 = OutA1 = OutA2 = OutA3 = OutA4 = OutA5 = OutA6 = OutUV3 = 0;
	if ({P}_HaveQuads == 0 || Index < 0) return;
	uint I = (uint)Index, Q = 0xffffffffu;
	[loop] for (uint S = 0; S < {SLOTS}; ++S)
	{
		const uint4 H = {P}_Quads.Load4(S * 16);
		if (I < H.y) { Q = H.x + I; break; }
		I -= H.y;
	}
	if (Q >= {CAP}) return;
	const float4x4 M = float4x4(asfloat({P}_Quads.Load4(256)), asfloat({P}_Quads.Load4(272)), asfloat({P}_Quads.Load4(288)), asfloat({P}_Quads.Load4(304)));
	const uint B = {HEAD} + Q * {QB};
	float3 C[4];
	[unroll] for (uint K = 0; K < 4; ++K)
	{
		const float4 H = mul(asfloat({P}_Quads.Load4(B + K * 128)), M);
		C[K] = H.xyz / H.w;
	}
	OutP0 = C[0]; OutP1 = C[1]; OutP2 = C[2]; OutP3 = C[3];
	OutA0 = asfloat({P}_Quads.Load4(B + 16)); OutA1 = asfloat({P}_Quads.Load4(B + 32)); OutA2 = asfloat({P}_Quads.Load4(B + 48));
	OutA3 = asfloat({P}_Quads.Load4(B + 64)); OutA4 = asfloat({P}_Quads.Load4(B + 80)); OutA5 = asfloat({P}_Quads.Load4(B + 96));
	OutA6 = asfloat({P}_Quads.Load4(B + 112));
	OutUV3 = asfloat({P}_Quads.Load4(B + 3 * 128 + 32));
	OutValid = OutA0.w > 0;
}
)");

	struct FProxy : public FNiagaraDataInterfaceProxy
	{
		virtual int32 PerInstanceDataPassedToRenderThreadSize() const override { return 0; }
	};
}

UNiagaraDataInterfaceDsFx::UNiagaraDataInterfaceDsFx(FObjectInitializer const& ObjectInitializer) : Super(ObjectInitializer)
{
	Proxy.Reset(new DsFxNiagaraInternal::FProxy());
}

void UNiagaraDataInterfaceDsFx::PostInitProperties()
{
	Super::PostInitProperties();
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		ENiagaraTypeRegistryFlags Flags = ENiagaraTypeRegistryFlags::AllowAnyVariable | ENiagaraTypeRegistryFlags::AllowParameter;
		FNiagaraTypeRegistry::Register(FNiagaraTypeDefinition(GetClass()), Flags);
	}
}

#if WITH_EDITORONLY_DATA
void UNiagaraDataInterfaceDsFx::GetFunctionsInternal(TArray<FNiagaraFunctionSignature>& OutFunctions) const
{
	using namespace DsFxNiagaraInternal;
	{
		FNiagaraFunctionSignature& S = OutFunctions.AddDefaulted_GetRef();
		S.Name = GetMaxQuadsName; S.bMemberFunction = true; S.bSupportsCPU = false; S.bSupportsGPU = true;
		S.Inputs.Add(FNiagaraVariable(FNiagaraTypeDefinition(GetClass()), TEXT("DsParticles")));
		S.Outputs.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetIntDef(), TEXT("MaxQuads")));
	}
	{
		FNiagaraFunctionSignature& S = OutFunctions.AddDefaulted_GetRef();
		S.Name = GetQuadName; S.bMemberFunction = true; S.bSupportsCPU = false; S.bSupportsGPU = true;
		S.Inputs.Add(FNiagaraVariable(FNiagaraTypeDefinition(GetClass()), TEXT("DsParticles")));
		S.Inputs.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetIntDef(), TEXT("Index")));
		S.Outputs.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetBoolDef(), TEXT("Valid")));
		for (const TCHAR* N : {TEXT("P0"), TEXT("P1"), TEXT("P2"), TEXT("P3")}) S.Outputs.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), N));
		for (const TCHAR* N : {TEXT("A0"), TEXT("A1"), TEXT("A2"), TEXT("A3"), TEXT("A4"), TEXT("A5"), TEXT("A6"), TEXT("UV3")}) S.Outputs.Add(FNiagaraVariable(FNiagaraTypeDefinition::GetVec4Def(), N));
	}
}

bool UNiagaraDataInterfaceDsFx::AppendCompileHash(FNiagaraCompileHashVisitor* InVisitor) const
{
	bool bOk = Super::AppendCompileHash(InVisitor);
	bOk &= InVisitor->UpdateString(TEXT("DsFxNiagaraHlsl"), DsFxNiagaraInternal::Hlsl);
	bOk &= InVisitor->UpdateShaderParameters<DsFxNiagaraInternal::FShaderParameters>();
	return bOk;
}

void UNiagaraDataInterfaceDsFx::GetParameterDefinitionHLSL(const FNiagaraDataInterfaceGPUParamInfo& ParamInfo, FString& OutHLSL)
{
	FString H = DsFxNiagaraInternal::Hlsl;
	H.ReplaceInline(TEXT("{P}"), *ParamInfo.DataInterfaceHLSLSymbol);
	H.ReplaceInline(TEXT("{CAP}"), *FString::Printf(TEXT("%uu"), DsFxRun::QuadCap));
	H.ReplaceInline(TEXT("{SLOTS}"), *FString::Printf(TEXT("%uu"), DsFxRun::QuadSlots));
	H.ReplaceInline(TEXT("{HEAD}"), *FString::Printf(TEXT("%uu"), DsFxRun::QuadHeader));
	H.ReplaceInline(TEXT("{QB}"), *FString::Printf(TEXT("%uu"), DsFxRun::QuadBytes));
	OutHLSL += H;
}

bool UNiagaraDataInterfaceDsFx::GetFunctionHLSL(const FNiagaraDataInterfaceGPUParamInfo& ParamInfo, const FNiagaraDataInterfaceGeneratedFunction& FunctionInfo, int FunctionInstanceIndex, FString& OutHLSL)
{
	return FunctionInfo.DefinitionName == DsFxNiagaraInternal::GetQuadName || FunctionInfo.DefinitionName == DsFxNiagaraInternal::GetMaxQuadsName;
}
#endif

void UNiagaraDataInterfaceDsFx::BuildShaderParameters(FNiagaraShaderParametersBuilder& ShaderParametersBuilder) const
{
	ShaderParametersBuilder.AddNestedStruct<DsFxNiagaraInternal::FShaderParameters>();
}

void UNiagaraDataInterfaceDsFx::SetShaderParameters(const FNiagaraDataInterfaceSetShaderParametersContext& Context) const
{
	using namespace DsFxNiagaraInternal;
	FShaderParameters* P = Context.GetParameterNestedStruct<FShaderParameters>();
	FRDGBuilder& G = Context.GetGraphBuilder();
	const TRefCountPtr<FRDGPooledBuffer> Q = DsFxRun::Quads();
	if (Q.IsValid()) { P->Quads = G.CreateSRV(G.RegisterExternalBuffer(Q)); P->HaveQuads = 1; }
	else { P->Quads = G.CreateSRV(GSystemTextures.GetDefaultByteAddressBuffer(G, 4)); P->HaveQuads = 0; }
}
