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
    BuildTank();
    Rebuild(42);
    Capture=FParse::Param(FCommandLine::Get(),TEXT("RangeCapture"));
    if(Capture||FParse::Param(FCommandLine::Get(),TEXT("RangeSmokeTest")))TestTime=0;
    ResetView();
    if(auto* PC=GetWorld()->GetFirstPlayerController()){
        PC->SetShowMouseCursor(true);
        PC->CurrentMouseCursor=EMouseCursor::Crosshairs;
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
        PC->SetIgnoreLookInput(true);
    }
    UE_LOG(LogTemp,Display,TEXT("Fracture range ready: %d parts"),Pieces.Num());
}
void ARangeGameMode::ResetView()
{
    if(auto* PC=GetWorld()->GetFirstPlayerController()){
        if(APawn* Pawn=PC->GetPawn())Pawn->SetActorLocation({-2050,-1140,1040});
        PC->SetControlRotation(FRotator(-17,38,0));
    }
}

void ARangeGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC||!Tracer)return;
    AdvanceShot(DeltaSeconds);
    const FVector DemoPoint(-420,0,315);
    auto Demo=[&](float Old,float Now){
        if(Old<2&&Now>=2)Fire(DemoPoint);
        if(Old<4.7f&&Now>=4.7f)Fire({-370,270,150});
        if(Old<6&&Now>=6)Fire({-370,-270,150});
    };
    if(TestTime>=0){
        const float Old=TestTime;
        TestTime+=FMath::Min(.05f,DeltaSeconds);
        ResetView();
        if(Capture&&Old<1.3f&&TestTime>=1.3f)
            FScreenshotRequest::RequestScreenshot(TEXT("TankReady.png"),true,false);
        Demo(Old,TestTime);
        if(Capture&&Old<4&&TestTime>=4)
            FScreenshotRequest::RequestScreenshot(TEXT("TankImpact.png"),true,false);


        if(Capture&&Old<9&&TestTime>=9)
            FScreenshotRequest::RequestScreenshot(TEXT("TankCollapse.png"),true,false);
        if(TestTime>10){
            int Fallen=0;
            for(const auto& P:Pieces)if(P.Level==2&&P.Post<0&&P.Mesh->GetComponentLocation().Z<900)Fallen++;
            const bool Pass=Fallen>0&&Debris.Num()==48;
            UE_LOG(LogTemp,Display,TEXT("RangeSmokeTest %s pieces=%d debris=%d roof fallen=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),Pieces.Num(),Debris.Num(),Fallen);
            FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
            TestTime=-1;
        }
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::Home))ResetView();
    if(PC->WasInputKeyJustPressed(EKeys::R))Rebuild(FMath::Rand());
    if(PC->WasInputKeyJustPressed(EKeys::K))SaveState();
    if(PC->WasInputKeyJustPressed(EKeys::L))LoadState();
    if(PC->WasInputKeyJustPressed(EKeys::M))Manual=!Manual;
    if(PC->WasInputKeyJustPressed(EKeys::T))UGameplayStatics::SetGlobalTimeDilation(this,UGameplayStatics::GetGlobalTimeDilation(this)<.9f?1.f:.25f);
    if(PC->WasInputKeyJustPressed(EKeys::F)){
        Rebuild(42);ResetView();Manual=false;DemoTime=1.65f;
        Status=TEXT("Демонстрация · три выстрела");
    }
    if(DemoTime>=0){
        const float Old=DemoTime;
        DemoTime+=FMath::Min(.05f,DeltaSeconds);
        Demo(Old,DemoTime);
        if(DemoTime>=6.1f)DemoTime=-1;
        return;
    }
    const bool Turn=PC->IsInputKeyDown(EKeys::RightMouseButton);
    if(Turn!=Looking){
        Looking=Turn;
        PC->SetShowMouseCursor(!Turn);
        if(Turn){PC->ResetIgnoreLookInput();PC->SetInputMode(FInputModeGameOnly());}
        else{PC->SetIgnoreLookInput(true);PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));}
    }
    if(Looking||Flying)return;
    FHitResult Hit;
    if(!PC->GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility),false,Hit))return;
    if(!Manual){
        AimAt(Hit.ImpactPoint);
        if(PC->IsInputKeyDown(EKeys::LeftMouseButton)||PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))Fire(Hit.ImpactPoint);
    }else if(PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)){
        Impact(Hit.GetComponent(),Hit.ImpactPoint,FVector::ZeroVector);
    }
}
