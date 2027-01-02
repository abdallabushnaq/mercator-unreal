#include "MercatorShowcase.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "MercatorYard.h"
#include "Misc/App.h"

namespace
{
	/** Higher than the camera of the player can ever be. */
	const FVector Place(0, 0, 30000000);
	constexpr double Angle = 28;
	/** From where a lamp shines, seen from the camera, in radii of the thing: X is to the thing, Y right, Z up. And how strong it is. */
	struct FLamp { FVector From; double Strength; FLinearColor Color; };
	const FLamp AllLamps[] = {
		{FVector(-1.6, -2.0, 2.2), 2.6, FLinearColor(1, 0.97f, 0.93f)},   // the sun
		{FVector(-2.5, 2.4, 0.2), 1.0, FLinearColor(0.75f, 0.86f, 1)},    // so that the other side is not black
		{FVector(2.4, 1.4, 1.6), 1.6, FLinearColor(0.8f, 0.9f, 1)}};      // from behind, it draws the edge
}

AMercatorShowcase::AMercatorShowcase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
	Camera = CreateDefaultSubobject<USceneCaptureComponent2D>("Camera");
	Camera->SetupAttachment(RootComponent);
	Camera->PrimaryComponentTick.bTickEvenWhenPaused = true;
	Camera->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Camera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Camera->FOVAngle = Angle;
	Camera->bCaptureEveryFrame = true;
	Camera->bCaptureOnMovement = false;
	Camera->bAlwaysPersistRenderingState = true;
	// a lamp that fills half of the picture must not hide itself behind its own glow
	Camera->PostProcessSettings.bOverride_BloomIntensity = true;
	Camera->PostProcessSettings.BloomIntensity = 0.05f;
	Camera->ShowFlags.SetFog(false);
	Camera->ShowFlags.SetVolumetricFog(false);
	Camera->ShowFlags.SetAtmosphere(false);
	Camera->ShowFlags.SetMotionBlur(false);
	Camera->ShowFlags.SetAntiAliasing(true);
	Camera->ShowFlags.SetTemporalAA(true);
	for (int32 I = 0; I < UE_ARRAY_COUNT(AllLamps); ++I)
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Lamp%d"), I));
		L->SetupAttachment(Camera);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetLightColor(AllLamps[I].Color);
		L->LightingChannels.bChannel0 = false;
		L->LightingChannels.bChannel1 = true;
		Lamps.Add(L);
	}
	Person = CreateDefaultSubobject<UStaticMeshComponent>("Person");
	Person->SetupAttachment(RootComponent);
	Person->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

AMercatorShowcase* AMercatorShowcase::Make(UWorld* World)
{
	return World->SpawnActor<AMercatorShowcase>(Place, FRotator::ZeroRotator);
}

void AMercatorShowcase::EndPlay(const EEndPlayReason::Type Why)
{
	if (Thing)
		Thing->Destroy();
	Super::EndPlay(Why);
}

void AMercatorShowcase::Mark(AActor& Who) const
{
	// only for this camera, and only in the light of its lamps, not in the sun of the world
	TArray<UPrimitiveComponent*> All;
	Who.GetComponents(All);
	for (UPrimitiveComponent* P : All)
	{
		P->SetVisibleInSceneCaptureOnly(true);
		P->SetLightingChannels(false, true, false);
	}
	TArray<ULightComponent*> Own;
	Who.GetComponents(Own);
	for (ULightComponent* L : Own)
		L->SetLightingChannels(false, true, false);
}

void AMercatorShowcase::Show(const FEncyclopedia& Book, int32 Type)
{
	if (Thing)
		Thing->Destroy();
	Thing = GetWorld()->SpawnActor<AMercatorBlocks>(Place, FRotator::ZeroRotator);
	Thing->bExhibit = true;
	Thing->bBlinks = false;
	Thing->SetTickableWhenPaused(true);
	Thing->Build(Book.Catalogue, Book.Exhibit(Type));
	FBox Box(ForceInit);
	TArray<UPrimitiveComponent*> All;
	Thing->GetComponents(All);
	for (const UPrimitiveComponent* P : All)
		if (P->GetVisibleFlag())
			Box += P->CalcBounds(P->GetComponentTransform()).GetBox();  // the stored ones are not up to date yet
	if (!Box.IsValid)
		Box = FBox(Place - FVector(275), Place + FVector(275));
	if (!Person->GetStaticMesh())
		Person->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Models/piece_person/piece_person/StaticMeshes/piece_person")));
	// beside it, with the feet where the thing stands; from where the camera begins the thing does not hide it
	Person->SetWorldLocationAndRotation(FVector(Box.GetCenter().X + Box.GetExtent().X, Box.Max.Y + 100, Box.Min.Z), FRotator(0, -60, 0));
	Box += Person->CalcBounds(Person->GetComponentTransform()).GetBox();
	Mark(*Thing);
	Mark(*this);
	Middle = Box.GetCenter();
	Radius = FMath::Max(Box.GetExtent().Size(), 150.0) * 1.04;
	Camera->ShowOnlyActors = {Thing, this};
	for (int32 I = 0; I < Lamps.Num(); ++I)
	{
		// the same light on large and small things: it gets weaker with the square of the distance
		const double Far = AllLamps[I].From.Size() * Radius / 100;
		Lamps[I]->SetIntensity(AllLamps[I].Strength * Far * Far);
		Lamps[I]->SetAttenuationRadius(Far * 100 * 3);
		Lamps[I]->SetSourceRadius(Radius * 0.12);
	}
	Table = FTurntable();
	Camera->bCameraCutThisFrame = true;
}

UTextureRenderTarget2D* AMercatorShowcase::Picture(const FIntPoint& Size)
{
	if (!Target || Target->SizeX != Size.X || Target->SizeY != Size.Y)
	{
		Target = NewObject<UTextureRenderTarget2D>(this);
		Target->ClearColor = FLinearColor::Black;
		Target->InitCustomFormat(Size.X, Size.Y, PF_B8G8R8A8, false);
		Target->UpdateResourceImmediate(true);
		Camera->TextureTarget = Target;
	}
	return Target;
}

void AMercatorShowcase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Table.Tick(FMath::Min(0.1, FApp::GetDeltaTime()));
	Camera->SetWorldLocationAndRotation(Middle + Table.Eye(Radius, Angle), Table.Rotation());
	for (int32 I = 0; I < Lamps.Num(); ++I)
		Lamps[I]->SetWorldLocation(Middle + Table.Rotation().RotateVector(AllLamps[I].From * Radius));
}
