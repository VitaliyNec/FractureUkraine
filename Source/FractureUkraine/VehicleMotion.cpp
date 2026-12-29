#include "RangeGameMode.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "UnrealClient.h"

void ARangeGameMode::BuildTracks()
{
    auto Make=[&](uint32 Color){
        auto* M=NewObject<UInstancedStaticMeshComponent>(HullRoot->GetOwner());
        M->SetupAttachment(HullRoot);
        M->SetStaticMesh(Cube);
        M->SetMaterial(0,Paint(Color));
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->RegisterComponent();
        return M;
    };
    Links=Make(0x34352f);Cleats=Make(0x86826c);
    for(int Side:{-1,1})for(int I=-3;I<=3;I++){
        auto* Axle=NewObject<USceneComponent>(HullRoot->GetOwner());
        Axle->SetupAttachment(HullRoot);
        Axle->SetRelativeLocation({68.*I,137.*Side,39});
        Axle->RegisterComponent();
        LoadSceneMesh(TEXT("Wheel"),Axle);
        Rollers.Add(Axle);
    }
    // Closed pitch line, parameterized by distance around the idlers.
    Belt.Add({-254,96});
    for(int I=0;I<=26;I++){
        const double A=2.48*I/26;
        Belt.Add({254+31*FMath::Sin(A),65+31*FMath::Cos(A)});
    }
    for(int J=3;J>=-3;J--)Belt.Add({J*68.,5});
    for(int I=26;I>=0;I--){
        const double A=2.48*I/26;
        Belt.Add({-254-31*FMath::Sin(A),65+31*FMath::Cos(A)});
    }
    Arc.Add(0);
    for(int I=1;I<Belt.Num();I++)Arc.Add(Arc.Last()+(Belt[I]-Belt[I-1]).Size());
    AnimateTracks(0,0);
}

void ARangeGameMode::AnimateTracks(double Distance,double TurnRadians)
{
    constexpr int Count=94;
    TArray<FTransform> Plates,Ridges;

    for(int S=0;S<2;S++){
        const int Sign=S?1:-1;
        for(int K=0;K<7;K++)Belt[28+K].Y=5.+Spring[S*7+6-K];
        for(int J=1;J<Belt.Num();J++)Arc[J]=Arc[J-1]+(Belt[J]-Belt[J-1]).Size();
        const double Total=Arc.Last(),Pitch=Total/Count;
        if(PartHP[S]>0)Mileage[S]+=Distance-Sign*137.*TurnRadians;
        for(int I=0;I<7;I++)
            Rollers[S*7+I]->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(-Mileage[S]/33.)*Sign,S?0:180,0));
        for(int I=0;I<Count;I++){
            const double T=FMath::Fmod(Total+FMath::Fmod(Mileage[S],Total)+I*Pitch,Total);
            int J=1;
            while(J<Arc.Num()-1&&Arc[J]<T)J++;
            const auto D=Belt[J]-Belt[J-1];
            const auto P=Belt[J-1]+D*((T-Arc[J-1])/(Arc[J]-Arc[J-1]));
            const auto R=FRotator(FMath::RadiansToDegrees(FMath::Atan2(D.Y,D.X)),0,0);
            const FVector C(P.X,Sign*137.,P.Y);
            Plates.Emplace(R,C,FVector(Pitch*.0097,.56,.068));
            Ridges.Emplace(R,C+R.RotateVector(FVector(0,0,4)),FVector(.038,.59,.025));
        }
    }
    if(Links->GetInstanceCount()==0){
        Links->AddInstances(Plates,false);Cleats->AddInstances(Ridges,false);
    }else{
        Links->BatchUpdateInstancesTransforms(0,Plates,false,true,true);
        Cleats->BatchUpdateInstancesTransforms(0,Ridges,false,true,true);
    }
}

void ARangeGameMode::StartAudio()
{
    for(const TCHAR* Name:{TEXT("MotorField"),TEXT("TreadField"),TEXT("GunField"),TEXT("Collapse"),TEXT("Timber"),TEXT("Ram"),TEXT("WindowBurst"),TEXT("ArmorTick"),TEXT("Scrape"),TEXT("Glass25"),TEXT("Traverse21"),TEXT("Elevation21")}){
        Effects.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/RangeAudio/%s.%s"),Name,Name)));
    }
    auto Wave30=[](const TCHAR* N){return LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/RangeAudio/%s.%s"),N,N));};
    Click30=Wave30(TEXT("Dry30"));Boot30=Wave30(TEXT("Boot30"));
    Sedan30=UGameplayStatics::SpawnSound2D(this,Wave30(TEXT("Sedan30")),.0001f,1,0,nullptr,false,false);
    Truck30=UGameplayStatics::SpawnSound2D(this,Wave30(TEXT("Truck30")),.0001f,1,0,nullptr,false,false);
    TraverseLoop=UGameplayStatics::SpawnSound2D(this,Effects[10],.0001f,1,0,nullptr,false,false);
    ElevationLoop=UGameplayStatics::SpawnSound2D(this,Effects[11],.0001f,1,0,nullptr,false,false);
    DieselLoop=UGameplayStatics::SpawnSound2D(this,Effects[0],.23f,.85f,0,nullptr,false,false);
    TrackLoop=UGameplayStatics::SpawnSound2D(this,Effects[1],.001f,.7f,0,nullptr,false,false);
    UE_LOG(LogTemp,Display,TEXT("Vehicle audio: %d waves, motor %d tracks %d"),Effects.FilterByPredicate([](const auto& W){return W!=nullptr;}).Num(),DieselLoop!=nullptr,TrackLoop!=nullptr);
}

void ARangeGameMode::ServoAudio(float Dt)
{
    const float Yaw=HullRoot->GetComponentQuat().UnrotateVector(Turret->GetForwardVector()).Rotation().Yaw;
    const bool Live=SampledGun&&HullHP&&PartHP[3]&&!Options&&!OnFoot&&Following&&Dt>.0001f;
    auto DriveSound=[&](UAudioComponent* Loop,float Change,float Full,float& Load){
        float Rate=Live?FMath::Abs(Change)/Dt:0.f;
        float Goal=Rate<.35f?0.f:FMath::Clamp(.17f+Rate/Full,0.f,1.f);
        Load=Live?FMath::FInterpConstantTo(Load,Goal,Dt,Goal>Load?14.f:6.f):0.f;
        if(Loop){Loop->SetVolumeMultiplier(.0001f+.32f*Load);Loop->SetPitchMultiplier(.77f+.44f*Load);}
    };
    DriveSound(TraverseLoop,FRotator::NormalizeAxis(Yaw-PriorYaw),78,YawSound);
    DriveSound(ElevationLoop,BarrelPitch-PriorPitch,30,PitchSound);
    PriorYaw=Yaw;PriorPitch=BarrelPitch;SampledGun=true;
}
void ARangeGameMode::Cue(int Slot,float Level)
{
    if(Effects.IsValidIndex(Slot)&&Effects[Slot])UGameplayStatics::PlaySound2D(this,Effects[Slot],Level,FMath::FRandRange(.92f,1.06f));
}

void ARangeGameMode::UpdateAudio(float Dt)
{
    Motion=FMath::Max(0.f,Motion-Dt*3.f);
    const float Power=FMath::Max(Motion,FMath::Abs(DriveSpeed)/1450.f);
    float Scale=1.f;
    if(auto* PC=GetWorld()->GetFirstPlayerController())if(APawn* P=PC->GetPawn())
        Scale=FMath::Clamp(3000.f/float(FVector::Dist(HullRoot->GetComponentLocation(),P->GetActorLocation())+1),.035f,1.f);
    const bool Drives30=Cars.IsValidIndex(Driver25)&&!Cars[Driver25].Wreck&&Cars[Driver25].BurnTime<0;
    const bool Heavy30=Drives30&&Cars[Driver25].HalfZ>100;
    const float Speed30=FMath::Abs(CarMotion.Speed);
    const float Ratio30=Speed30/(Heavy30?410.f:570.f);
    const float Pitch30=.79f+.71f*FMath::Min(1.25f,Ratio30/(1+.58f*FMath::Min(4,FMath::FloorToInt(Ratio30))));
    for(auto* Motor30:{Sedan30.Get(),Truck30.Get()})if(Motor30){
        const bool Active30=Drives30&&(Heavy30==(Motor30==Truck30.Get()));
        Motor30->SetVolumeMultiplier(Active30?.28f+.2f*Pitch30:.0001f);
        if(Active30){Motor30->SetPitchMultiplier(Pitch30);if(!Motor30->IsPlaying())Motor30->Play();}
    }
    if(Driver25>=0){
        if(DieselLoop)DieselLoop->SetVolumeMultiplier(.0001f);
        if(TrackLoop)TrackLoop->SetVolumeMultiplier(.0001f);
        return;
    }
    if(DieselLoop){DieselLoop->SetVolumeMultiplier(PartHP[2]&&HullHP?(.24f+.22f*Power)*Scale:0.f);DieselLoop->SetPitchMultiplier(.8f+.83f*Power);}
    if(TrackLoop){TrackLoop->SetVolumeMultiplier(.001f+.55f*Power*Scale);TrackLoop->SetPitchMultiplier(.61f+Power*1.48f);}
}

void ARangeGameMode::MobilityTest(float Dt)
{
    Dt=FMath::Min(Dt,.04f);
    const float Old=TestDrive;
    TestDrive+=Dt;
    auto At=[&](float T){return Old<T&&TestDrive>=T;};
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(Old==0){
        SurfaceReady=false;HullRoot->SetWorldLocationAndRotation({-2348,-4860,-39},FRotator(0,-90,0));
        Turret->SetWorldLocation({-2348,-4860,145});
        Barrel->SetWorldLocation(Turret->GetComponentLocation());
        AimAt({-2348,-9800,155});
        Orbit=0;Elevation=16;Zoom=1020;
    }
    const float Throttle=TestDrive<4.75f?1.f:(!ShowDrive&&TestDrive>7.55f&&TestDrive<10.45f?-1.f:0.f);
    Drive(Dt,Throttle,0);
    if(TestDrive<2.65f)ChaseCamera();
    else{
        PC->GetPawn()->SetActorLocation({-1410,-6990,562});
        PC->SetControlRotation(FRotator(-6,-130,0));
    }
    if(!ShowDrive){
        if(At(1.35f))FScreenshotRequest::RequestScreenshot(TEXT("Drive04.png"),true,false);
        if(At(2.59f))FScreenshotRequest::RequestScreenshot(TEXT("Tree04.png"),true,false);
        if(At(3.48f))FScreenshotRequest::RequestScreenshot(TEXT("Crash04.png"),true,false);
        if(At(7.f))FScreenshotRequest::RequestScreenshot(TEXT("After04.png"),true,false);
    }
    if(!ShowDrive&&At(7.45f)){
        UE_LOG(LogTemp,Display,TEXT("Forward pass y=%.1f"),HullRoot->GetComponentLocation().Y);
        StoneContacts=0;Climb=0;
    }
    if(!ShowDrive&&At(9.8f))FScreenshotRequest::RequestScreenshot(TEXT("Rubble05.png"),true,false);
    if(TestDrive>(ShowDrive?7.5f:11.45f)){
        TestDrive=-1;
        if(ShowDrive){ShowDrive=false;Following=true;return;}
        const auto End=HullRoot->GetComponentLocation();
        const double Left=Mileage[0],Right=Mileage[1];
        const FVector From(-2348,-4860,-39);
        SurfaceReady=false;HullRoot->SetWorldLocationAndRotation(From,FRotator(0,-90,0));
        DriveSpeed=0;
        for(int I=0;I<30;I++)Drive(.02f,0,1);
        const bool PivotOk=Mileage[0]>Left+50&&Mileage[1]<Right-50&&FVector::Dist2D(HullRoot->GetComponentLocation(),From)<1;
        UE_LOG(LogTemp,Display,TEXT("Track pivot %f %f"),Mileage[0]-Left,Mileage[1]-Right);
        UE_LOG(LogTemp,Display,TEXT("Rubble contacts %d lift %.2f roll %.2f"),StoneContacts,Climb,MaxRoll);
        const bool Pass=PivotOk&&Crushed>0&&Breaches>0&&CityChips.Num()>5&&End.Y< -6900&&Mileage[0]>2400&&StoneContacts>0&&Climb<140&&Effects.Num()==12;
        UE_LOG(LogTemp,Display,TEXT("MobilityTest %s trees=%d breaches=%d shards=%d y=%.1f tracks=%.1f"),Pass?TEXT("PASS"):TEXT("FAIL"),Crushed,Breaches,CityChips.Num(),End.Y,Mileage[0]);
        ResetCity();
        FPlatformMisc::RequestExitWithStatus(false,Pass&&FallenTrees.IsEmpty()?0:1);
    }
}

