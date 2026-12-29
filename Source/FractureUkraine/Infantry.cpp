#include "RangeGameMode.h"
#include "Boarding25.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "UnrealClient.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"

void ARangeGameMode::StartStreak(FVector End)
{
    StreakStart=Carbine->GetComponentTransform().TransformPosition({80,0,0});
    StreakEnd=End;
    if(((End-StreakStart)|Carbine->GetForwardVector())<=0)
        StreakStart=FootEye+(End-FootEye)*.25;
    StreakAge=0;
    DrawStreak(0);
}

void ARangeGameMode::DrawStreak(float Dt)
{
    if(StreakAge>=.097f||!RifleLight)return;
    StreakAge+=Dt;
    const bool Live=OnFoot&&!Tube&&Health>0&&StreakAge<.097f;
    for(auto* A:RifleTrace)A->SetActorHiddenInGame(!Live);
    RifleLight->SetIntensity(Live?FMath::Max(0.f,(AimBlend>.8f?690.f:3000.f)*(1-StreakAge/.031f)):0.f);
    if(!Live){StreakAge=1;return;}
    RifleLight->SetWorldLocation(StreakStart);
    const auto D=StreakEnd-StreakStart;
    const double Len=D.Size();
    const auto Direction=D.GetSafeNormal();
    const double Head=Len*FMath::Clamp(.055+StreakAge/.086,0.,1.);
    const double Tail=FMath::Max(0.,Head-FMath::Min(495.,Len*.36));
    const double Radius=FMath::Clamp(.61+Head*.00185,.61,6.);
    auto Segment=[&](int I,double A,double B,double Width){
        RifleTrace[I]->SetActorLocationAndRotation(StreakStart+Direction*((A+B)*.5),Direction.Rotation());
        RifleTrace[I]->SetActorScale3D({(B-A)*.01,Width*.01,Width*.01});
    };
    Segment(0,Tail,FMath::Lerp(Tail,Head,.53),Radius*.76);
    Segment(1,FMath::Lerp(Tail,Head,.53),Head,Radius);
    Segment(2,FMath::Max(0.,Head-Radius*2),Head,Radius*1.52);
}

FRotator ARangeGameMode::FootLook(FRotator View,float X,float Y) const
{
    const double Gain=.01*MousePercent*FMath::Lerp(.16,.085,double(AimBlend));
    View.Yaw+=X*Gain;
    View.Pitch=FMath::Clamp(FRotator::NormalizeAxis(View.Pitch)+Y*Gain,-78.,78.);
    return View;
}

void ARangeGameMode::TestHands(float Dt)
{
    const float Old=HandsTime;HandsTime+=FMath::Min(.05f,Dt);
    auto At=[&](float T){return Old<T&&HandsTime>=T;};
    if(At(.25f)){
        ToggleFoot();
        HandsOK=OnFoot&&FootLook(FRotator::ZeroRotator,0,8).Pitch>0&&FootLook(FRotator::ZeroRotator,0,-8).Pitch<0;
    }
    if(At(.9f)||At(1.84f)){
        FireRifle();
        HandsOK&=StreakAge==0&&!RifleTrace[0]->IsHidden()&&FVector::Distance(StreakEnd,StreakStart)>10;
        FScreenshotRequest::RequestScreenshot(HandsTime<1.5f?TEXT("Tracer19.png"):TEXT("AimShot19.png"),true,false);
    }
    if(At(2.25f)){HandsOK&=Ammo==28&&RifleTrace[0]->IsHidden();SelectTube(true);}
    auto Photo=[&](float When,const TCHAR* File,bool Scoped){
        if(!At(When))return;
        const auto* Model=Tube?Launcher:Carbine;
        HandsOK&=Model->GetNumChildrenComponents()>0&&!Model->GetOwner()->IsHidden();
        if(Scoped){
            const FVector Local=Tube?FVector(21,-11.8,7.2):FVector(23,0,7);
            const FVector Optic=Model->GetComponentTransform().TransformPosition(Local);
            const FVector Ray=GetWorld()->GetFirstPlayerController()->GetControlRotation().Vector();
            HandsOK&=AimBlend>.999f&&((Optic-FootEye).GetSafeNormal()|Ray)>.99999;
        }
        FScreenshotRequest::RequestScreenshot(File,true,false);
    };
    Photo(.82f,TEXT("Rifle19.png"),false);Photo(1.68f,TEXT("Reflex19.png"),true);
    Photo(2.95f,TEXT("Tube19.png"),false);Photo(3.87f,TEXT("Scope19.png"),true);
    if(At(4.4f)){
        ToggleFoot();
        HandsOK&=!OnFoot&&AimBlend==0;
        UE_LOG(LogTemp,Display,TEXT("HandsTest %s"),HandsOK?TEXT("PASS"):TEXT("FAIL"));
        FPlatformMisc::RequestExitWithStatus(false,HandsOK?0:1);
    }
}

void ARangeGameMode::TestInfantry(float Dt)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(MillTest>=0){
        const auto Last=MillTest;MillTest+=FMath::Min(.05f,Dt);
        if(Last<.9f&&MillTest>=.9f)FScreenshotRequest::RequestScreenshot(TEXT("Mill09.png"),true,false);
        if(MillTest>1.4f){
            FVector Eye=WorksPoint+FVector(19700,-30400,14200);
            PC->GetPawn()->SetActorLocation(Eye);PC->SetControlRotation((WorksPoint-Eye).Rotation());
        }
        if(Last<2.2f&&MillTest>=2.2f)FScreenshotRequest::RequestScreenshot(TEXT("Aerial09.png"),true,false);
        if(MillTest>2.6f){
            FVector Focus(62600,366800,0),Eye=Focus+FVector(-41800,-48300,52100);
            PC->GetPawn()->SetActorLocation(Eye);PC->SetControlRotation((Focus-Eye).Rotation());
        }
        if(Last<3.4f&&MillTest>=3.4f)FScreenshotRequest::RequestScreenshot(TEXT("East25.png"),true,false);
        if(MillTest>4){
            bool Pass=AtWorks&&InitialHidden&&FVector::Dist2D(WorksPoint,HullRoot->GetComponentLocation())<19000;
            UE_LOG(LogTemp,Display,TEXT("WorksTest %s"),Pass?TEXT("PASS"):TEXT("FAIL"));
            FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
        }
        return;
    }
    float Last=FootTest;FootTest+=FMath::Min(.05f,Dt);
    auto At=[&](float T){return Last<T&&FootTest>=T;};
    if(At(.22f))ToggleFoot();
    if(OnFoot){
        auto& G=NoGuard?Runner:Guards[0];
        if(Defeated<2)PC->SetControlRotation((G.Model->GetComponentLocation()-FVector(0,0,27)-FootEye).Rotation());
        if(At(.87f))FScreenshotRequest::RequestScreenshot(TEXT("Foot09.png"),true,false);
        if(At(1.42f))FScreenshotRequest::RequestScreenshot(TEXT("Runner09.png"),true,false);
        if(At(1.07f)||At(1.73f))FireRifle();
    }
    if(At(2.65f)&&OnFoot){
        PC->SetControlRotation((Runner.Model->GetComponentLocation()-FootEye).Rotation());
        FScreenshotRequest::RequestScreenshot(TEXT("Fall25.png"),true,false);
    }
    if(At(2.85f)&&OnFoot)ToggleFoot();
    if(FootTest>3.2f){
        bool Pass=!Runner.Model->GetOwner()->IsHidden()&&Fall25>.7f&&!OnFoot&&Defeated==2&&NoGuard&&NoRunner&&Ammo==28;
        UE_LOG(LogTemp,Display,TEXT("FootTest %s kills=%d window=%d runner=%d aboard=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),Defeated,NoGuard,NoRunner,!OnFoot);
        FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
    }
}

void ARangeGameMode::HideRivalStart()
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(PC->GetPawn());Q.AddIgnoredActor(Opponent->GetOwner());
    const auto P=HullRoot->GetComponentLocation();
    const auto Eye=PC->GetPawn()->GetActorLocation();
    InitialHidden=false;
    // Explore outwards from a drivable street, so a hidden courtyard cannot be sealed off.
    const auto Start=P+HullRoot->GetForwardVector()*(AtWorks?6000:1500);
    TArray<FIntPoint> Cells;TSet<FIntPoint> Checked;
    Cells.Add(FIntPoint(0,0));Checked.Add(Cells[0]);
    for(int I=0;I<Cells.Num()&&I<(AtWorks?6200:2400);I++){
        auto C=Cells[I];
        FVector At=Start+FVector(C.X*365,C.Y*365,0);
        At.Z=RoadHeight(At,Q);
        if(At.Z< -12&&OverWater(At))continue;
        for(auto D:{FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,1),FIntPoint(0,-1)}){
            const auto Key=C+D;
            if(Checked.Contains(Key))continue;
            const auto A=At+FVector(0,0,123);
            if(GetWorld()->SweepTestByChannel(A,A+FVector(D.X*365,D.Y*365,0),FQuat::Identity,ECC_Vehicle,FCollisionShape::MakeBox(FVector(336,336,75)),Q))continue;
            Checked.Add(Key);Cells.Add(Key);
        }
        if(FVector::Dist2D(At,P)<5250)continue;
        const double Yaw=(At-P).Rotation().Yaw;
        FHitResult H;
        if(!GetWorld()->LineTraceSingleByChannel(H,P+FVector(0,0,170),At+FVector(0,0,180),ECC_Visibility,Q)||
            (!Shells.Contains(H.GetComponent())&&!HouseBodies.Contains(H.GetComponent())))continue;
        bool Concealed=true;
        for(double D:{-365.,0.,365.})
            Concealed&=GetWorld()->LineTraceTestByChannel(Eye,At+FVector(0,D,370),ECC_Visibility,Q);
        if(!Concealed)continue;
        Opponent->SetWorldLocationAndRotation(At,FRotator(0,Yaw+180,0));
        InitialHidden=true;break;
    }
    if(!InitialHidden)Opponent->SetWorldLocation(P-HullRoot->GetForwardVector()*7500);
    ClearRoute();Mode=ETravel::Pursue;FirstHunt=true;Lost=20;
    Memory=P+HullRoot->GetRightVector()*420;
    Reload=3.5f;
    UE_LOG(LogTemp,Display,TEXT("Rival hidden=%d works=%d nodes=%d"),InitialHidden,AtWorks,Cells.Num());
}

void ARangeGameMode::PrepareStreet()
{
    RunOrigin=HullRoot->GetComponentLocation()+HullRoot->GetForwardVector()*1430;
    RunFeet=RunOrigin;RunDir=HullRoot->GetRightVector();
    RunTime=0;RunPhase=0;Running=false;Runner.Wait=2.8f;
    if(Duel&&DamageClock<0&&DuelClock<0&&!FParse::Param(FCommandLine::Get(),TEXT("PatrolCapture")))HideRivalStart();
}

void ARangeGameMode::StartWorks()
{
    AtWorks=true;Manual=false;Following=true;SurfaceReady=false;
    DriveSpeed=0;Elevation=12;Orbit=0;Zoom=1040;
    const FVector Yard=East25?FVector(61000,364400,-12):FVector(-25500,268500,-12);
    HullRoot->SetWorldLocationAndRotation(Yard,FRotator(0,90,0));
    Turret->SetWorldLocation(Yard+FVector(0,0,184));Barrel->SetWorldLocation(Turret->GetComponentLocation());
    AimAt(Yard+FVector(0,16500,332));ChaseCamera();PrepareStreet();
    Status=TEXT("Азовсталь  ·  промышленный двор     Z  Вернуться в город");
}

void ARangeGameMode::Down25()
{
    if(NoRunner)return;
    RunStart25=Runner.Model->GetComponentTransform();
    NoRunner=true;Running=false;Defeated++;Fall25=0;
    HideGuard(Runner);
    Runner.Model->GetOwner()->SetActorHiddenInGame(false);
    Runner.Model->SetVisibility(true,true);
    RunnerTube->SetVisibility(false,true);
}
void ARangeGameMode::Settle25(float Dt)
{
    if(!NoRunner||Fall25<0||Fall25>=1.05f)return;
    Fall25+=Dt;
    double T=FMath::Clamp(Fall25/.72,0.,1.);
    double A=T*T,Rest=FMath::Clamp((Fall25-.72)/.33,0.,1.);
    auto Pose=RunStart25.Rotator();
    Pose.Pitch=FMath::Lerp(Pose.Pitch,-89.,A)+FMath::Sin(Rest*PI)*3;
    Pose.Yaw+=(RunDir.Y>0?52.:-52.)*A;
    Pose.Roll=FMath::Lerp(Pose.Roll,14.,T);
    FVector Foot=RunStart25.GetLocation()-FVector(0,0,151);
    FVector Next=Foot+Pose.RotateVector(FVector(0,0,151))+RunDir*34*T;
    Next.Z=Foot.Z+151*FMath::Cos(A*1.570796)+17*A+4*FMath::Sin(Rest*PI);
    Runner.Model->SetWorldLocationAndRotation(Next,Pose);
    for(int J=0;J<2;J++){
        Legs[J]->SetRelativeRotation(FRotator(9*T+31*FMath::Sin(PI*T),0,(J?12:-9)*T));
        Knees[J]->SetRelativeRotation(FRotator(-47*FMath::Sin(PI*T)-13*T,0,0));
        Runner.Shoulder[J]->SetRelativeRotation(FRotator(-55*T,(J?39:-54)*T,0));
        Runner.Elbow[J]->SetRelativeRotation(FRotator(-39*T,0,0));
    }
}
void ARangeGameMode::MoveRunner(float Dt,FVector Destination)
{
    Running=!NoRunner&&GuardClock<0&&FVector::Dist2D(RunFeet,Destination)<12000;
    if(NoRunner)return;
    if(!Running){HideGuard(Runner);return;}
    auto* PC=GetWorld()->GetFirstPlayerController();
    FCollisionQueryParams Q;Q.AddIgnoredActor(PC->GetPawn());
    Runner.Model->GetOwner()->SetActorHiddenInGame(false);
    RunTime+=Dt;
    const double Speed=FMath::Fmod(RunTime,3.7f)<2.8f?315.:0.;
    FVector Next=RunFeet+RunDir*Speed*Dt;
    if(FVector::Dist2D(Next,RunOrigin)>1010||FVector::Dist2D(Next,HullRoot->GetComponentLocation())<380||
       GetWorld()->SweepTestByChannel(RunFeet+FVector(0,0,94),Next+FVector(0,0,94),FQuat::Identity,ECC_Visibility,FCollisionShape::MakeCapsule(25,68),Q))
        RunDir*=-1;
    else RunFeet=Next;
    RunFeet.Z=RoadHeight(RunFeet,Q);
    RunPhase+=Dt*float(Speed*.031);
    const double Cycle=Speed>0?FMath::Sin(RunPhase):0.;
    Runner.Home=RunFeet+FVector(0,0,151+4*Cycle*Cycle);
    Runner.Out=(Destination-Runner.Home).GetSafeNormal2D();
    Runner.Clear=!GetWorld()->LineTraceTestByChannel(Runner.Home,Destination,ECC_Visibility,Q);
    const auto Strafe=Runner.Out.Rotation().UnrotateVector(RunDir);
    for(int J=0;J<2;J++){
        const double Swing=Cycle*(J?1:-1);
        Legs[J]->SetRelativeRotation(FRotator(10+Swing*31*Strafe.X,0,25*Swing*Strafe.Y));
        Knees[J]->SetRelativeRotation(FRotator(-15-FMath::Max(0.,Swing)*28,0,0));
    }
}

void ARangeGameMode::ToggleFoot()
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    APawn* Pawn=PC->GetPawn();
    const auto Base=HullRoot->GetComponentLocation();
    if(Driver25>=0){UseCar25();return;}
    if(OnFoot){
        if(Health<=0&&FootTest<0&&!PC->WasInputKeyJustPressed(EKeys::BackSpace)&&!PC->WasInputKeyJustPressed(EKeys::R)&&!PC->WasInputKeyJustPressed(EKeys::Enter))return;
        const bool NearTank=Health>0&&Boarding25::TankAvailable(FVector::Dist2D(FootEye,Base),HullHP>0);
        if(Health>0&&UseCar25())return;
        if(Health>0&&(!NearTank||HullHP<=0)){
            Status=HullHP?TEXT("Подойдите к танку или машине"):TEXT("Танк уничтожен");return;
        }
        AimBlend=0;
        PC->PlayerCameraManager->UnlockFOV();
        SelectTube(false);OnFoot=false;Following=true;Looking=false;
        PC->ResetIgnoreMoveInput();PC->SetShowMouseCursor(true);
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
        Carbine->GetOwner()->SetActorHiddenInGame(true);
        ChaseCamera();Status=TEXT("В танке    E  Выйти");return;
    }
    FCollisionQueryParams Q;Q.AddIgnoredActor(Pawn);
    for(auto Offset:{FVector(0,298,0),FVector(0,-298,0),FVector(-405,0,0),FVector(405,0,0),FVector(250,310,0),FVector(-250,-310,0)}){
        FVector Feet=Base+HullRoot->GetComponentRotation().RotateVector(Offset);
        Feet.Z=RoadHeight(Feet,Q);
        if(OverWater(Feet)||GetWorld()->SweepTestByChannel(Base+FVector(0,0,108),Feet+FVector(0,0,108),FQuat::Identity,ECC_Visibility,FCollisionShape::MakeCapsule(30,70),Q))continue;
        FootEye=Feet+FVector(0,0,163);OnFoot=true;Looking=false;Manual=false;
        DriveSpeed=Motion=0;Stride=Walk30=0;
        if(auto* Move=Pawn->GetMovementComponent())Move->StopMovementImmediately();
        PC->ResetIgnoreMoveInput();PC->SetIgnoreMoveInput(true);PC->ResetIgnoreLookInput();PC->SetIgnoreLookInput(true);
        Pawn->GetMovementComponent()->StopMovementImmediately();
        PC->SetShowMouseCursor(false);PC->SetInputMode(FInputModeGameOnly());
        PC->SetControlRotation(FRotator(0,HullRoot->GetComponentRotation().Yaw,0));
        Pawn->SetActorLocation(FootEye);
        Carbine->GetOwner()->SetActorHiddenInGame(false);Status=TEXT("Автомат готов");return;
    }
    Status=TEXT("Нет места для выхода");
}

void ARangeGameMode::FireRifle()
{
    if(!OnFoot||Health<=0||RifleDelay>0||MagazineTime>0)return;
    if(Ammo<=0){
        if(Click30)UGameplayStatics::PlaySound2D(this,Click30,.73f);
        RifleDelay=.25f;return;
    }
    Protected30=false;
    auto* PC=GetWorld()->GetFirstPlayerController();
    const FVector Ray=PC->GetControlRotation().Vector();
    RifleDelay=.105f;Ammo--;Cue(6,.48f);EmitBrass();
    auto Contact=RifleTrace21(FootEye,Ray);
    double Stop=Contact.Dist;
    FVector ArmorPoint; EModule Zone;
    if(TraceArmor(FootEye,FootEye+Ray*Stop,ArmorPoint,Zone)){
        Stop=FVector::Distance(FootEye,ArmorPoint);Contact.Surface=nullptr;
    }
    FWindowActor* Hit=nullptr;
    for(auto* G:{&Guards[0],&Runner}){
        const bool Street=G==&Runner;
        if(Street?!Running:(G->House<0||G->Exposure<.86f))continue;
        FVector Mid=G->Model->GetComponentLocation();
        const FVector Diff=Mid-FootEye;
        double Along=Diff|Ray;
        if(Along<0||Along>Stop)continue;
        FVector Offset=Ray*Along-Diff;
        if(Offset.Size2D()>33||Offset.Z>32||Offset.Z<(Street?-150:-65))continue;
        Hit=G;Stop=Along;
    }
    StartStreak(FootEye+Ray*Stop);
    if(!Hit&&Contact.Surface)RifleImpact(Contact,FootEye);
    if(Hit){
        if(Hit==&Runner)Down25();else{NoGuard=true;HideGuard(*Hit);Defeated++;}
        HitMark=.28f;
        Status=TEXT("Цель поражена");Cue(7,.2f);
    }
}

void ARangeGameMode::StartMagazine()
{
    if(OnFoot&&!Tube&&!MagazineTime&&Ammo<30&&Reserve&&Health>0)MagazineTime=1.6f;
}

void ARangeGameMode::InfantryTick(float Dt)
{
    Dt=FMath::Min(.05f,Dt);
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(PC->WasInputKeyJustPressed(EKeys::BackSpace)||(!Health&&(PC->WasInputKeyJustPressed(EKeys::R)||PC->WasInputKeyJustPressed(EKeys::Enter)))){
        Health=0;ToggleFoot();ResetCity();Rebuild(42);if(AtWorks)StartWorks();else StreetStart();return;
    }
    if(!Health){
        if(!Carbine->GetOwner()->IsHidden()||!Launcher->GetOwner()->IsHidden()){
            UE_LOG(LogTemp,Display,TEXT("Infantry down. Awaiting restart."));
            Carbine->GetOwner()->SetActorHiddenInGame(true);
            Launcher->GetOwner()->SetActorHiddenInGame(true);
        }
        PC->PlayerCameraManager->UnlockFOV();AimBlend=0;MagazineTime=0;return;
    }
    RifleDelay=FMath::Max(0.f,RifleDelay-Dt);HitMark=FMath::Max(0.f,HitMark-Dt);
    if(PC->WasInputKeyJustPressed(EKeys::One))SelectTube(false);
    if(PC->WasInputKeyJustPressed(EKeys::Two))SelectTube(true);
    if(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)||PC->WasInputKeyJustPressed(EKeys::MouseScrollDown))SelectTube(!Tube);
    if(PC->WasInputKeyJustPressed(EKeys::R))StartMagazine();
    if(MagazineTime>0){
        MagazineTime=FMath::Max(0.f,MagazineTime-Dt);
        if(!MagazineTime){int N=FMath::Min(30-Ammo,Reserve);Ammo+=N;Reserve-=N;AlternateMag=!AlternateMag;}
    }
    auto View=PC->GetControlRotation();
    bool Aim=PC->IsInputKeyDown(EKeys::RightMouseButton);
    if(HandsTime>=0)Aim=(HandsTime>1.03f&&HandsTime<2.1f)||HandsTime>3.12f;
    Aim=Aim&&MagazineTime<=0&&(!Tube||TubeDelay<=0);
    AimBlend=FMath::FInterpConstantTo(AimBlend,Aim?1.f:0.f,Dt,Tube?4.f:6.f);
    const double ADS=AimBlend*AimBlend*(3-2*AimBlend);
    PC->PlayerCameraManager->SetFOV(float(FMath::Lerp(90.,Tube?51.:67.,ADS)));
    float X=0,Y=0;PC->GetInputMouseDelta(X,Y);
    View=FootLook(View,X,Y);
    PC->SetControlRotation(View);
    auto Held=[&](FKey Key){return PC->IsInputKeyDown(Key)?1.:0.;};
    const auto Move=FRotator(0,View.Yaw,0).RotateVector(FVector(Held(EKeys::W)-Held(EKeys::S),Held(EKeys::D)-Held(EKeys::A),0)).GetSafeNormal();
    const auto Step=Move*Dt*(Aim?165.:Held(EKeys::LeftShift)?570.:310.);
    FCollisionQueryParams Q;Q.AddIgnoredActor(PC->GetPawn());
    const FVector From30=FootEye;
    for(auto Part:{FVector(Step.X,0,0),FVector(0,Step.Y,0)}){
        if(Part.IsNearlyZero())continue;
        const auto Next=FootEye+Part;
        auto Local=HullRoot->GetComponentTransform().InverseTransformPosition(Next);
        if(FMath::Abs(Local.X)<326&&FMath::Abs(Local.Y)<212)continue;
        if(OverWater(Next))continue;
        const FVector Mid=FootEye-FVector(0,0,71);
        FHitResult Wall29;
        if(GetWorld()->SweepSingleByChannel(Wall29,Mid,Mid+Part,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeCapsule(29,74),Q)){
            // A moving car may enter the capsule. Permit escape only away from that overlap.
            if(!Wall29.bStartPenetrating||(Part|Wall29.Normal)<=0)continue;
            FCollisionQueryParams Escape=Q;
            Escape.AddIgnoredComponent(Wall29.GetComponent());
            if(GetWorld()->SweepTestByChannel(Mid,Mid+Part,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeCapsule(29,74),Escape))continue;
        }
        FootEye=Next;FootEye.Z=RoadHeight(Next-FVector(0,0,163),Q)+163;
    }
    const double Travel30=FVector::Dist2D(FootEye,From30);
    Walk30=FMath::FInterpTo(Walk30,Travel30>.01?1.f:0.f,Dt,12.f);
    const float LastStride=Stride;
    Stride+=Travel30*(Held(EKeys::LeftShift)?.022:.027);
    if(Boot30&&int(Stride/PI)!=int(LastStride/PI))UGameplayStatics::PlaySound2D(this,Boot30,Aim?.16f:.33f,FMath::FRandRange(.94f,1.06f));
    const FVector Bob30=FRotator(0,View.Yaw,0).RotateVector(FVector(0,1.8*FMath::Sin(Stride),-2.35*FMath::Cos(2*Stride)))*Walk30*(1-ADS);
    PC->GetPawn()->SetActorLocation(FootEye+Bob30);

    const double Phase=Tube?(TubeDelay>0&&Rockets>0?1.-TubeDelay/2.2:0.):(MagazineTime>0?1.-MagazineTime/1.6:0.);
    const double Drop=FMath::SmoothStep(0.,.24,Phase)*(1.-FMath::SmoothStep(.79,1.,Phase));
    const double Kick=Tube?FMath::Max(0.,double(TubeDelay)-2.03)*20:RifleDelay*21;
    const auto Rest=Tube?FVector(8,20,-13):FVector(6,13,-14);
    const auto Sight=Tube?FVector(2,11.8,-7.2):FVector(2,0,-7);
    const double Sway=Walk30*(1-ADS)*FMath::Sin(Stride)*.48;
    const auto Raised=Tube?FVector(16,30,-12):FVector(21,14,-4);
    const FVector Grip=FMath::Lerp(FMath::Lerp(Rest,Sight,ADS),Raised,Drop)+FVector(-Kick*.75,Sway,Sway);
    const auto Pose=FRotator(Kick*(1-ADS*.85)+(Tube?8.:6.)*Drop,-7*(1-ADS)-(Tube?39.:13.)*Drop,(Tube?9.:56.)*Drop-3*(1-ADS));
    (Tube?Launcher:Carbine)->SetWorldLocationAndRotation(FootEye+Bob30*.82+View.RotateVector(Grip),View.Quaternion()*Pose.Quaternion());
    PoseHands(View,Phase);
    if(!PC->IsInputKeyDown(EKeys::LeftMouseButton))WaitForRelease=false;
    if(WaitForRelease)return;
    if(Tube){
        if(PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)){if(Rockets>0&&TubeDelay<=0)Protected30=false;FireTube();}
    }else if(PC->IsInputKeyDown(EKeys::LeftMouseButton))FireRifle();
}
