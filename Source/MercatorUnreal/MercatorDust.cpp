#include "MercatorDust.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/DirectionalLight.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MercatorGameMode.h"
#include "MercatorYard.h"

static TAutoConsoleVariable<float> CVarDust(TEXT("mercator.Dust"), 1.0f, TEXT("How thick the dust is, 1 is normal"));
static TAutoConsoleVariable<float> CVarDustLight(TEXT("mercator.DustLight"), 1.3f, TEXT("How bright the sun shines in the dust, 1 is what is right for stone dust"));
static TAutoConsoleVariable<float> CVarClouds(TEXT("mercator.Clouds"), 1.0f, TEXT("How uneven the dust is: 0 is the same everywhere, 1 is normal"));
static TAutoConsoleVariable<float> CVarDrift(TEXT("mercator.Drift"), 1.0f, TEXT("How fast the clouds of dust drift, 1 is normal"));
static TAutoConsoleVariable<float> CVarStar(TEXT("mercator.Star"), 0.3f, TEXT("Small stars of light around very bright places: how strong they are, 0 is the round glow"));
static TAutoConsoleVariable<int32> CVarGlow(TEXT("mercator.Glow"), 1, TEXT("Very bright places glow, round or as stars. 0 is not at all"));
static TAutoConsoleVariable<float> CVarDistance(TEXT("mercator.Distance"), 1.0f, TEXT("How far one sees: 2 is twice as far, 0 hides nothing"));

AMercatorDust::AMercatorDust()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>("Fog");
	RootComponent = Fog;
	Fog->FogHeightFalloff = 0.0001f;  // no ground: the same everywhere
	Fog->FogMaxOpacity = 0.001f;  // only the layers of light, nothing behind them; with 0 the engine draws no dust at all
	Fog->SetFogInscatteringColor(FLinearColor::Black);
	Fog->bEnableVolumetricFog = true;
	Fog->VolumetricFogScatteringDistribution = 0.35f;  // brighter when one looks towards the sun
	Fog->VolumetricFogAlbedo = FColor(248, 240, 230);  // grey stone dust
	Clouds = CreateDefaultSubobject<UStaticMeshComponent>("Clouds");
	Clouds->SetupAttachment(Fog);
	Clouds->SetUsingAbsoluteLocation(true);
	Clouds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Clouds->SetCastShadow(false);
	Picture = CreateDefaultSubobject<UPostProcessComponent>("Picture");
	Picture->SetupAttachment(Fog);
	Picture->bUnbound = true;
}

void AMercatorDust::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Distance"));
	if (!ensureMsgf(Look, TEXT("no M_Distance, run Tools/build.sh yard")))
		return;
	Distance = UMaterialInstanceDynamic::Create(Look, this);
	Picture->Settings.AddBlendable(Distance, 1.0f);
	Picture->Settings.BloomConvolutionTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Textures/star"));
	ensureMsgf(Picture->Settings.BloomConvolutionTexture, TEXT("no star, run Tools/build.sh yard"));
	Picture->Settings.bOverride_BloomConvolutionTexture = Picture->Settings.bOverride_BloomConvolutionSize = true;
	Picture->Settings.BloomConvolutionSize = 0.25f;  // of the width of the picture
	UMaterialInterface* Cloudy = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_DustCloud"));
	UMaterialInterface* Shady = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_DustShade"));
	if (!ensureMsgf(Cloudy && Shady, TEXT("no M_DustCloud, run Tools/build.sh yard")))
		return;
	Thicker = UMaterialInstanceDynamic::Create(Cloudy, this);
	Clouds->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube")));
	Clouds->SetMaterial(0, Thicker);
	Shade = UMaterialInstanceDynamic::Create(Shady, this);
	for (TActorIterator<ADirectionalLight> Sun(GetWorld()); Sun; ++Sun)
	{
		ULightComponent* Light = Sun->GetLightComponent();
		Light->SetLightFunctionMaterial(Shade);
		Light->SetLightFunctionFadeDistance(1e8f);
		const FVector Way = Light->GetForwardVector();
		Shade->SetVectorParameterValue(TEXT("Sun"), FLinearColor(Way.X, Way.Y, Way.Z));
	}
}

void AMercatorDust::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const AMercatorPawn* Pawn = Player ? Cast<AMercatorPawn>(Player->GetPawn()) : nullptr;
	if (!Pawn)
		return;
	if (Player->WasInputKeyJustPressed(EKeys::F))
	{
		// as it is at this station, twice as thick, none
		Step = (Step + 1) % 3;
		Fog->SetVisibility(Step < 2);
		ShownBright = -1;
	}
	if (const bool bNow = Pawn->View.Distance > 850000.0; bNow != bDark)
	{
		bDark = bNow;
		for (TActorIterator<ADirectionalLight> Sun(GetWorld()); Sun; ++Sun)
			Sun->GetLightComponent()->SetVisibility(!bDark);
		Picture->Settings.bOverride_DynamicGlobalIlluminationMethod = Picture->Settings.bOverride_ReflectionMethod = bDark;
		Picture->Settings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
		Picture->Settings.ReflectionMethod = EReflectionMethod::None;
	}
	if (Player->WasInputKeyJustPressed(EKeys::G))
	{
		// weak stars, strong ones, the round glow
		const float Now = CVarStar.GetValueOnGameThread();
		CVarStar->Set(Now <= 0 ? 0.3f : Now < 0.65f ? 1.0f : 0.0f, ECVF_SetByConsole);
	}
	const bool bGlow = CVarGlow.GetValueOnGameThread() != 0;
	const float Star = bGlow ? CVarStar.GetValueOnGameThread() : 0;
	Picture->Settings.bOverride_BloomIntensity = !bGlow;
	Picture->Settings.BloomIntensity = 0;
	Picture->Settings.bOverride_BloomMethod = Picture->Settings.bOverride_BloomConvolutionIntensity = Star > 0 && Picture->Settings.BloomConvolutionTexture;
	Picture->Settings.BloomMethod = BM_FFT;
	Picture->Settings.BloomConvolutionIntensity = Star;
	// every asteroid has its own dust; between two stations it changes slowly
	FLinearColor Colour(0, 0, 0);
	double All = 0, Thick = 0;
	for (TActorIterator<AMercatorBlocks> B(GetWorld()); B; ++B)
		if (B->Thick > 0)
		{
			const double Near = 1.0 / FMath::Pow(FVector::Dist2D(B->GetActorTransform().TransformPosition(B->Assembly.Bounds().GetCenter() * AMercatorBlocks::Unit), Pawn->View.Focus) + 3000.0, 4);
			Colour += B->Dust * Near;
			Thick += B->Thick * Near;
			All += Near;
		}
	Colour = All > 0 ? Colour * (1.0 / All) : FLinearColor(1.0f, 0.95f, 0.88f);
	Thick = All > 0 ? Thick / All : 1;
	const float Bright = CVarDustLight.GetValueOnGameThread();
	if (!Colour.Equals(Shown, 0.003f) || FMath::Abs(Bright - ShownBright) > 0.01f)
	{
		Shown = Colour;
		ShownBright = Bright;
		Fog->SetVolumetricFogAlbedo(Colour.ToFColor(false));
		for (TActorIterator<ADirectionalLight> Sun(GetWorld()); Sun; ++Sun)
			if (UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
			{
				Light->SetVolumetricScatteringIntensity(Bright);
				// the light comes through the dust, so it takes a part of its colour
				Light->SetLightColor(FMath::Lerp(FLinearColor(1.0f, 0.97f, 0.93f), Colour, Step < 2 ? 0.45f : 0.0f));
			}
	}
	if (Distance)
	{
		const double Far = CVarDistance.GetValueOnGameThread() > 0 ? CVarDistance.GetValueOnGameThread() : 1e6;
		const FVector At = Fade * 100.0 * Far;
		Distance->SetVectorParameterValue(TEXT("Fade"), FLinearColor(At.X, At.Y, At.Z));
	}
	const double Away = Pawn->View.Distance, Much = CVarDust.GetValueOnGameThread() * Thick * (Step == 1 ? 2.0 : 1.0) * (1 - FMath::SmoothStep(FStrategyCamera::Map, 2 * FStrategyCamera::Map, Away));
	const double Far = Away * 1.1 + Behind, Near = Away * 0.78;
	InBeams = Shown * float(Step < 2 ? Much : 0);
	if (Thicker && Shade)
	{
		// the time of the game: clouds stop when the player stops time
		const FVector Gone = Drift * GetWorld()->GetTimeSeconds() * CVarDrift.GetValueOnGameThread();
		const double Uneven = FMath::Clamp(CVarClouds.GetValueOnGameThread(), 0.0f, 1.0f);
		const double Strong = Step < 2 ? Uneven * FMath::Clamp(Much, 0.0, 1.0) : 0;
		for (UMaterialInstanceDynamic* M : {Thicker.Get(), Shade.Get()})
		{
			M->SetVectorParameterValue(TEXT("Gone"), FLinearColor(Gone.X, Gone.Y, Gone.Z));
			M->SetScalarParameterValue(TEXT("Cloud"), Cloud);
		}
		Shade->SetScalarParameterValue(TEXT("Strong"), Strong);
		Thicker->SetVectorParameterValue(TEXT("Colour"), FLinearColor(Shown.ToFColor(false)));  // the fog darkens its colour in the same way
		Thicker->SetScalarParameterValue(TEXT("Far"), Far);
		// the even dust gives up what the clouds take, see Even below
		Thicker->SetScalarParameterValue(TEXT("Thick"), Uneven * Much * Haze * 80.0 / (Far - Near));
		Clouds->SetVisibility(Step < 2 && Much * Uneven > 0.01);
		Clouds->SetWorldLocation(Pawn->View.Focus);
		Clouds->SetWorldScale3D(FVector(2.4 * Far / 100));
	}
	const double Even = Much * (1 - 0.8 * FMath::Clamp(CVarClouds.GetValueOnGameThread(), 0.0f, 1.0f));
	if (FMath::Abs(Away - Set) < Set * 0.01 && FMath::Abs(Even - SetMuch) < 0.005)
		return;
	Set = Away;
	SetMuch = Even;
	Fog->SetVolumetricFogDistance(Far);
	Fog->SetVolumetricFogStartDistance(Near);
	Fog->SetFogDensity(Even * Haze * 2000.0 / (Far - Near));
}
