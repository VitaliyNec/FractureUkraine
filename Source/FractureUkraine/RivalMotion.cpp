#include "RangeGameMode.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWave.h"
#include "UnrealClient.h"

void ARangeGameMode::Observe(float Dt)
{
    ObserveTime+=FMath::Min(.05f,Dt);
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto P=Opponent->GetComponentLocation()+FVector(0,0,125);
    FVector Eye=P+FVector(-650,894,380);
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(PC->GetPawn());Q.AddIgnoredActor(Opponent->GetOwner());
    FHitResult H;
    if(GetWorld()->LineTraceSingleByChannel(H,P,Eye,ECC_Visibility,Q)){
        Eye=P+FVector(705,-893,410);
        if(GetWorld()->LineTraceTestByChannel(P,Eye,ECC_Visibility,Q))Eye=P+FVector(0,0,1250);
    }
    PC->GetPawn()->SetActorLocation(Eye);
    PC->SetControlRotation((P-Eye).Rotation());
    if(PatrolTest&&ObserveTime>9){
        bool Pass=Odometer>2200&&RivalShots==0&&Mode==ETravel::Patrol&&Memory.IsNearlyZero();
        UE_LOG(LogTemp,Display,TEXT("PatrolTest %s distance=%.1f"),Pass?TEXT("PASS"):TEXT("FAIL"),Odometer);
        FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
    }
    if(!HuntTest)return;
    if(Odometer>760&&!MoveCaptured){
        MoveCaptured=true;
        FScreenshotRequest::RequestScreenshot(TEXT("Move08.png"),true,false);
    }
    if(Mode==ETravel::Concealed&&!HideCaptured){
        TestMemory=Memory;HideCaptured=true;
        FScreenshotRequest::RequestScreenshot(TEXT("Hide08.png"),true,false);
    }
    if(RelocateTest&&HideCaptured&&!Returned){
        Drive(Dt,HideTimer>1.1f?-.8f:0.f,0);
        if(!WasVisible&&Memory.Equals(TestMemory,1)&&FVector::Dist2D(HullRoot->GetComponentLocation(),Memory)>300)
            KeptMemory=true;
    }
    if((Returned&&RivalShots>=2)||ObserveTime>46){
        const bool Pass=InitialHidden&&ReachedCover&&Returned&&RivalShots>=2&&Odometer>1000&&(!RelocateTest||KeptMemory);
        UE_LOG(LogTemp,Display,TEXT("Hidden move test=%d memory=%d"),RelocateTest,KeptMemory);
        UE_LOG(LogTemp,Display,TEXT("HuntTest %s distance=%.1f cover=%d return=%d shots=%d time=%.1f"),
            Pass?TEXT("PASS"):TEXT("FAIL"),Odometer,ReachedCover,Returned,RivalShots,ObserveTime);
        FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
    }
}

void ARangeGameMode::InitMotion()
{
    for(int I=0;I<2;I++){
        Shoes[I]=NewObject<UInstancedStaticMeshComponent>(Opponent->GetOwner());
        Shoes[I]->SetupAttachment(BeltSide[I]);
        Shoes[I]->SetStaticMesh(Cube);Shoes[I]->SetMaterial(0,Paint(0x58544a));
        Shoes[I]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Shoes[I]->RegisterComponent();
    }
    TrackMotion(0,0);
    RivalMotor=NewObject<UAudioComponent>(Opponent->GetOwner());
    RivalMotor->SetupAttachment(Opponent);
    RivalMotor->SetSound(Effects[0]);
    RivalMotor->SetVolumeMultiplier(0.001f);RivalMotor->RegisterComponent();RivalMotor->Play();
    auto* Sheet=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Mist=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_Plume.M_Plume"));
    for(int J=0;J<12;J++){
        auto* A=Detail(nullptr,FVector::ZeroVector,{1,1,1},0x494843);
        auto* M=A->GetStaticMeshComponent();
        M->SetStaticMesh(Sheet);M->SetCastShadow(false);
        M->CreateDynamicMaterialInstance(0,Mist);
        A->SetActorHiddenInGame(true);Trail.Add(A);
    }
}

void ARangeGameMode::TrackMotion(double Step,double Turn)
{
    for(int Side=0;Side<2;Side++){
        TrackPhase[Side]+=Step-(Side?139.:-139.)*Turn;
        TArray<FTransform> R;
        constexpr double Loop=904+106*PI;
        for(int J=0;J<88;J++){
            double U=FMath::Fmod(Loop+FMath::Fmod(TrackPhase[Side],Loop)+Loop*J/88,Loop);
            double X,Z,A;
            if(U<452){X=U-226;Z=102;A=0;}
            else if(U<452+53*PI){A=(U-452)/53;X=226+64*FMath::Sin(A);Z=52+50*FMath::Cos(A);}
            else if(U<904+53*PI){X=226-(U-452-53*PI);Z=2;A=PI;}
            else{A=PI+(U-904-53*PI)/53;X=-226+64*FMath::Sin(A);Z=52+50*FMath::Cos(A);}
            R.Emplace(FRotator(-FMath::RadiansToDegrees(A),0,0),FVector(X,0,Z),FVector(.044,.615,.034));
        }
        if(!Shoes[Side]->GetInstanceCount())Shoes[Side]->AddInstances(R,false);
        else Shoes[Side]->BatchUpdateInstancesTransforms(0,R,false,true,true);
    }
}

void ARangeGameMode::ClearRoute()
{
    Frontier.Reset();Visited.Reset();Route.Reset();Cursor=0;BestCell=-1;BestScore=1.e20;PlanDelay=0;
}

double ARangeGameMode::RoadHeight(FVector P,const FCollisionQueryParams& Query) const
{
    FHitResult H;
    if(GetWorld()->LineTraceSingleByChannel(H,P+FVector(0,0,90),P-FVector(0,0,140),ECC_GameTraceChannel1,Query))
        return FMath::Max(PavementZ(P),FMath::Clamp(H.ImpactPoint.Z,-40.,9.));
    return FMath::Max(-39.,PavementZ(P));
}

// Build a small, bounded search around the opponent. Check the current collision
// scene, so that a passage opened by destruction can be used on the next plan.
void ARangeGameMode::PlanRoute(const FCollisionQueryParams& Q)
{
    constexpr int Pitch=365;
    const bool Cover=Mode==ETravel::Withdraw;
    if(!Frontier.Num()){
        RouteStart=Opponent->GetComponentLocation();
        RouteGoal=Memory;
        if(Mode==ETravel::Patrol){
            const double Angle=Opponent->GetComponentRotation().Yaw+((PatrolIndex++%3)-1)*43.;
            RouteGoal=RouteStart+FRotator(0,Angle,0).Vector()*5600;
        }
        Frontier.Add({RouteStart,-1,0});Visited.Add(FIntPoint(0,0));
    }
    auto Pos=[&](FVector P){return FIntPoint(FMath::RoundToInt((P.X-RouteStart.X)/Pitch),FMath::RoundToInt((P.Y-RouteStart.Y)/Pitch));};
    bool Finish=false;
    for(int Budget=0;Budget<32&&Cursor<Frontier.Num()&&Cursor<1650;++Budget){
        const int K=Cursor++;
        auto Cell=Frontier[K];
        const auto P=Cell.P;
        double Distance=FVector::Dist2D(P,RouteGoal);
        if(K>0){
            double Score=Distance+.31*Cell.Cost;
            if(Cover){
                FHitResult H;
                const auto Eye=P+FVector(0,0,193);
                const FVector Across=((Eye-RouteGoal)^FVector::UpVector).GetSafeNormal()*270;
                if(Distance>1130&&GetWorld()->LineTraceSingleByChannel(H,Eye,RouteGoal,ECC_Visibility,Q)&&
                    (Shells.Contains(H.GetComponent())||HouseBodies.Contains(H.GetComponent()))&&
                    GetWorld()->LineTraceTestByChannel(Eye+Across,RouteGoal,ECC_Visibility,Q)&&
                    GetWorld()->LineTraceTestByChannel(Eye-Across,RouteGoal,ECC_Visibility,Q)){
                    BestCell=K;Finish=true;break;
                }
                Score=Cell.Cost-1.55*Distance;
            }else if(Distance<(Mode==ETravel::Patrol?530:840)){BestCell=K;Finish=true;break;}
            if(Score<BestScore){BestCell=K;BestScore=Score;}
        }
        const auto Here=Pos(P);
        for(const FIntPoint D:{FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,1),FIntPoint(0,-1)}){
            const auto Key=Here+D;
            if(Visited.Contains(Key)||FMath::Abs(Key.X)>29||FMath::Abs(Key.Y)>29)continue;
            FVector Next=RouteStart+FVector(Key.X*Pitch,Key.Y*Pitch,0);
            if(Next.X< -270000||Next.X>216000||Next.Y< -318000||Next.Y>334000||
               (Lost==0&&FVector::DistSquared2D(Next,Memory)<FMath::Square(765.)))continue;
            if(GetWorld()->SweepTestByChannel(P+FVector(0,0,123),Next+FVector(0,0,123),FQuat::Identity,
               ECC_Vehicle,FCollisionShape::MakeBox(FVector(330,330,75)),Q))continue;
            Visited.Add(Key);
            Next.Z=RoadHeight(Next,Q);
            if(Next.Z< -12&&OverWater(Next))continue;
            Frontier.Add({Next,K,Cell.Cost+(Next.Z>=-11?Pitch:Pitch*1.75f)});
        }
    }
    if(!Finish&&Cursor<Frontier.Num()&&Cursor<1650)return;
    // Merge straight runs, keeping each corner for a pivot turn.
    for(int K=BestCell;K>0;){
        int Prev=Frontier[K].Parent;
        FVector P=Frontier[K].P;
        if(!Route.Num()||((Route.Last()-P).GetSafeNormal2D()|(P-Frontier[Prev].P).GetSafeNormal2D())<.99)Route.Add(P);
        K=Prev;
    }
    if(HuntTest)UE_LOG(LogTemp,Display,TEXT("Plan mode=%d nodes=%d path=%d goal=%d"),int(Mode),Cursor,Route.Num(),Finish);
    Frontier.Reset();Visited.Reset();Cursor=0;BestCell=-1;BestScore=1.e20;
    if(!Route.Num())PlanDelay=.8f;
}

void ARangeGameMode::Navigate(float Dt,const FCollisionQueryParams& Q,bool Sees,FVector Target)
{
    const auto P=Opponent->GetComponentLocation();
    auto SetMode=[&](ETravel Next){if(Mode!=Next){ClearRoute();Mode=Next;}};
    if(Sees){Memory=Target;Lost=0;FirstHunt=false;}else Lost+=Dt;
    const bool Driveable=RivalHP>0&&HullHP>0&&!TrackHit;
    if(!Driveable)SetMode(ETravel::Engage);
    else if(Mode==ETravel::Concealed){
        HideTimer-=Dt;
        if(Sees||HideTimer<=0)SetMode(Sees?ETravel::Engage:ETravel::Pursue);
    }else if(Mode!=ETravel::Withdraw){
        if(Sees&&FVector::Dist2D(P,Target)<4700)SetMode(ETravel::Engage);
        else if(Lost<16||FirstHunt)SetMode(ETravel::Pursue);
        else SetMode(ETravel::Patrol);
    }
    if(ReachedCover&&Sees&&!WasVisible)Returned=true;
    WasVisible=Sees;
    if(!Sees&&RivalHP&&!TurretHit){
        const double Facing=Lost<16?(Memory-P).Rotation().Yaw:Opponent->GetComponentRotation().Yaw;
        const FRotator Scan(0,Facing+19*FMath::Sin(GetWorld()->GetTimeSeconds()*1.2),0);
        RivalTower->SetWorldRotation(FMath::RInterpConstantTo(RivalTower->GetComponentRotation(),Scan,Dt,42));
    }
    PlanDelay-=Dt;
    if(Mode==ETravel::Pursue&&(Route.Num()||Frontier.Num())&&FVector::Dist2D(RouteGoal,Memory)>1460)ClearRoute();
    if(Driveable&&Mode!=ETravel::Engage&&Mode!=ETravel::Concealed&&!Route.Num()&&PlanDelay<=0)PlanRoute(Q);
    double Travelled=0;
    if(Route.Num()&&Driveable){
        const auto V=Route.Last()-P;
        auto Rot=Opponent->GetComponentRotation();
        double Delta=FRotator::NormalizeAxis(V.Rotation().Yaw-Rot.Yaw);
        const int Sign=FMath::Abs(Delta)>105?-1:1;
        if(Sign<0)Delta=FRotator::NormalizeAxis(Delta+180.);
        const double Turn=FMath::Clamp(Delta,-65.*Dt,65.*Dt);
        Rot.Yaw+=Turn;
        const double Limit=FMath::Min(900.,FMath::Sqrt(2*760*V.Size2D()));
        RivalSpeed=FMath::FInterpConstantTo(RivalSpeed,FMath::Abs(Delta)<6?float(Limit*Sign):0.f,Dt,700);
        const double Step=FMath::Abs(Delta)<6?Sign*FMath::Min(V.Size2D(),FMath::Abs(RivalSpeed)*double(Dt)):0;
        auto Next=P+Rot.Vector()*Step;
        if(FVector::Dist2D(Next,HullRoot->GetComponentLocation())<690||
           GetWorld()->SweepTestByChannel(P+FVector(0,0,116),Next+FVector(0,0,116),Rot.Quaternion(),
               ECC_Vehicle,FCollisionShape::MakeBox(FVector(294,181,72)),Q)){
            RivalSpeed=0;ClearRoute();PlanDelay=.4f;
        }else{
            Next.Z=FMath::FInterpConstantTo(P.Z,RoadHeight(Next,Q),double(Dt),110.);
            const auto Yaw=RivalTower->GetComponentRotation();
            Opponent->SetWorldLocationAndRotation(Next,Rot);
            if(!TurretHit)RivalTower->SetWorldRotation(Yaw);
            TrackMotion(Step,FMath::DegreesToRadians(Turn));
            Travelled=FMath::Abs(Step);Odometer+=Travelled;
            if(Travelled>.01)FellTrees(Next,Rot,Sign,true);
            if(FVector::Dist2D(Next,Route.Last())<5){
                Route.Pop();
                if(!Route.Num()){
                    if(Mode==ETravel::Withdraw&&!Sees){
                        SetMode(ETravel::Concealed);ReachedCover=true;HideTimer=2.35f;
                    }else if(Mode==ETravel::Withdraw)SetMode(ETravel::Engage);
                    else if(Mode==ETravel::Pursue&&FVector::Dist2D(Next,Memory)<850){Lost=17;FirstHunt=false;}
                }
            }
        }
    }else RivalSpeed=0;
    const float Power=FMath::Abs(RivalSpeed)/900;
    RivalMotor->SetVolumeMultiplier(RivalHP?float((.07+.32*Power)*FMath::Clamp(1.-FVector::Dist2D(P,Target)/9000.,0.,1.)):0.f);
    RivalMotor->SetPitchMultiplier(.62f+.58f*Power);
    for(int I=0;I<Trail.Num();I++){
        auto* A=Trail[I];
        A->SetActorHiddenInGame(Power<.1f);
        if(Power<.1f)continue;
        const double T=FMath::Fmod(double(GetWorld()->GetTimeSeconds())+I*.173,1.);
        const FVector X=P+Opponent->GetComponentRotation().RotateVector({-FMath::Sign(RivalSpeed)*(245+T*310),I%2?141.:-141.,25+T*83});
        const FVector Eye=GetWorld()->GetFirstPlayerController()->GetPawn()->GetActorLocation();
        A->SetActorLocationAndRotation(X,FRotationMatrix::MakeFromZ(Eye-X).Rotator());
        A->SetActorScale3D(FVector(1.1+T*2.8));
        if(auto* Mat=Cast<UMaterialInstanceDynamic>(A->GetStaticMeshComponent()->GetMaterial(0))){
            Mat->SetVectorParameterValue(TEXT("State"),FLinearColor(float(T),0,I*.17f));
            Mat->SetScalarParameterValue(TEXT("Fade"),float(T*(1-T)*Power*.53));
        }
    }
    RivalAction=RivalHP==0?TEXT("Уничтожен"):TrackHit?TEXT("Гусеница сорвана"):
        Mode==ETravel::Withdraw?TEXT("Уход в укрытие"):Mode==ETravel::Concealed?TEXT("За зданием"):
        Mode==ETravel::Engage?TEXT("Контакт"):Mode==ETravel::Pursue?TEXT("Поиск"):TEXT("Патруль");
}
