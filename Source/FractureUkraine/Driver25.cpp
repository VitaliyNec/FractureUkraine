#include "RangeGameMode.h"
#include "Boarding25.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "UnrealClient.h"

void ARangeGameMode::Park25()
{
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
    for(int Type:{81,114}){
        for(int I=Cars.Num()-1;I>5;--I){
            auto& C=Cars[I];
            if(C.Span!=0||C.HalfZ!=Type)continue;
            for(int Y:{790,1150,1550,2100}){
                FVector P(-2348+(Type==81?330:-330),-4860+Y,-5);
                P.Z=RoadHeight(P,Q);
                FVector M=P+FVector(0,0,108);
                if(Cars.ContainsByPredicate([&](const FStreetCar& V){return &C!=&V&&FVector::Dist2D(P,V.Pos)<505;}))continue;
                if(GetWorld()->SweepTestByChannel(M,M,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeBox(FVector{92,222,69}),Q))continue;
                C.Start=C.Pos=P;C.Dir=C.Forward=FVector::RightVector;
                UE_LOG(LogTemp,Display,TEXT("DriveTest park %d %d %s"),I,Type,*P.ToString());break;
            }
            break;
        }
    }
}

int ARangeGameMode::Nearby25() const
{
    double Best=Boarding25::CarRadius;
    int Pick=-1;
    FCollisionQueryParams Q;Q.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
    for(int I=0;I<Cars.Num();++I){
        const auto& C=Cars[I];
        const double Dist=FVector::Dist2D(FootEye,C.Pos);
        if(Dist>Best||(Pick>=0&&Dist==Best)||FMath::Abs(FootEye.Z-163-C.Pos.Z)>170||C.Wreck||C.Crush||C.Missing||C.BurnTime>=0||FMath::Abs(C.Run)>20||C.Slide.Size2D()>20||C.Root->GetOwner()->IsHidden())continue;
        FHitResult H;
        if(GetWorld()->LineTraceSingleByChannel(H,FootEye,C.Pos+FVector(0,0,99),ECC_Visibility,Q)&&H.GetActor()!=C.Root->GetOwner())continue;
        Best=Dist;Pick=I;
    }
    // Use the same nearest accessible vehicle for E and the HUD.
    if(Pick>=0){
        const double TankDist=FVector::Dist2D(FootEye,HullRoot->GetComponentLocation());
        if(!Boarding25::PreferCar(TankDist,Best,HullHP>0))return -1;
    }
    return Pick;
}

bool ARangeGameMode::UseCar25()
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(Driver25<0){
        Driver25=Nearby25();if(Driver25<0)return false;
        auto& C=Cars[Driver25];
        C.Run=C.Speed=0;CarMotion={};CameraYaw25=0;
        SelectTube(false);
        C.Ride={};C.Ride.Z=C.Pos.Z;C.Ride.Ready=true;
        for(double& Z:C.Surface29)Z=C.Pos.Z;
        OnFoot=Following=Looking=HasSight=false;AimBlend=0;MagazineTime=0;
        PC->PlayerCameraManager->UnlockFOV();
        Carbine->GetOwner()->SetActorHiddenInGame(true);
        Drive25(0);return true;
    }
    auto& C=Cars[Driver25];
    if(FMath::Abs(CarMotion.Speed)>75&&!C.Wreck)return false;
    FCollisionQueryParams Q;Q.AddIgnoredActor(PC->GetPawn());Q.AddIgnoredActor(C.Root->GetOwner());
    const FVector R=FVector::UpVector^C.Dir;
    for(auto Off:{-R*185,R*185,-C.Dir*315,C.Dir*315,-R*185-C.Dir*125,R*185-C.Dir*125}){
        FVector P=C.Pos+Off;P.Z=RoadHeight(P,Q);
        if((OverWater(P)&&P.Z<-13)||FVector::Dist2D(P,HullRoot->GetComponentLocation())<325)continue;
        if(GetWorld()->SweepTestByChannel(C.Pos+FVector(0,0,107),P+FVector(0,0,91),FQuat::Identity,ECC_Visibility,FCollisionShape::MakeCapsule(31,78),Q))continue;
        Switch30(-1);Driver25=-1;CarMotion={};OnFoot=true;FootEye=P+FVector(0,0,163);
        PC->GetPawn()->SetActorLocation(FootEye);PC->SetControlRotation(C.Dir.Rotation());
        Carbine->GetOwner()->SetActorHiddenInGame(false);Status=TEXT("Пешком");return true;
    }
    return false;
}

void ARangeGameMode::WheelStep25(double Dt,double Gas,double Turn,bool Brake)
{
    auto& C=Cars[Driver25];
    if(C.Wreck||C.Missing||C.BurnTime>=0){CarMotion={};return;}
    const FVector Up=FVector::UpVector;
    const double WheelSpeedBefore=CarMotion.Speed;
    const double Grade=(C.Surface29[0]+C.Surface29[1]-C.Surface29[2]-C.Surface29[3])/568.;
    if(!Brake&&FMath::Abs(CarMotion.Speed)>3)CarMotion.Speed-=981.*Grade*Dt*C.Ride.Grip;
    const double Yaw=CarMotion.Step(Dt,Gas*C.Ride.Grip,Turn,Brake&&C.Ride.Grip>.05,C.HalfZ>100)*C.Ride.Grip;
    const FVector D=FQuat(Up,Yaw).RotateVector(C.Dir).GetSafeNormal2D(),R=Up^D;
    FVector Next=C.Pos+(D*CarMotion.Speed+R*CarMotion.Side)*Dt;
    FCollisionQueryParams Q;Q.AddIgnoredActor(C.Root->GetOwner());Q.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
    FHitResult H;const FVector Lift=Up*(C.HalfZ+17);
    const FVector T=HullRoot->GetComponentTransform().InverseTransformPositionNoScale(Next);
    bool Hit=GetWorld()->SweepSingleByChannel(H,C.Pos+Lift,Next+Lift,D.Rotation().Quaternion(),ECC_Visibility,FCollisionShape::MakeBox(FVector{220,93,C.HalfZ-23}),Q);
    // A starting overlap must not prevent backing out of a wall.
    const bool Blocked=Hit&&(!H.bStartPenetrating||((Next-C.Pos)|H.Normal)<0);
    if(Blocked&&Hit&&H.GetActor()==BTRActor){
        Next=C.Pos;
        const double AbsSpeed=FMath::Abs(CarMotion.Speed);
        const double NDotD=H.ImpactNormal|D;
        const double NDotR=H.ImpactNormal|R;
        CarMotion.Speed=NDotD*AbsSpeed*0.23;
        CarMotion.Side=NDotR*AbsSpeed*0.23;
        if(AbsSpeed>80&&BTRCarCool<=0){
            BTRSpeed*=0.7;
            if(!BTRDead)BTRYawKick+=FMath::Sign(CarMotion.Speed)*0.15;
            Deform(C,H.ImpactPoint,-D*FMath::Sign(CarMotion.Speed),AbsSpeed);
            BTRCarCool=0.45f;
            ++BTRCarHits;
        }
    }else if(Blocked||(FMath::Abs(T.Z)<210&&FMath::Abs(T.X)<470&&FMath::Abs(T.Y)<300)||(OverWater(Next)&&PavementZ(Next)<-13)){
        double Speed=FMath::Abs(CarMotion.Speed);
        if(Hit&&Speed>590)Deform(C,H.ImpactPoint,-D*FMath::Sign(CarMotion.Speed),Speed);
        CarMotion.Speed=CarMotion.Side=0;
        Next=C.Pos;
    }
    SampleWheels29(C,Next,D,Q);
    const auto* Floor29=C.Surface29;
    const double A=Floor29[0],B=Floor29[1],L=Floor29[2],M=Floor29[3];
    Next.Z=(A+B+L+M)*.25;
    const double Trip=(Next-C.Pos)|D;
    for(int I=0;I<4;++I){
        double Path=Trip-(I%2?85.5:-85.5)*Yaw;
        if(I<2)Path=FMath::Sign(Path)*FMath::Sqrt(Path*Path+FMath::Square(284.*Yaw));
        C.Roll29[I]=FMath::Fmod(C.Roll29[I]+Path/36.,2.*PI);
    }
    const double Inv=1./FMath::Max(.0001,Dt);
    C.Ride.Step(Dt,A,B,L,M,FMath::Clamp((CarMotion.Speed-WheelSpeedBefore)*Inv,-2200.,2200.),
        CarMotion.Speed*Yaw*Inv,C.HalfZ>100);
    C.Dir=D;C.Pos=Next;
}

FString ARangeGameMode::Navigation25() const
{
    const auto& C=Cars[Driver25];
    if(C.Wreck||C.Missing||C.BurnTime>=0)return TEXT("Машина повреждена    E  Выйти");
    static const FIntPoint Path[]={
#include "Way25.inl"
    };
    auto Point=[](int I){return FVector(Path[I].X*100,Path[I].Y*100,0);};
    const int End=UE_ARRAY_COUNT(Path)-1;
    int Near=0;double Best=DBL_MAX;
    for(int I=0;I<=End;I++){
        double Sq=FVector::DistSquared2D(C.Pos,Point(I));
        if(Sq<Best){Near=I;Best=Sq;}
    }
    FVector Goal=Point(FMath::Min(End,Near+5))-C.Pos;
    int Remain=FMath::RoundToInt32(FMath::Sqrt(Best)*.01);
    for(int I=Near;I<End;I++)Remain+=FMath::RoundToInt32(FVector::Dist2D(Point(I),Point(I+1))*.01);
    if(Remain<45)return TEXT("Азовсталь   ·   Промзона");
    double Angle=FMath::UnwindDegrees(Goal.Rotation().Yaw-C.Dir.Rotation().Yaw);
    return FString::Printf(TEXT("Азовсталь   ~%d м    курс %s %d°"),Remain,Angle<0?TEXT("влево"):TEXT("вправо"),FMath::RoundToInt32(FMath::Abs(Angle)));
}

void ARangeGameMode::Switch30(int Type)
{
    if(Type==View30)return;
    if(View30>=0){
        Cab30[View30]->SetVisibility(false,true);Rim30->SetVisibility(false,true);
        if(Cars.IsValidIndex(Driver25))Cars[Driver25].Root->GetOwner()->SetActorHiddenInGame(false);
    }
    View30=Type;CameraYaw25=0;
    if(Type<0)return;
    auto Make30=[&](const TCHAR* Name){
        auto* A=GetWorld()->SpawnActor<AActor>();
        auto* P=NewObject<USceneComponent>(A);A->SetRootComponent(P);
        P->RegisterComponent();LoadSceneMesh(Name,P);A->SetActorEnableCollision(false);return P;
    };
    if(!Cab30[Type])Cab30[Type]=Make30(Type?TEXT("CabTruck30"):TEXT("CabCar30"));
    if(!Rim30)Rim30=Make30(TEXT("Steering30"));
    Cab30[Type]->SetVisibility(true,true);Rim30->SetVisibility(true,true);
    Cars[Driver25].Root->GetOwner()->SetActorHiddenInGame(true);
}

void ARangeGameMode::Drive25(float Dt)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(PC->WasInputKeyJustPressed(EKeys::BackSpace)){
        Switch30(-1);Driver25=-1;PC->ResetIgnoreMoveInput();PC->ResetIgnoreLookInput();PC->SetShowMouseCursor(true);
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
        ResetCity();Rebuild(42);StreetStart();return;
    }
    auto& C=Cars[Driver25];
    for(double T=FMath::Min(.1f,Dt);T>0;T-=1./60)
        WheelStep25(FMath::Min(T,1./60),PC->IsInputKeyDown(EKeys::W)-PC->IsInputKeyDown(EKeys::S),PC->IsInputKeyDown(EKeys::D)-PC->IsInputKeyDown(EKeys::A),PC->IsInputKeyDown(EKeys::SpaceBar));
    if(!C.Wreck)C.Root->SetWorldLocationAndRotation(FVector(C.Pos.X,C.Pos.Y,C.Ride.Z+C.HalfZ),FRotator(FMath::RadiansToDegrees(C.Ride.Pitch),C.Dir.Rotation().Yaw,FMath::RadiansToDegrees(C.Ride.Roll)));
    if(PC->IsInputKeyDown(EKeys::RightMouseButton)){
        float X,Y;PC->GetInputMouseDelta(X,Y);CameraYaw25=FMath::UnwindDegrees(CameraYaw25+X*.3);
    }else CameraYaw25*=FMath::Max(0.,1.-Dt*6.);
    PoseWheels29(C,true,CarMotion.Steer);
    if(C.Wreck||C.BurnTime>=0)Switch30(-1);
    else if(PC->WasInputKeyJustPressed(EKeys::C))Switch30(View30<0?int(C.HalfZ>100):-1);
    if(View30>=0){
        const auto T=C.Root->GetComponentTransform();
        const auto Eye30=T.TransformPositionNoScale(FVector(View30?93:0,-34,View30?69:42));
        auto Rot30=T.Rotator();
        Cab30[View30]->SetWorldLocationAndRotation(Eye30,Rot30);
        Rim30->SetWorldLocationAndRotation(Eye30+Rot30.RotateVector(FVector(39,0,-26)),Rot30.Quaternion()*FRotator(0,0,CarMotion.Steer*150).Quaternion());
        Rot30.Pitch-=9;Rot30.Yaw+=FMath::Clamp(double(CameraYaw25),-67.,67.);
        PC->GetPawn()->SetActorLocation(Eye30);PC->SetControlRotation(Rot30);return;
    }
    FVector V=C.Dir.RotateAngleAxis(CameraYaw25,FVector::UpVector);
    FVector Aim=C.Pos+FVector(0,0,C.HalfZ+75+C.Ride.Z-C.Pos.Z),Eye=Aim-V*796+FVector(0,0,285);
    FCollisionQueryParams Q;Q.AddIgnoredActor(PC->GetPawn());Q.AddIgnoredActor(C.Root->GetOwner());
    FHitResult Hit;
    if(GetWorld()->SweepSingleByChannel(Hit,Aim,Eye,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(18),Q))Eye=Hit.Location;
    PC->GetPawn()->SetActorLocation(Eye);PC->SetControlRotation((Aim+V*235-Eye).Rotation());
}

void ARangeGameMode::TestDrive25()
{
    int N=Frame25++;
    if(N==18){HurtHull(100);ToggleFoot();Pass25=OnFoot&&HullHP==0;}
    if(N==22||N==114){
        int Type=N==22?81:114;
        for(auto& C:Cars)if(C.HalfZ==Type&&C.Span==0&&FVector::Dist2D(C.Pos,HullRoot->GetComponentLocation())<2400){
            FootEye=C.Pos+FVector(Type==81?-178:178,0,163);Trip25=C.Pos;ToggleFoot();break;
        }
        Pass25&=Driver25>=0&&!OnFoot;
        UE_LOG(LogTemp,Display,TEXT("DriveTest type %d entered %d pass %d"),Type,Driver25,int(Pass25));
    }
    if(Driver25>=0){
        if(N>=115&&N<=141)WheelStep25(1./60,1,0,N>=132);
        if(N>32&&N<100)WheelStep25(1./60,1,N<46?.16:0,N>=73);
        if(N==59||N==129)Switch30(int(N==129));
        if(N==69||N==139)Switch30(-1);
        Drive25(0);
        if(N==64||N==134)FScreenshotRequest::RequestScreenshot(N==64?TEXT("CabCar30.png"):TEXT("CabTruck30.png"),true,false);
        if(N==54||N==128)FScreenshotRequest::RequestScreenshot(N==54?TEXT("Drive25.png"):TEXT("Truck25.png"),true,false);
        if(N==101||N==142){
            double Distance=FVector::Dist2D(Cars[Driver25].Pos,Trip25);
            if(N==101)Pass25&=Distance>80;else Pass25&=Distance>8;
            ToggleFoot();Pass25&=OnFoot&&Driver25<0;
            UE_LOG(LogTemp,Display,TEXT("DriveTest exit %.1f pass %d"),Distance,int(Pass25));
        }
    }
    if(N==146){
        static const FIntPoint Path25[]={
#include "Way25.inl"
        };
        FCollisionQueryParams Q;Q.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
        for(const auto& C:Cars)Q.AddIgnoredActor(C.Root->GetOwner());
        int Wet=0,Blockers=0;
        for(int I=1;I<int(UE_ARRAY_COUNT(Path25));I++){
            FVector A(Path25[I-1].X*100,Path25[I-1].Y*100,92),B(Path25[I].X*100,Path25[I].Y*100,92);
            FHitResult H;
            if(GetWorld()->SweepSingleByChannel(H,A,B,(B-A).Rotation().Quaternion(),ECC_Visibility,FCollisionShape::MakeBox(FVector(221,94,48)),Q)){
                if(Blockers++<12)UE_LOG(LogTemp,Display,TEXT("Route25 object %d %s %s"),I,*A.ToString(),*GetNameSafe(H.GetComponent()));
            }
            for(int J=0;J<10;J++){
                FVector P=FMath::Lerp(A,B,J*.1);
                if(OverWater(P)&&PavementZ(P)<-13&&Wet++<6)UE_LOG(LogTemp,Display,TEXT("Route25 wet %d %s"),I,*P.ToString());
            }
        }
        UE_LOG(LogTemp,Display,TEXT("Route25 wet samples %d static contacts %d"),Wet,Blockers);
    }
    if(N==150){UE_LOG(LogTemp,Display,TEXT("DriveTest %s"),Pass25?TEXT("PASS"):TEXT("FAIL"));FPlatformMisc::RequestExitWithStatus(false,Pass25?0:1);}
}
