#include "MercatorDust.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/DirectionalLight.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MercatorGameMode.h"
#include "MercatorYard.h"

static TAutoConsoleVariable<float> CVarDust(TEXT("mercator.Dust"), 1.0f, TEXT("How thick the dust is, 1 is normal"));
static TAutoConsoleVariable<float> CVarDustLight(TEXT("mercator.DustLight"), 1.3f, TEXT("How bright the sun shines in the dust, 1 is what is right for stone dust"));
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
	if (FMath::Abs(Away - Set) < Set * 0.01 && FMath::Abs(Much - SetMuch) < 0.005)
		return;
	Set = Away;
	SetMuch = Much;
	const double Far = Away * 1.1 + Behind, Near = Away * 0.78;
	Fog->SetVolumetricFogDistance(Far);
	Fog->SetVolumetricFogStartDistance(Near);
	Fog->SetFogDensity(Much * Haze * 2000.0 / (Far - Near));
}
