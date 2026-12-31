#include "MercatorStudio.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "MercatorYard.h"
#include "Styling/CoreStyle.h"

namespace
{
	TArray<AActor*> Tagged(const UObject* World, FName Tag)
	{
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsWithTag(World, Tag, Found);
		Found.Sort([](const AActor& L, const AActor& R) { return L.Tags.Last().LexicalLess(R.Tags.Last()); });
		return Found;
	}
}

FString AMercatorStudioHUD::Help() const
{
	return TEXT("W A S D move    wheel zoom    right button turn    middle button drag    Home start    V VSync    H hide");
}

void AMercatorStudioHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!bShow || !Canvas)
		return;
	const float Scale = FMath::Max(0.8f, Canvas->ClipY / 1080.0f);
	// from far away the names of the components would lie on each other, there the groups have names
	const APlayerCameraManager* Eye = GetOwningPlayerController() ? GetOwningPlayerController()->PlayerCameraManager : nullptr;
	const bool bFar = Eye && Eye->GetCameraLocation().Z - FStrategyCamera::Plane > 20000;
	for (const AActor* Variant : Tagged(this, bFar ? "Row" : "Variant"))
	{
		const FVector P = Project(Variant->GetActorLocation(), true);
		if (P.Z <= 0)
			continue;
		FCanvasTextItem Item(FVector2D(P.X, P.Y + (bFar ? 22 : -30) * Scale), FText::FromName(Variant->Tags.Last()), Letters, FLinearColor(1.0f, 0.45f, 0.06f));
		Item.SlateFontInfo = FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt(15 * Scale));
		Item.bCentreX = true;
		Item.EnableShadow(FLinearColor::Black);
		Canvas->DrawItem(Item);
	}
}

AMercatorStudioMode::AMercatorStudioMode()
{
	HUDClass = AMercatorStudioHUD::StaticClass();
}

FAssembly AMercatorStudioMode::Sample(const FCatalogue& Catalogue, const FString& Name)
{
	constexpr int32 C = MercatorGrid::Cell;
	FAssembly A;
	A.bStation = true;
	auto Row = [&](const TCHAR* Id, const FIntVector& From, const FIntVector& Step, int32 Count)
	{
		for (int32 I = 0; I < Count; ++I)
			A.Add(Catalogue, Id, (From + Step * I) * C - FIntVector(C / 2));
	};
	const FIntVector X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
	const TCHAR* const Beam = TEXT("beam"), * const Way = TEXT("passage"), * const Home = TEXT("quarters");
	if (Name == TEXT("n_line")) { Row(Beam, X * -2, X, 5); }
	if (Name == TEXT("n_corner")) { Row(Beam, X * -2, X, 4); Row(Beam, X + Z, Z, 3); }
	if (Name == TEXT("n_tee")) { Row(Beam, X * -2, X, 5); Row(Beam, Z, Z, 2); }
	if (Name == TEXT("n_cross")) { Row(Beam, X * -2 + Z * 2, X, 5); Row(Beam, Z * 0, Z, 2); Row(Beam, Z * 3, Z, 2); Row(Beam, Y * -2 + Z * 2, Y, 2); Row(Beam, Y + Z * 2, Y, 2); }
	if (Name == TEXT("n_four")) { for (const FIntVector& At : {X * 0, Y, Z, Y + Z}) Row(Beam, X * -2 + At, X, 4); }
	if (Name == TEXT("n_wing")) { Row(Beam, X * -1, X, 2); for (int32 K = 1; K < 4; ++K) for (const int32 At : {-4, 0}) A.Add(Catalogue, TEXT("solar_panel"), FIntVector(At - 2, K * C - C / 2, 0)); }
	if (Name == TEXT("n_power")) { Row(Beam, X * -1, X, 3); for (int32 K = 0; K < 12; ++K) A.Add(Catalogue, TEXT("battery"), FIntVector(K / 4 * 2 - 2, K % 2 * 2 - 2, K / 2 % 2 * 2 + 2)); }
	if (Name == TEXT("n_way")) { Row(Way, X * -1, X, 3); }
	if (Name == TEXT("n_way_corner")) { Row(Way, X * 0, X, 2); Row(Way, X + Z, Z, 1); }
	if (Name == TEXT("n_way_tee")) { Row(Way, X * -1, X, 3); Row(Way, Z, Z, 1); }
	if (Name == TEXT("n_way_spine")) { Row(Beam, X * -3 - Y, X, 6); Row(Way, X * -3, X, 6); Row(Beam, X * -3 + Y, X, 6); }
	if (Name == TEXT("n_home_1")) { Row(Home, X * 0, X, 1); }
	if (Name == TEXT("n_home_3")) { Row(Home, X * -1, X, 3); }
	if (Name == TEXT("n_home_6")) { Row(Home, X * -1, X, 3); Row(Home, X * -1 + Z, X, 3); }
	if (Name == TEXT("n_home_corner")) { Row(Home, X * -1, X, 3); Row(Home, X + Z, Z, 2); }
	if (Name == TEXT("n_grow")) { Row(TEXT("greenhouse"), X * -1, X, 3); }
	if (Name == TEXT("n_hull"))  // the rooms of a hauler: they stand on a passage, as in the ship
	{
		A.bStation = false;
		Row(TEXT("passage"), X * -2, X, 4);
		Row(TEXT("galley"), X * -2 + Z, X, 1);
		Row(Home, X * -1 + Z, X, 2);
		Row(TEXT("bridge"), X + Z, X, 1);
	}
	return A;
}

void AMercatorStudioMode::Fill()
{
	constexpr int32 C = MercatorGrid::Cell;
	const double Unit = AMercatorBlocks::Unit;
	const FCatalogue Catalogue = FCatalogue::Load();
	auto Put = [&](const FAssembly& A, const FVector& At) 
	{
		AMercatorBlocks* Built = GetWorld()->SpawnActor<AMercatorBlocks>(At, FRotator::ZeroRotator);
		Built->bBlinks = false;
		Built->Build(Catalogue, A);
	};
	// names on one line share one row of beams
	TMap<int32, TArray<const AActor*>> Rows;
	for (const AActor* V : Tagged(this, "Variant"))
	{
		const FVector At = V->GetActorLocation();
		if (V->Tags.Num() != 5)
			continue;
		const FString Id = V->Tags[1].ToString();
		if (Id.StartsWith(TEXT("n_")))
			Put(Sample(Catalogue, Id), FVector(At.X, At.Y + 275, FStrategyCamera::Plane + 550));
		else
			Rows.FindOrAdd(FMath::RoundToInt(At.Y) * 1000 + FMath::RoundToInt(At.X / 15000)).Add(V);
	}
	for (const TPair<int32, TArray<const AActor*>>& Row : Rows)
	{
		const FVector Origin = Row.Value[0]->GetActorLocation();
		FAssembly A;
		A.bStation = true;
		TSet<int32> Beams;
		for (const AActor* V : Row.Value)
		{
			const FComponentType& T = Catalogue.Types[Catalogue.Find(*V->Tags[1].ToString())];
			const int32 Middle = FMath::RoundToInt((V->GetActorLocation().X - Origin.X) / Unit);
			// how it stands on a beam below it, the same rule as in FAssembly::Stands
			TArray<int32> S = {T.Size.X, T.Size.Y, T.Size.Z};
			S.Sort();
			const FIntVector Size = T.bEdge ? FIntVector(S[1], S[0], S[2]) : T.bLong ? FIntVector(S[2], S[1], S[0]) : S[0] < S[1] ? FIntVector(S[1], S[2], S[0]) : FIntVector(S[0], S[1], S[2]);
			for (int32 K = -(Size.X > C ? 2 : 1); K <= (Size.X > C ? 2 : 1); ++K)
				Beams.Add(Middle + K * C);
			if (T.Id == TEXT("beam"))
				continue;
			FPart& P = A.Add(Catalogue, *T.Id, FIntVector(Middle - Size.X / 2, -(Size.Y / 2), C / 2), Size);
			P.Aim = FVector(-0.5, -0.6, -0.45);
			if (T.Id == TEXT("container_tank"))
				P.Good = Catalogue.FindGood(TEXT("Water"));
			if (T.Id == TEXT("container"))
				P.Good = Catalogue.FindGood(TEXT("Electronics"));
		}
		for (const int32 At : Beams)
			A.Add(Catalogue, TEXT("beam"), FIntVector(At - C / 2, -C / 2, -C / 2));
		Put(A, FVector(Origin.X, Origin.Y + 275, FStrategyCamera::Plane));
	}
}

void AMercatorStudioMode::Come(AMercatorPawn& Pawn)
{
	Pawn.View.Nearest = 500.0;
}

void AMercatorStudioMode::BeginPlay()
{
	Super::BeginPlay();
	Fill();
	if (AMercatorPawn* Pawn = Cast<AMercatorPawn>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Come(*Pawn);
		Pawn->View.Set(FVector(0, -3000, FStrategyCamera::Plane), 76000, 90, 65);
	}
}

TArray<FPlayerShot> AMercatorStudioMode::PlayerShots() const
{
	TArray<FPlayerShot> Result;
	// every component alone, for the document about them: -Close=0 the first half, -Close=1 the second
	int32 Half = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("Close="), Half))
	{
		const TArray<AActor*> All = Tagged(this, "Variant");
		for (int32 I = Half; I < All.Num(); I += 2)
		{
			const TArray<FName>& Words = All[I]->Tags;
			if (Words.Num() != 5)
				continue;
			// the camera comes back to its plane, so it looks at the point of the plane that lies behind the middle of the part
			const double Yaw = 112, Pitch = 30, Middle = FCString::Atod(*Words[3].ToString());
			const FVector Look = FRotator(-Pitch, Yaw, 0).Vector(), At = All[I]->GetActorLocation();
			const FVector Part(At.X, At.Y + 275, FStrategyCamera::Plane + Middle);
			const double Behind = Middle / -Look.Z;
			Result.Add({TEXT("Components"), TEXT("c-") + Words[1].ToString().ToLower(), Part + Look * Behind, FCString::Atod(*Words[2].ToString()) + Behind, Yaw, Pitch, TEXT(""), TEXT(""), 1.5});
		}
		return Result;
	}
	for (const AActor* Row : Tagged(this, "Row"))
	{
		const FString Name = TEXT("s1-") + Row->Tags.Last().ToString().ToLower().Replace(TEXT(" "), TEXT("-")).Replace(TEXT(","), TEXT("")).Replace(TEXT(":"), TEXT(""));
		Result.Add({TEXT("Rows"), Name, Row->GetActorLocation(), Name.Contains(TEXT("neighbours")) ? 19000.0 : 11500.0, 90, 36});
	}
	Result.Add({TEXT("Rows"), TEXT("s2-all"), FVector(0, -3000, FStrategyCamera::Plane), 76000, 90, 65});
	return Result;
}

void AMercatorStudioMode::Show(const FPlayerShot& Shot, AMercatorPawn& Pawn)
{
	Come(Pawn);
	Super::Show(Shot, Pawn);
}
