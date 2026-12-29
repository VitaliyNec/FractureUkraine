#include "RangeGameMode.h"
#include "InputKeyEventArgs.h"
#include "Components/BoxComponent.h"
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
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "HAL/IConsoleManager.h"
#include "ProceduralMeshComponent.h"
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
    if(Size.X>=1800&&Size.Y>=1600)Mesh->ComponentTags.Add(TEXT("RoadBed"));
    Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    return Block;
}

void ARangeGameMode::BeginPlay()
{
    Super::BeginPlay();
    if(FParse::Param(FCommandLine::Get(),TEXT("RideCapture")))RideClock=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("ExitTest")))ExitTest=true;
    BuildYard();
    InitCity();LoadForest();BuildSteel();
    if(FParse::Param(FCommandLine::Get(),TEXT("MobilityCapture")))TestDrive=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("CityCapture")))CityClock=0;
    Box(FVector(0,0,-90), FVector(1100000,1100000,100))->GetStaticMeshComponent()->SetMaterial(0,Paint(0x898868));
    Box(FVector(0,0,-55), FVector(6100,5700,100))->GetStaticMeshComponent()->SetMaterial(0,Paint(0x464f55));
    Box(FVector(0,0,-2.5),FVector(1800,1600,5))->GetStaticMeshComponent()->SetMaterial(0,Paint(0x858888));
    BuildTank();StartAudio();InitGuards();BuildRival();BuildBTR();
    InitStreet();
    if(FParse::Param(FCommandLine::Get(),TEXT("CrossingCapture"))||FParse::Param(FCommandLine::Get(),TEXT("KerbCapture"))){CrossTime=0;Duel=Hostiles=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("FarCapture"))){FarTime=0;Duel=Hostiles=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("RamCapture"))){RamClock=0;Duel=Hostiles=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("StreetCapture"))||FParse::Param(FCommandLine::Get(),TEXT("FleetCapture"))){StreetClock=0;Duel=Hostiles=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("HuntCapture"))){
        HuntTest=true;WatchRival=true;Reload=1.2f;Hostiles=false;
        RelocateTest=FParse::Param(FCommandLine::Get(),TEXT("Relocate"));
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("DuelCapture"))){AutoDuel=true;DuelClock=0;Reload=1.3f;}
    if(FParse::Param(FCommandLine::Get(),TEXT("ModuleCapture"))){ModuleFrame=0;Duel=Hostiles=false;}
    RawMotion=FParse::Param(FCommandLine::Get(),TEXT("RawCapture"));
    if(RawMotion||FParse::Param(FCommandLine::Get(),TEXT("DriveAACapture"))){MotionFrame=0;Hostiles=Duel=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("StabilityCapture"))){StabilityFrame=0;Hostiles=Duel=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("DamageCapture"))){
        DamageClock=0;Hostiles=false;Reload=.25f;
        TestBarrier=Box({-1894,-5700,155},{630,85,510});
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("GuardCapture")))GuardClock=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("ArmsCapture"))){ArmsTime=0;Duel=false;Hostiles=true;}
    if(FParse::Param(FCommandLine::Get(),TEXT("FootCapture"))){FootTest=0;Duel=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("WorksCapture")))MillTest=0;
    Rebuild(42);
    Capture=FParse::Param(FCommandLine::Get(),TEXT("RangeCapture"));
    if(Capture||FParse::Param(FCommandLine::Get(),TEXT("RangeSmokeTest")))TestTime=0;
    ResetView();
    if(TestTime<0&&CityClock<0&&TestDrive<0)StreetStart();
    if(MillTest>=0)StartWorks();
    if(FParse::Param(FCommandLine::Get(),TEXT("IndustryCapture"))){IndustryClock=0;Duel=Hostiles=false;StartWorks();}
    if(FParse::Param(FCommandLine::Get(),TEXT("PatrolCapture"))){
        PatrolTest=WatchRival=true;Hostiles=false;
        HullRoot->SetWorldLocation({20000,20000,0});
        Turret->SetWorldLocation({20000,20000,184});Barrel->SetWorldLocation(Turret->GetComponentLocation());
    }
    if(auto* PC=GetWorld()->GetFirstPlayerController()){
        PC->SetShowMouseCursor(true);
        PC->CurrentMouseCursor=EMouseCursor::None;
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
        PC->SetIgnoreLookInput(true);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("StrikeCapture"))){StrikeFrame=0;Duel=Hostiles=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("ReloadCapture"))){ReloadClock=0;Duel=Hostiles=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("DaylightCapture"))){MenuFrame=0;Duel=Hostiles=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("HandsCapture"))){HandsTime=0;Duel=Hostiles=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("OptionsCapture")))OptionsTest=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("SoftCapture"))){SoftTest=0;Duel=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("Drive25Capture"))){Frame25=0;Duel=Hostiles=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("BTRCapture")))BTRTest=0;
    if(FParse::Param(FCommandLine::Get(),TEXT("StraightCapture"))){
        StartFrame=0;ReverseProbe=FParse::Param(FCommandLine::Get(),TEXT("ReverseProbe"));
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("FixCapture"))){FixTest=0;Duel=Hostiles=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("BoardCapture"))){BoardFrame=0;Duel=Hostiles=false;}
    Park25();
    if(FParse::Param(FCommandLine::Get(),TEXT("WalkCapture"))){WalkFrame29=0;Duel=Hostiles=false;}
    if(FParse::Param(FCommandLine::Get(),TEXT("WheelCapture"))){WheelFrame29=0;Duel=Hostiles=false;}
    UpdateOptions(false);
    if(FarTime>=0&&FParse::Param(FCommandLine::Get(),TEXT("High25"))){Profile=2;DistanceIndex=2;UpdateOptions(false,true);}
    if(FParse::Param(FCommandLine::Get(),TEXT("StructureCapture"))){StructureClock=0;Hostiles=Duel=false;}
    UE_LOG(LogTemp,Display,TEXT("Fracture range ready: %d parts"),Pieces.Num());
}
void ARangeGameMode::ResetView()
{
    if(auto* PC=GetWorld()->GetFirstPlayerController()){
        if(APawn* Pawn=PC->GetPawn()){Pawn->SetActorLocation({-2050,-1140,1040}); if(auto* Move=Pawn->GetMovementComponent())Move->StopMovementImmediately();}
        PC->SetControlRotation(FRotator(-17,38,0));
    }
}

void ARangeGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const double Real29=FPlatformTime::Seconds();
    if(LastReal29>0&&Real29-LastReal29>.25&&Real29>SlowReport29){
        SlowReport29=Real29+1;
        UE_LOG(LogTemp,Warning,TEXT("FrameGap %.0fms foot=%d driver=%d hp=%d menu=%d"),(Real29-LastReal29)*1000,int(OnFoot),Driver25,Health,int(Options));
    }
    LastReal29=Real29;
    if(!Options&&!AtWorks){Warm32();if(DeltaSeconds<.04f)PreparePanels31();}
    if(Protected30){
        const auto P=Cars.IsValidIndex(Driver25)?Cars[Driver25].Pos:OnFoot?FootEye:HullRoot->GetComponentLocation();
        if(Shots!=Shots30||FVector::Dist2D(P,Base30)>2200||GuardClock>=0||DuelClock>=0||AtWorks)Protected30=false;
    }
    if(WalkFrame29>=0)CheckWalk29();
    SampleRate();
    if(MenuFrame>=0)TestDaylight();
    ServoAudio(DeltaSeconds);
    if(MenuInput(DeltaSeconds))return;
    StepFragments(DeltaSeconds);
    if(StrikeFrame>=0){TestStrikes();return;}
    TickBrass(DeltaSeconds);
    if(ReloadClock>=0)TestReload(DeltaSeconds);
    DrawStreak(DeltaSeconds);
    if(!Following||WatchRival||OnFoot||DuelClock>=0||GuardClock>=0||RideClock>=0||TestDrive>=0||CityClock>=0)HasSight=false;
    ViewRange(DeltaSeconds);
    Traffic(DeltaSeconds);StepBody(DeltaSeconds);Settle25(DeltaSeconds);
    DriftDust(DeltaSeconds);
    BreakFallingSlabs();StepSteel(DeltaSeconds);
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC||!Tracer)return;
    int32 VW=0,VH=0; PC->GetViewportSize(VW,VH);
    float MX=0,MY=0;
    const bool OnExit=PC->GetMousePosition(MX,MY)&&MX>VW-177&&MX<VW-20&&MY>=24&&MY<=68;
    if(PC->WasInputKeyJustPressed(EKeys::Escape)||(!OnFoot&&OnExit&&PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))||(ExitTest&&GetWorld()->GetTimeSeconds()>3.)){
        ExitDemo();return;
    }
    if(APawn* Pawn=PC->GetPawn()){
        if(auto* Movement=Cast<UFloatingPawnMovement>(Pawn->GetMovementComponent())){
            const float SpeedScale=FMath::Clamp(float(Pawn->GetActorLocation().Z/3000.),1.f,22.f);
            Movement->MaxSpeed=1200*SpeedScale;
            Movement->Acceleration=5000*SpeedScale;
            Movement->Deceleration=7000*SpeedScale;
        }
    }
    const bool FreePlay=TestTime<0&&GuardClock<0&&DemoTime<0&&TestDrive<0&&RideClock<0&&CityClock<0&&DuelClock<0&&!WatchRival;
    if(HandsTime>=0)TestHands(DeltaSeconds);
    StepArms(DeltaSeconds);
    if(AAHold>0&&(OnFoot||!Following))MovingAA(DeltaSeconds);
    if(WheelFrame29>=0){CheckWheels29();return;}
    if(Frame25>=0){TestDrive25();return;}
    if(BTRTest>=0){TestBTR(DeltaSeconds);return;}
    if(StartFrame>=0){
        ++StartFrame;
        const FKey Key=ReverseProbe?EKeys::S:EKeys::W;
        if(StartFrame==2){
            StartPoint=HullRoot->GetComponentLocation();
            StartHeading=HullRoot->GetComponentRotation().Yaw;
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,IE_Pressed,FPlatformTime::Cycles64()));
        }
        if(StartFrame>2){
            const auto Delta=HullRoot->GetComponentLocation()-StartPoint;
            const auto Forward=FRotator(0,StartHeading,0).Vector();
            const double ProbeDistance=Delta|Forward;
            const double Side=FMath::Abs(Delta|FVector(-Forward.Y,Forward.X,0));
            const double Turn=FMath::Abs(FRotator::NormalizeAxis(HullRoot->GetComponentRotation().Yaw-StartHeading));
            if(StartFrame%30==0)UE_LOG(LogTemp,Display,TEXT("StartProbe frame=%d key=%d travel=%.1f lateral=%.2f yaw=%.2f orbit=%.2f tracks=%d/%d hp=%d"),StartFrame,int(PC->IsInputKeyDown(Key)),ProbeDistance,Side,Turn,double(Orbit),PartHP[0],PartHP[1],HullHP);
            if(StartFrame==60||StartFrame==180)FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("StartProbe%s%d.png"),ReverseProbe?TEXT("S"):TEXT("W"),StartFrame),true,false);
            if(StartFrame<=120)StartOK&=Following&&Turn<.1&&Side<2&&PC->IsInputKeyDown(Key);
            if(StartFrame==120)StartOK&=ProbeDistance*(ReverseProbe?-1:1)>250;
            if(StartFrame==300){
                UE_LOG(LogTemp,Display,TEXT("StartTest %s"),StartOK?TEXT("PASS"):TEXT("FAIL"));
                FPlatformMisc::RequestExitWithStatus(false,StartOK?0:1);
            }
        }
    }
    if(FixTest>=0){TestFix(DeltaSeconds);return;}
    if(FreePlay&&Driver25<0&&!OnFoot&&PC->WasInputKeyJustPressed(EKeys::X)){
        ResetCity();Rebuild(42);East25=true;StartWorks();
    }
    if(FreePlay&&Driver25<0&&!OnFoot&&PC->WasInputKeyJustPressed(EKeys::Z)){
        ResetCity();Rebuild(42);
        if(AtWorks)StreetStart();else StartWorks();
    }
    if(BoardFrame>=0){
        ++BoardFrame;
        if(BoardFrame==8&&OnFoot){
            for(const auto& Car:Cars)if(!Car.Span&&!Car.Wreck&&!Car.Root->GetOwner()->IsHidden()&&FVector::Dist2D(Car.Pos,HullRoot->GetComponentLocation())<2400){
                FootEye=Car.Pos+(FVector::UpVector^Car.Dir)*180+FVector(0,0,163);
                PC->GetPawn()->SetActorLocation(FootEye);
                if(Nearby25()>=0)break;
            }
        }
        if(BoardFrame==3||BoardFrame==4||BoardFrame==10||BoardFrame==11)
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::E,
                (BoardFrame==3||BoardFrame==10)?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));
        if(BoardFrame==16){
            bool BoardOK=Driver25>=0&&!OnFoot;
            for(bool Heavy:{false,true})for(int Hz:{30,60,120}){
                FCarRide Rig;
                Rig.Step(1./Hz,0,0,0,0,0,0,Heavy);
                for(int K=0;K<Hz/5;++K)Rig.Step(1./Hz,14,0,0,0,0,0,Heavy);
                const double Peak=Rig.Z;
                BoardOK&=Rig.Roll>.01&&Rig.Pitch>.005&&Peak>1;
                for(int K=0;K<Hz*2;++K)Rig.Step(1./Hz,0,0,0,0,0,0,Heavy);
                BoardOK&=FMath::Abs(Rig.Z)<.1&&FMath::Abs(Rig.Roll)<.001&&FMath::Abs(Rig.Pitch)<.001;
                UE_LOG(LogTemp,Display,TEXT("SpringProbe heavy=%d hz=%d rise=%.2f rest=%.3f"),int(Heavy),Hz,Peak,Rig.Z);
            }
            UE_LOG(LogTemp,Display,TEXT("BoardTest %s driver=%d"),BoardOK?TEXT("PASS"):TEXT("FAIL"),Driver25);
            FPlatformMisc::RequestExitWithStatus(false,BoardOK?0:1);
        }
    }
    if(FreePlay&&PC->WasInputKeyJustPressed(EKeys::E))ToggleFoot();
    if(Driver25>=0){
        Drive25(DeltaSeconds);
        WaveBanner(DeltaSeconds);UpdateRival(DeltaSeconds);UpdateBTR(DeltaSeconds);AdvanceShot(DeltaSeconds);
        UpdateTrees(DeltaSeconds);UpdateAudio(DeltaSeconds);UpdateGuards(DeltaSeconds);
        return;
    }
    if(FreePlay&&OnFoot){
        WaveBanner(DeltaSeconds);UpdateRival(DeltaSeconds);UpdateBTR(DeltaSeconds);AdvanceShot(DeltaSeconds);
        const double BeginForest=FPlatformTime::Seconds();
    UpdateTrees(DeltaSeconds);
    if(FarTime>1)ForestPeak=FMath::Max(ForestPeak,1000*(FPlatformTime::Seconds()-BeginForest));UpdateAudio(DeltaSeconds);UpdateGuards(DeltaSeconds);
        InfantryTick(DeltaSeconds);
        if(FootTest>=0)TestInfantry(DeltaSeconds);
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::F8)){
        StableAA=!StableAA;
        if(auto* Sharp=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen")))
            Sharp->Set(0.f,ECVF_SetByCode);
        if(auto* AA=IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod")))
            AA->Set(StableAA?0:2,ECVF_SetByCode);
        Status=StableAA?TEXT("F8  ·  Сглаживание в движении"):TEXT("F8  ·  Временное сглаживание TAA");
    }
    WaveBanner(DeltaSeconds);
    if(TestTime<0&&GuardClock<0&&DemoTime<0&&TestDrive<0&&RideClock<0&&CityClock<0){
        if(PC->WasInputKeyJustPressed(EKeys::O)){
            if(DuelClock>=0){DuelClock=-1;Following=true;ChaseCamera();}
            else{ResetCity();Rebuild(42);DuelClock=0;StreetStart();Duel=true;Manual=false;Reload=1.3f;}
        }
        if(DuelClock<0&&PC->WasInputKeyJustPressed(EKeys::U)){const int PreviousHP=HullHP;
            float PreviousBurn=Burn[1],PreviousLock=LockTime;
            Duel=!Duel;ResetRival();
            HullHP=PreviousHP;Burn[1]=PreviousBurn;LockTime=PreviousLock;Banner->SetVisibility(HullHP>0);
            if(Duel)HideRivalStart();}
    }
    UpdateRival(DeltaSeconds);
    UpdateBTR(DeltaSeconds);
    if(DamageClock>=0){
        DamageClock+=FMath::Min(DeltaSeconds,.05f);
        if(TestBarrier&&DamageClock>.95f){
            BlockedShot=RoundAge<0&&HullHP==100&&Reload<0;
            TestBarrier->Destroy();TestBarrier=nullptr;
        }
        if(RoundAge<0)Reload=FMath::Min(Reload,.46f);
        if(Burn[1]>.65f||DamageClock>9){
            bool Pass=BlockedShot&&HullHP==0&&RivalHP==100&&Burn[1]>0;
            Fire(Opponent->GetComponentLocation());MoveHull(.05f,1,0);
            Pass=Pass&&!Flying&&DriveSpeed==0;
            ResetCity();
            Pass=Pass&&HullHP==100&&Banner->IsVisible()&&Burn[1]<0;
            UE_LOG(LogTemp,Display,TEXT("DamageTest %s cover=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),BlockedShot);
            FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
        }
        return;
    }
    if(ModuleFrame>=0){CheckModules();return;}
    if(MotionFrame>=0){
        if(MotionFrame==0){Profile=1;UpdateOptions(false,true);}
        ++MotionFrame;
        Drive(1.f/60,MotionFrame>60?.14f:0.f,0);
        ChaseCamera();
        if(!RawMotion)MovingAA(1.f/60);
        if(MotionFrame>=97&&MotionFrame<113)
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("%s%d.png"),RawMotion?TEXT("Raw"):TEXT("DriveAA"),MotionFrame),true,false);
        if(MotionFrame==112)UE_LOG(LogTemp,Display,TEXT("DriveTest speed=%.1f aa=%d"),DriveSpeed,IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"))->GetInt());
        if(MotionFrame>116)FPlatformMisc::RequestExitWithStatus(false,DriveSpeed>190?0:1);
        return;
    }
    if(StabilityFrame>=0){
        StabilityFrame++;
        if(StabilityFrame==1||StabilityFrame==46||StabilityFrame==91){
            Profile=StabilityFrame/45;DistanceIndex=2*Profile;
            // Exercise the same profile changes without modifying the player's config.
            UpdateOptions(false,true);ShowFPS=false;
        }
        if(StabilityFrame==40||StabilityFrame==85||StabilityFrame==140)
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Day11%d.png"),Profile),true,false);
        Drive(DeltaSeconds,0,0);ChaseCamera();
        if(StabilityFrame<=140)PC->SetControlRotation(FRotator(8,-90,0));
        if(StabilityFrame>=251&&StabilityFrame<=258)
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Still%d.png"),StabilityFrame-100),true,false);
        if(StabilityFrame==158)UE_LOG(LogTemp,Display,TEXT("AA runtime=%d"),IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"))->GetInt());
        if(StabilityFrame>265)FPlatformMisc::RequestExitWithStatus(false,0);
        return;
    }
    AdvanceShot(DeltaSeconds);const double BeginForest=FPlatformTime::Seconds();
    UpdateTrees(DeltaSeconds);
    if(FarTime>1)ForestPeak=FMath::Max(ForestPeak,1000*(FPlatformTime::Seconds()-BeginForest));UpdateAudio(DeltaSeconds);
    if(Duel&&DuelClock<0&&GuardClock<0&&TestDrive<0&&RideClock<0&&TestTime<0&&DemoTime<0&&CityClock<0&&PC->WasInputKeyJustPressed(EKeys::P)){
        WatchRival=!WatchRival;Following=true;DriveSpeed=0;Motion=0;
        if(!WatchRival)ChaseCamera();
    }
    if(WatchRival){
        if(PC->WasInputKeyJustPressed(EKeys::R)){ResetCity();Rebuild(42);StreetStart();return;}
        Observe(DeltaSeconds);return;
    }
    if(DuelClock>=0){DuelDemo(DeltaSeconds);return;}
    if(TestTime<0&&CityClock<0&&TestDrive<0&&RideClock<0&&PC->WasInputKeyJustPressed(EKeys::I)){
        if(ShowGuard){ShowGuard=false;GuardClock=-1;Following=true;ChaseCamera();}
        else{
            ResetCity();Rebuild(42);StreetStart();
            GuardClock=0;ShowGuard=true;Hostiles=true;Manual=false;SawCover=false;SawReturn=false;
        }
    }
    if(!ShowGuard&&PC->WasInputKeyJustPressed(EKeys::Y)){Hostiles=!Hostiles;GuardTimer=0;}
    UpdateGuards(DeltaSeconds);
    if(SoftTest>=0){TestSoft(DeltaSeconds);return;}
    if(FarTime>=0){
        const FVector Origin(-68800,-60901,-39);
        if(FarTime==0){HullRoot->SetWorldLocationAndRotation(Origin,FRotator(0,-176.772,0));SurfaceReady=false;DriveSpeed=1450;}
        double Now=FPlatformTime::Seconds();
        if(FarTime>1)FarFrames.Add((Now-LastFrame)*1000);
        LastFrame=Now;
        FarTime+=DeltaSeconds;
        Drive(DeltaSeconds,1,0);ChaseCamera();
        if(FarTime>14&&FarFrames.Num()>10){
            FarFrames.Sort();
            double M=FVector::Dist2D(Origin,HullRoot->GetComponentLocation())*.01;
            bool Ok=M>172;
            UE_LOG(LogTemp,Display,TEXT("FarTest %s metres=%.1f frames=%d p50=%.2f p99=%.2f peak=%.2f forestPeak=%.2f"),Ok?TEXT("PASS"):TEXT("FAIL"),M,FarFrames.Num(),FarFrames[FarFrames.Num()/2],FarFrames[int(.99*FarFrames.Num())],FarFrames.Last(),ForestPeak);
            FPlatformMisc::RequestExitWithStatus(false,Ok?0:1);
        }
        return;
    }
    if(CrossTime>=0){
        if(!FParse::Param(FCommandLine::Get(),TEXT("KerbCapture"))){CheckCrossing(DeltaSeconds);return;}
        const FVector Junction(-12707.76,-7331.27,0);
        PC->GetPawn()->SetActorLocation(Junction+FVector(0,0,1760));
        PC->SetControlRotation(FRotator(-89.9,-174,0));
        double Last=CrossTime;CrossTime+=FMath::Min(.05f,DeltaSeconds);
        if(Last<1.4&&CrossTime>=1.4)FScreenshotRequest::RequestScreenshot(TEXT("Junction16.png"),true,false);
        if(CrossTime>1.85){
            FCollisionQueryParams Q; int Curbs=0,Hits=0;
            for(auto P:{FVector(-12784.68,-6810.21,0),FVector(-12639.92,-7822.70,0),FVector(3053.01,14460.12,0),FVector(3014.51,14888.22,0)}){
                TArray<FHitResult> Samples;
                GetWorld()->LineTraceMultiByObjectType(Samples,P+FVector(0,0,80),P-FVector(0,0,65),
                    FCollisionObjectQueryParams(ECC_WorldStatic),Q);
                double Bed=PavementZ(P);
                for(const auto& Hit:Samples)if(Hit.GetComponent()&&Hit.GetComponent()->ComponentHasTag(TEXT("RoadBed")))
                    Bed=FMath::Max(Bed,Hit.ImpactPoint.Z);
                UE_LOG(LogTemp,Display,TEXT("Road surface %.1f,%.1f z=%.2f"),P.X,P.Y,Bed);
                if(Bed> -30)Hits++;
                if(Bed>4)Curbs++;
            }
            FHitResult SideHit;
            // Midpoint between opposite corners of the first intact 22 cm kerb.
            const FVector Control(7994.149,-29836.223,0);
            bool Ok=Hits==4&&!Curbs&&GetWorld()->LineTraceSingleByChannel(SideHit,Control+FVector(0,0,45),Control-FVector(0,0,45),ECC_GameTraceChannel1,Q)
                &&SideHit.GetComponent()&&SideHit.GetComponent()->ComponentHasTag(TEXT("Kerb"))&&FMath::Abs(SideHit.ImpactPoint.Z-9)<.1;
            UE_LOG(LogTemp,Display,TEXT("KerbTest %s probes=%d raised=%d intact=%.2f"),Ok?TEXT("PASS"):TEXT("FAIL"),Hits,Curbs,SideHit.ImpactPoint.Z);
            FPlatformMisc::RequestExitWithStatus(false,Ok?0:1);
        }
        return;
    }
    if(RamClock>=0){CheckRam(DeltaSeconds);return;}
    if(StreetClock>=0){CheckStreet(DeltaSeconds);return;}
    if(StructureClock>=0){TestStructure(DeltaSeconds);return;}
    if(IndustryClock>=0){TestIndustry(DeltaSeconds);return;}
    if(FootTest>=0||MillTest>=0){TestInfantry(DeltaSeconds);return;}
    if(GuardClock>=0){GuardTest(DeltaSeconds);return;}
    if(TestTime<0&&CityClock<0&&TestDrive<0&&PC->WasInputKeyJustPressed(EKeys::J)){
        if(ShowRide){ShowRide=false;RideClock=-1;ResetCity();StreetStart();}
        else{ResetCity();Rebuild(42);ParkTank();ShowRide=true;RideClock=0;Manual=false;}
    }
    if(RideClock>=0){RideTest(DeltaSeconds);return;}
    if(TestTime<0&&CityClock<0&&PC->WasInputKeyJustPressed(EKeys::H)){
        if(ShowDrive){ShowDrive=false;TestDrive=-1;Following=true;}
        else{ResetCity();Rebuild(42);ParkTank();ShowDrive=true;TestDrive=0;Manual=false;}
    }
    if(TestDrive>=0){MobilityTest(DeltaSeconds);return;}
    if(TestTime<0&&PC->WasInputKeyJustPressed(EKeys::G)){
        if(CityShow){CityClock=-1;CityShow=false;Following=true;}
        else{
            ResetCity();Rebuild(42);ParkTank();CityShow=true;CityClock=0;Manual=false;
            Status=TEXT("Демонстрация в городе  ·  G для выхода");
        }
    }
    if(CityClock>=0){CityTest(DeltaSeconds);return;}
    if(TestTime<0&&DemoTime<0){
        float Gas=float(PC->IsInputKeyDown(EKeys::Up))-float(PC->IsInputKeyDown(EKeys::Down));
        float Steer=float(PC->IsInputKeyDown(EKeys::Right))-float(PC->IsInputKeyDown(EKeys::Left));
        if(Following){
            Gas=FMath::Clamp(Gas+float(PC->IsInputKeyDown(EKeys::W))-float(PC->IsInputKeyDown(EKeys::S)),-1.f,1.f);
            Steer=FMath::Clamp(Steer+float(PC->IsInputKeyDown(EKeys::D))-float(PC->IsInputKeyDown(EKeys::A)),-1.f,1.f);
            // Recenter the chase camera behind the hull while driving, so the tank never
            // reads as sliding sideways after a mouse orbit.
            if(Gas!=0.f)Orbit=FMath::FInterpConstantTo(Orbit,0.f,DeltaSeconds,240.f);
            if(PC->IsInputKeyDown(EKeys::RightMouseButton)){
                float DX=0,DY=0;PC->GetInputMouseDelta(DX,DY);
                Orbit+=DX*.25;Elevation=FMath::Clamp(Elevation-DY*.23,-4.,63.);
            }
            if(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp))Zoom=FMath::Max(560.,Zoom-95);
            if(PC->WasInputKeyJustPressed(EKeys::MouseScrollDown))Zoom=FMath::Min(1700.,Zoom+95);
            if(APawn* Pawn=PC->GetPawn())if(auto* Move=Pawn->GetMovementComponent())Move->StopMovementImmediately();
        }
        Drive(DeltaSeconds,Gas,Steer);
        MovingAA(DeltaSeconds);
        if(Following)ChaseCamera();
    }
    const FVector DemoPoint(-420,0,315);
    auto Demo=[&](float Old,float Now){
        if(Old<2&&Now>=2)Fire(DemoPoint);
        if(Old<4.7f&&Now>=4.7f)Fire({-370,270,150});
        if(Old<6&&Now>=6)Fire({-370,-270,150});
    };
    auto StreetView=[&](){
        Following=false;
        if(APawn* Pawn=PC->GetPawn()){
            Pawn->SetActorLocation({-750,-6200,270});
            if(auto* Movement=Pawn->GetMovementComponent())Movement->StopMovementImmediately();
        }
        PC->SetControlRotation(FRotator(8,-131,0));
    };
    if(PC->WasInputKeyJustPressed(EKeys::N))StreetView();
    auto TankView=[&](){
        if(APawn* Pawn=PC->GetPawn()){
            Pawn->SetActorLocation({-1650,-15,243});
            if(auto* Movement=Pawn->GetMovementComponent())Movement->StopMovementImmediately();
        }
        PC->SetControlRotation(FRotator(-5,49,0));
    };
    if(PC->WasInputKeyJustPressed(EKeys::B)){Following=!Following;Orbit=0;if(Following)ChaseCamera();}
    auto CityView=[&](){
        Following=false;
        if(APawn* Pawn=PC->GetPawn()){Pawn->SetActorLocation({20000,135000,245000}); if(auto* Move=Pawn->GetMovementComponent())Move->StopMovementImmediately();}
        PC->SetControlRotation(FRotator(-89,0,0));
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
        if(Capture&&TestTime>9.5f)CityView();
        if(Capture&&Old<11&&TestTime>=11)
            FScreenshotRequest::RequestScreenshot(TEXT("Mariupol.png"),true,false);
        if(Capture&&TestTime>11.4f)TankView();
        if(Capture&&Old<12.6f&&TestTime>=12.6f)
            FScreenshotRequest::RequestScreenshot(TEXT("Armor.png"),true,false);
        if(Capture&&TestTime>13.f)StreetView();
        if(Capture&&Old<14.4f&&TestTime>=14.4f)
            FScreenshotRequest::RequestScreenshot(TEXT("Street.png"),true,false);
        if(TestTime>15.f){
            int Fallen=0;
            for(const auto& P:Pieces)if(P.Level==2&&P.Post<0&&P.Mesh->GetComponentLocation().Z<900)Fallen++;
            const bool Pass=Fallen>0&&Debris.Num()==48;
            UE_LOG(LogTemp,Display,TEXT("RangeSmokeTest %s pieces=%d debris=%d roof fallen=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),Pieces.Num(),Debris.Num(),Fallen);
            FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
            TestTime=-1;
        }
        return;
    }
    if(PC->WasInputKeyJustPressed(EKeys::V))CityView();
    if(PC->WasInputKeyJustPressed(EKeys::Home)){Following=false;ResetView();}
    if(PC->WasInputKeyJustPressed(EKeys::R)){ResetCity();Rebuild(FMath::Rand());if(AtWorks)StartWorks();else StreetStart();}
    if(PC->WasInputKeyJustPressed(EKeys::K))SaveState();
    if(PC->WasInputKeyJustPressed(EKeys::L))LoadState();
    if(PC->WasInputKeyJustPressed(EKeys::M))Manual=!Manual;
    if(PC->WasInputKeyJustPressed(EKeys::T))UGameplayStatics::SetGlobalTimeDilation(this,UGameplayStatics::GetGlobalTimeDilation(this)<.9f?1.f:.25f);
    if(PC->WasInputKeyJustPressed(EKeys::F)){
        ResetRival();ParkTank();Rebuild(42);ResetView();Manual=false;DemoTime=1.65f;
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
        if(Turn){if(!Following)PC->ResetIgnoreLookInput();PC->SetInputMode(FInputModeGameOnly());}
        else{PC->ResetIgnoreLookInput();PC->SetIgnoreLookInput(true);PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));}
    }
    const bool Button=MX>VW-340&&MY>=24&&MY<=68;
    PC->CurrentMouseCursor=Button||Manual?EMouseCursor::Default:EMouseCursor::None;
    if(!Flying||Button||Looking)HasSight=false;
    if(Button||Looking||Flying||HullHP<=0||LockTime>0)return;
    FHitResult Hit;
    FVector Origin,Dir;
    if(!PC->DeprojectMousePositionToWorld(Origin,Dir))return;
    FCollisionQueryParams Params;Params.AddIgnoredActor(PC->GetPawn());
    if(!Manual){SightLine(Origin,Dir,PC->IsInputKeyDown(EKeys::LeftMouseButton)||PC->WasInputKeyJustPressed(EKeys::LeftMouseButton));return;}
    bool Solid=GetWorld()->LineTraceSingleByChannel(Hit,Origin,Origin+Dir*1200000.,ECC_Visibility,Params);
    if(Solid&&PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)){
        Impact(Hit.GetComponent(),Hit.ImpactPoint,FVector::ZeroVector);
    }
}

void ARangeGameMode::StreetStart()
{
    AtWorks=false;East25=false;
    SurfaceReady=false;DriveSpeed=0;Following=true;Orbit=0;Elevation=16;Zoom=1020;
    // Starting street in City/Roads.bin. Keep hull, sight and chase view on the same heading.
    const FVector StreetBegin(950,-5910,0),StreetEnd(-12710,-7320,0);
    const FVector AlongStreet=(StreetEnd-StreetBegin).GetSafeNormal2D();
    FVector StartPos=StreetBegin+AlongStreet*3200+FVector(-AlongStreet.Y,AlongStreet.X,0)*125;
    // The scripted two-target infantry regression uses the original courtyard sightline.
    // BoardCapture and StraightCapture exercise the live street spawn.
    const bool Courtyard=FParse::Param(FCommandLine::Get(),TEXT("FootCapture"));
    const FVector Facing=Courtyard?FVector(0,-1,0):AlongStreet;
    if(Courtyard)StartPos=FVector(-2348,-4860,-39);
    Base30=StartPos;Shots30=Shots;
    Protected30=!Courtyard&&GuardClock<0&&BTRTest<0&&DuelClock<0&&ArmsTime<0&&FootTest<0&&!FParse::Param(FCommandLine::Get(),TEXT("HuntCapture"))&&!FParse::Param(FCommandLine::Get(),TEXT("PatrolCapture"));
    StartPos.Z=RoadHeight(StartPos,FCollisionQueryParams());
    HullRoot->SetWorldLocationAndRotation(StartPos,Facing.Rotation());
    Turret->SetWorldLocation(StartPos+FVector(0,0,184));
    Barrel->SetWorldLocation(Turret->GetComponentLocation());
    AimAt(StartPos+Facing*5000+FVector(0,0,184));
    if(BTRRoot&&BTRHP>0){
        FVector BP=StartPos+AlongStreet*5900-FVector(-AlongStreet.Y,AlongStreet.X,0)*275;
        BP.Z=RoadHeight(BP,FCollisionQueryParams());
        BTRRoot->SetWorldLocationAndRotation(BP,(-AlongStreet).Rotation());
    }
    ChaseCamera();
    PrepareStreet();
    Status=TEXT("Танк готов  ·  W вперёд   ·   ПКМ обзор   ·   Колесо зум");
}

