#include "RangeGameMode.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UnrealClient.h"
#include "RangeHUD.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr int32 Floors = 3;
    constexpr int32 Width = 5; // Four corner posts followed by one slab.
    constexpr int32 All = (1 << (Floors * Width)) - 1;
    const FString FractureRangeSaveSlot(TEXT("FractureRange_v1"));

    int32 Resolve(int32 Mask)
    {
        for (int32 Base = 0; Base < Floors * Width; Base += Width)
        {
            int32 Supports = 0;
            for (int32 I = Base; I < Base + 4; ++I)
                if (!(Mask & (1 << I))) ++Supports;

            // Losing a slab detaches everything above it, including the next posts.
            if (Supports < 2 || (Mask & (1 << (Base + 4))))
                return Mask | (All & ~((1 << (Base + 4)) - 1));
        }
        return Mask;
    }
}

ARangeGameMode::ARangeGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
    DefaultPawnClass = ADefaultPawn::StaticClass();
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    Cube = Mesh.Object;
    HUDClass = ARangeHUD::StaticClass();
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    BaseMaterial = Mat.Object;
}

AStaticMeshActor* ARangeGameMode::Box(FVector Center, FVector Size)
{
    auto* Block = GetWorld()->SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator);
    auto* Mesh = Block->GetStaticMeshComponent();
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetStaticMesh(Cube);
    Block->SetActorScale3D(Size / 100.0);
    Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    return Block;
}

void ARangeGameMode::BeginPlay()
{
    Super::BeginPlay();
    BuildYard();
    Box(FVector(0,0,-55), FVector(50000,50000,100))->GetStaticMeshComponent()->SetMaterial(0,Paint(0x464f55));
    Box(FVector(0,0,-2.5),FVector(1800,1600,5))->GetStaticMeshComponent()->SetMaterial(0,Paint(0x858888));
    Rebuild(0);
    if (FParse::Param(FCommandLine::Get(),TEXT("RangeCapture"))) CaptureTime=0;
    ResetView();
    UE_LOG(LogTemp, Display, TEXT("Fracture range ready: %d parts"), Parts.Num());
    if (FParse::Param(FCommandLine::Get(), TEXT("RangeSmokeTest")))
        TestTime = 0.f;
}

void ARangeGameMode::ResetView()
{
    if (auto* PC = GetWorld()->GetFirstPlayerController())
    {
        if (APawn* Pawn = PC->GetPawn())
            Pawn->SetActorLocation(FVector(-930,-1320,820));
        PC->SetControlRotation(FRotator(-12,54.8,0));
    }
}

void ARangeGameMode::Rebuild(int32 Mask)
{
    for (auto& Part : Parts)
        if (IsValid(Part.Get())) Part->Destroy();
    Parts.Reset();
    Removed = Resolve(Mask);
    for (int32 Level = 0; Level < Floors; ++Level)
    {
        const double Z = Level * 330.0;
        for (int32 I = 0; I < Width; ++I)
        {
            const bool Slab = I == 4;
            const FVector Position = Slab ? FVector(0,0,Z+315) :
                FVector(I & 1 ? 370 : -370, I & 2 ? 270 : -270, Z+150);
            const FVector Size = Slab ? FVector(840,640,30) : FVector(60,60,300);
            auto* Piece = (Removed & (1 << Parts.Num())) ? nullptr : Box(Position,Size);
            if (Piece) Piece->GetStaticMeshComponent()->SetMaterial(0,Paint(Slab ? 0xd3d1c5 : 0xd58a41));
            if (Piece && !Slab)
            {
                // Paint bands follow the post when it becomes a rigid body.
                for(int Band=0; Band<3; ++Band)
                {
                    auto* Trim=NewObject<UStaticMeshComponent>(Piece);
                    Trim->SetMobility(EComponentMobility::Movable);
                    Trim->SetStaticMesh(Cube);
                    Trim->SetMaterial(0,Paint(Band==1 ? 0xffb226 : 0x32373a));
                    Trim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Trim->SetupAttachment(Piece->GetRootComponent());
                    Trim->SetRelativeLocation(FVector(0,0,-38+Band*4));
                    Trim->SetRelativeScale3D(FVector(1.02,1.02,.04));
                    Trim->RegisterComponent();
                }
            }
            Parts.Add(Piece);
        }
    }
}

void ARangeGameMode::RemovePart(int32 Index)
{
    const int32 Before = Removed;
    Removed = Resolve(Removed | (1 << Index));
    Parts[Index]->Destroy();
    Parts[Index] = nullptr;
    for (int32 I = 0; I < Parts.Num(); ++I)
    {
        if (((Before ^ Removed) & (1 << I)) && Parts[I])
        {
            auto* Mesh = Parts[I]->GetStaticMeshComponent();
            Mesh->SetSimulatePhysics(true);
            Mesh->WakeAllRigidBodies();
        }
    }
}

void ARangeGameMode::Display(const FString& Message)
{
    if (GEngine) GEngine->AddOnScreenDebugMessage(21, 3.f, FColor::Yellow, Message);
}

void ARangeGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (CaptureTime >= 0.f)
    {
        ResetView();
        const float Previous = CaptureTime;
        CaptureTime += FMath::Min(DeltaSeconds,.05f);
        if (Previous < 3 && CaptureTime >= 3)
            FScreenshotRequest::RequestScreenshot(TEXT("RangePreview.png"),true,false);
        if (CaptureTime > 5) FPlatformMisc::RequestExit(false);
    }
    if (TestTime >= 0.f)
    {
        TestTime += DeltaSeconds;
        if (!Removed && TestTime > .25f)
        {
            RemovePart(0);
            RemovePart(1);
            RemovePart(2);
        }
        if (TestTime > 2.f)
        {
            const double Z = Parts.Last()->GetActorLocation().Z;
            const bool bPassed = Cube && Parts.Num() == 15 && Z < 900.0 && Z > 0.0;
            UE_LOG(LogTemp, Display, TEXT("RangeSmokeTest %s roof Z=%.1f cm (start 975)"), bPassed ? TEXT("PASS") : TEXT("FAIL"), Z);
            TestTime = -1.f;
            FPlatformMisc::RequestExitWithStatus(false, bPassed ? 0 : 1);
        }
        return;
    }
    auto* PC = GetWorld()->GetFirstPlayerController();
    if (!PC) return;
    if (PC->WasInputKeyJustPressed(EKeys::Home)) ResetView();
    if (PC->WasInputKeyJustPressed(EKeys::R)) Rebuild(0);
    if (PC->WasInputKeyJustPressed(EKeys::K))
    {
        auto* Save = NewObject<URangeSave>();
        Save->Removed = Removed;
        Display(UGameplayStatics::SaveGameToSlot(Save, FractureRangeSaveSlot, 0) ? TEXT("Saved") : TEXT("Save failed"));
    }
    if (PC->WasInputKeyJustPressed(EKeys::L))
    {
        auto* Save = Cast<URangeSave>(UGameplayStatics::LoadGameFromSlot(FractureRangeSaveSlot,0));
        if (Save && Save->Removed >= 0 && Save->Removed <= All)
        {
            Rebuild(Save->Removed);
            Display(TEXT("Loaded"));
        }
        else Display(TEXT("No valid save"));
    }
    if (!PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)) return;
    FVector Eye;
    FRotator Aim;
    PC->GetPlayerViewPoint(Eye,Aim);
    FHitResult Hit;
    FCollisionQueryParams Query;
    Query.AddIgnoredActor(PC->GetPawn());
    if (GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye + Aim.Vector()*10000, ECC_Visibility, Query))
        for (int32 I = 0; I < Parts.Num(); ++I)
            if (Parts[I] && Parts[I].Get() == Hit.GetActor() && !(Removed & (1 << I)))
            {
                RemovePart(I);
                break;
            }
}
