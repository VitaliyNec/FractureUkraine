#include "RangeGameMode.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UnrealClient.h"

void ARangeGameMode::ExitDemo()
{
    UE_LOG(LogTemp,Display,TEXT("ExitDemo requested"));
    UKismetSystemLibrary::QuitGame(this,GetWorld()->GetFirstPlayerController(),EQuitPreference::Quit,false);
}

void ARangeGameMode::Drive(float Dt,float Gas,float Steer)
{
    const float Elapsed=FMath::Min(Dt,.2f);
    const int Count=FMath::Clamp(FMath::CeilToInt(Elapsed/.03334f),1,6);
    for(int I=0;I<Count;I++){
        MoveHull(Elapsed/Count,Gas,Steer);
        if(CarResistance>0){
            double Slow=FMath::Min(1050.,CarResistance+980.*FMath::Max(0.,Incline*FMath::Sign(DriveSpeed)));
            double Loss=FMath::Min(Slow,FMath::Abs(double(DriveSpeed))*1.8)*Elapsed/Count;
            DriveSpeed-=float(FMath::Sign(DriveSpeed)*Loss);
        }
        Suspension(Elapsed/Count);
    }
}

void ARangeGameMode::Suspension(float Dt)
{
    if(Dt<.00001f||!HullRoot||Rollers.Num()!=14)return;
    FVector Pos=HullRoot->GetComponentLocation();
    const FRotator Level(0,HullRoot->GetComponentRotation().Yaw,0);
    const FVector Front=Level.Vector(),Right=Level.RotateVector(FVector::RightVector);
    FCollisionObjectQueryParams Types;
    Types.AddObjectTypesToQuery(ECC_WorldDynamic);
    Types.AddObjectTypesToQuery(ECC_WorldStatic);
    Types.AddObjectTypesToQuery(ECC_PhysicsBody);
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
    TArray<FHitResult> Hits;
    const double Accel=FMath::Clamp((DriveSpeed-PrevSpeed)/Dt,-1250.,850.);
    PrevSpeed=DriveSpeed;
    double Mean=0;
    bool OnCar[14]={};
    bool Settling=!SurfaceReady||DriveSpeed!=0||PrevSpeed!=0;
    for(int I=0;I<14;I++){
        const double X=68.*(I%7-3),Y=I<7?-137.:137.;
        const FVector P=Pos+Front*X+Right*Y;
        double Z=PavementZ(P);
        // A wheel-width probe picks up road edges and individual convex fragments.
        Hits.Reset();
        GetWorld()->SweepMultiByObjectType(Hits,P+FVector(0,0,158),P-FVector(0,0,120),FQuat::Identity,Types,FCollisionShape::MakeSphere(29.f),Params);
        for(const auto& Hit:Hits){
            auto* C=Hit.GetComponent();
            if(!C||Hit.bStartPenetrating||Hit.Normal.Z<.22)continue;
            const bool Loose=C->ComponentHasTag(TEXT("Rubble"));
            if(!Loose&&!C->ComponentHasTag(TEXT("RoadBed")))continue;
            const double H=Hit.Location.Z-29;
            // Exclude unstable fragments, ceilings and near-vertical faces.
            if(Loose){
                if(H>98||Hit.ImpactNormal.Z<.39)continue;
                if(C->IsSimulatingPhysics()&&
                   (C->GetPhysicsLinearVelocity().SizeSquared()>FMath::Square(92.)||
                    C->GetPhysicsAngularVelocityInRadians().SizeSquared()>2.25))continue;
            }
            if(H>Z&&H<Pos.Z+78){
                Z=H;
                if(Loose){StoneContacts++;Climb=FMath::Max(Climb,Z+40);}
            }
        }
        for(const auto& Car:Cars)if(Car.Crush>=2&&Car.Broken&&FVector::DistSquared2D(Car.Pos,P)<200000){
            // Sample the width of each track and the sloped run to its end idler.
            // A car straddled by the tracks can also support the belly plate.
            double Support=-1000.;
            for(int End=0;End<=(I%7==0||I%7==6?1:0);End++){
                const double Offset=End*(X<0?-73.:73.);
                FVector Probe=P+Front*Offset;
                for(double Across:{-35.,0.,35.}){
                    double Ht=PanelTop(Car,Probe+Right*Across)-End*30.;
                    Support=FMath::Max(Support,Ht);
                }
                if(!End)for(double Across:{0.,.48})
                    Support=FMath::Max(Support,PanelTop(Car,Probe-Right*(Y*(1.-Across)),true)-32.);
            }
            if(Support>Z){
                TrackContact=OnCar[I]=true;
                // Limit each step to the travel available at the leading roller.
                Z=FMath::Min(Support,Pos.Z+X*Incline+Y*Bank+39.);
            }
        }
        for(int Index:FallenTrees){
            const auto& T=Trees[Index];
            if(T.Angle<1.08||FVector::DistSquared2D(P,T.Foot)>2500000.)continue;
            const FVector D=T.Axis^FVector::UpVector;
            const double Along=FMath::Clamp((P-T.Foot)|D,0.,T.Length);
            const double R=T.Pole?10.:FMath::Lerp(T.Radius,T.Radius*.43,Along/T.Length);
            const double Across=FVector::Dist2D(P,T.Foot+D*Along);
            if(Across<R+29){
                const double H=T.Foot.Z+R+FMath::Sqrt(FMath::Square(R+29)-Across*Across)-29;
                if(H>Z){Z=H;WoodContacts++;}
            }
        }
        Settling|=FMath::Abs(Ground[I]-Z)>.05;
        Ground[I]=SurfaceReady?FMath::FInterpConstantTo(Ground[I],Z,double(Dt),Z>Ground[I]?900.:660.):Z;
        Mean+=Ground[I]/14.;
    }
    IdleSeconds=Settling?0:IdleSeconds+Dt;
    // Continue probing all contacts, but stop driving transforms with solver noise at rest.
    if(IdleSeconds>1.25&&FMath::Abs(LiftRate)<.25&&FMath::Abs(NoseRate)+FMath::Abs(BankRate)<.002)return;
    if(!SurfaceReady){
        Pos.Z=Mean;
        SurfaceReady=true;
        Incline=Bank=LiftRate=NoseRate=BankRate=0;
    }
    // Heave, pitch and roll from fourteen spring/damper forces, in cm and seconds.
    const int Steps=FMath::Max(1,FMath::CeilToInt(Dt*150));
    const double H=Dt/Steps;
    for(int J=0;J<Steps;J++){
        double AZ=-980,AP=Accel*.00125,AR=0;
        for(int I=0;I<14;I++){
            const double X=68.*(I%7-3),Y=I<7?-137.:137.;
            const double Compression=Ground[I]-(Pos.Z+X*Incline+Y*Bank);
            const double V=LiftRate+X*NoseRate+Y*BankRate;
            const double Force=FMath::Clamp(980.+86.*Compression-(OnCar[I]?22.:13.8)*V+FMath::Max(0.,Compression-21.)*(OnCar[I]?85.:175.),0.,OnCar[I]?5200.:11500.)/14.;
            AZ+=Force;AP+=X*Force/28100.;AR+=Y*Force/20500.;
            // Progressive bump stop transmits a moment even while the hull is climbing.
            if(OnCar[I]&&Compression>17){
                double Stop=FMath::Min(Compression-17.,18.)*115./14.;
                AZ+=Stop;AP+=X*Stop/28100.;AR+=Y*Stop/20500.;
            }
        }
        LiftRate=FMath::Clamp(LiftRate+H*AZ,-460.,285.);
        NoseRate+=H*(AP-NoseRate*1.8);BankRate+=H*(AR-BankRate*2.9);
        Pos.Z=FMath::Max(-40.,Pos.Z+H*LiftRate);
        Incline=FMath::Clamp(Incline+H*NoseRate,-.36,.36);
        Bank=FMath::Clamp(Bank+H*BankRate,-.31,.31);
    }
    const FRotator Pose(FMath::RadiansToDegrees(FMath::Atan(Incline)),Level.Yaw,-FMath::RadiansToDegrees(FMath::Atan(Bank)));
    HullRoot->SetWorldLocationAndRotation(Pos,Pose);
    const FVector Pivot=Pos+Pose.RotateVector(FVector(0,0,184));
    Turret->SetWorldLocation(Pivot);
    if(!PartHP[3])PoseGun(JamYaw,JamPitch);
    else if(Flying)PoseGun(FRotator::NormalizeAxis(Turret->GetComponentRotation().Yaw-Level.Yaw),BarrelPitch);
    else AimAt(LastAim);
    bool Changed=false;
    for(int I=0;I<14;I++){
        const double X=68.*(I%7-3),Y=I<7?-137.:137.;
        double Deflect=FMath::Clamp(Ground[I]-Pos.Z-X*Incline-Y*Bank,-26.,21.);
        Changed|=FMath::Abs(Spring[I]-Deflect)>.025;
        Spring[I]=Deflect;
        MaxTravel=FMath::Max(MaxTravel,FMath::Abs(Deflect));
        Rollers[I]->SetRelativeLocation({X,Y,39+Deflect});
    }
    MaxRoll=FMath::Max(MaxRoll,FMath::Abs(Pose.Roll));
    if(Changed)AnimateTracks(0,0);
}

void ARangeGameMode::RideTest(float Dt)
{
    Dt=FMath::Min(.035f,Dt);
    const double Old=RideClock;
    RideClock+=Dt;
    auto At=[&](double T){return Old<T&&RideClock>=T;};
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto Start=[&](double X,double Y){
        SurfaceReady=false;DriveSpeed=0;
        HullRoot->SetWorldLocationAndRotation({X,Y,-32},FRotator(0,-90,0));
        Turret->SetWorldLocation({X,Y,152});
        Barrel->SetWorldLocation(Turret->GetComponentLocation());
        AimAt({X,Y-4800,170});
        Orbit=54;Elevation=11;Zoom=953;
    };
    if(Old==0){Start(-3582,-4820);Status=TEXT("Подвеска  1/3  ·  Наезд на фонарь");}
    if(At(3.4)){Start(-2211,-5480);Status=TEXT("Подвеска  2/3  ·  Поваленное дерево");}
    if(At(7.2)){
        Start(-2130,-4810);Status=TEXT("Подвеска  3/3  ·  Бетонный блок");
        auto* Chunk=Box({-2267,-5900,-7},{68,145,60});
        Chunk->SetActorRotation(FRotator(0,8,0));
        Chunk->GetStaticMeshComponent()->ComponentTags.Add(TEXT("Rubble"));
        Chunk->GetStaticMeshComponent()->SetCollisionResponseToChannel(ECC_Vehicle,ECR_Ignore);
        CityChips.Add(Chunk);
        Orbit=85;
    }
    Drive(Dt,RideClock<1.72||(RideClock>=3.4&&RideClock<5.45)||(RideClock>=7.2&&RideClock<8.88)?1:0,0);
    ChaseCamera();
    if(!ShowRide&&At(1.58))FScreenshotRequest::RequestScreenshot(TEXT("Pole05.png"),true,false);
    if(!ShowRide&&At(5.76))FScreenshotRequest::RequestScreenshot(TEXT("Log05.png"),true,false);
    if(!ShowRide&&At(9.05))FScreenshotRequest::RequestScreenshot(TEXT("Ride05.png"),true,false);
    if(RideClock>10){
        if(ShowRide){ShowRide=false;RideClock=-1;ResetCity();StreetStart();return;}
        bool Pass=PoleHits>0&&Crushed>PoleHits&&StoneContacts>0&&WoodContacts>0&&MaxTravel>5&&MaxRoll>1;
        UE_LOG(LogTemp,Display,TEXT("RideTest %s poles=%d trees=%d contact=%d debris=%d stroke=%.2f roll=%.2f climb=%.2f"),Pass?TEXT("PASS"):TEXT("FAIL"),PoleHits,Crushed-PoleHits,WoodContacts,StoneContacts,MaxTravel,MaxRoll,Climb);
        RideClock=-1;
        FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
    }
}
