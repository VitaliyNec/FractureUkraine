#include "RangeGameMode.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "UnrealClient.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"

void ARangeGameMode::BuildRival()
{
    auto* Vehicle=GetWorld()->SpawnActor<AActor>();
    auto Part=[&](USceneComponent* Parent,const TCHAR* Name){
        auto* P=NewObject<USceneComponent>(Vehicle);
        if(Parent)P->SetupAttachment(Parent);else Vehicle->SetRootComponent(P);
        P->RegisterComponent();LoadSceneMesh(Name,P);return P;
    };
    Opponent=Part(nullptr,TEXT("RivalHull"));
    RivalTower=Part(Opponent,TEXT("RivalTower"));
    LoadSceneMesh(TEXT("RivalTrim25"),RivalTower);
    RivalGun=Part(RivalTower,TEXT("RivalGun"));
    for(int J=0;J<2;J++)BeltSide[J]=Part(Opponent,TEXT("RivalBelt"));
    RivalBanner=NewObject<UProceduralMeshComponent>(Vehicle);
    RivalBanner->SetupAttachment(RivalTower);
    RivalBanner->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    RivalBanner->RegisterComponent();
    FabricFlag(RivalBanner,true);
    auto Bounds=[&](USceneComponent* Parent,FVector Center,FVector Half){
        auto* B=NewObject<UBoxComponent>(Vehicle);
        B->SetupAttachment(Parent);B->SetRelativeLocation(Center);B->InitBoxExtent(Half);
        B->SetCollisionResponseToAllChannels(ECR_Ignore);
        B->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        B->SetCollisionResponseToChannel(ECC_Vehicle,ECR_Block);
        B->RegisterComponent();
        return B;
    };
    HullBox=Bounds(Opponent,{0,0,70},{285,172,69});
    TowerBox=Bounds(RivalTower,{-18,0,3},{151,111,46});
    RoundFX=Detail(nullptr,FVector::ZeroVector,{62,8,8},0xffac37);
    auto Light=[&](){
        auto* L=NewObject<UPointLightComponent>(Vehicle);
        L->SetCastShadows(false);L->SetIntensity(0);
        L->SetLightColor(FLinearColor(1,.28f,.047f));
        L->SetAttenuationRadius(1240);L->RegisterComponent();return L;
    };
    GunLight=Light();
    auto* Sheet=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Plume=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_Plume.M_Plume"));
    for(int Id=0;Id<2;Id++){
        FireLight[Id]=Light();
        for(int J=0;J<21;J++){
            auto* P=Detail(nullptr,FVector::ZeroVector,{1,1,1},0x34352f);
            auto* M=P->GetStaticMeshComponent();
            M->SetStaticMesh(Sheet);M->SetCastShadow(false);
            auto* Material=UMaterialInstanceDynamic::Create(Plume?Plume:BaseMaterial.Get(),M);
            M->SetMaterial(0,Material);CloudMaterials.Add(Material);CloudsFX.Add(P);
        }
        for(int J=0;J<38;J++)Shrapnel.Add(Detail(nullptr,FVector::ZeroVector,
            J%4?FVector(4,4,21):FVector(44,22,9),J%4?0xff9d24:0x252522));
    }
    InitMotion();
    ResetRival();
}

void ARangeGameMode::ResetRival()
{
    Mode=ETravel::Patrol;Lost=100;Memory=FVector::ZeroVector;ClearRoute();FirstHunt=false;
    ReachedCover=Returned=WasVisible=WatchRival=false;
    HideTimer=RivalSpeed=ObserveTime=0;Odometer=0;RivalShots=0;PatrolIndex=0;
    HullHP=RivalHP=100;LockTime=0;TrackHit=TurretHit=RoundHit=false;
    for(auto& Pair:RivalPaint)Pair.Key->SetVectorParameterValue(TEXT("Color"),Pair.Value);
    Burn[0]=Burn[1]=-1;Reload=5;RoundAge=-1;Flying=false;Cooldown=RecoilTime=0;
    Tracer->SetActorHiddenInGame(true);RoundFX->SetActorHiddenInGame(true);
    GunLight->SetIntensity(0);
    for(auto* L:FireLight)L->SetIntensity(0);
    for(auto* A:CloudsFX)A->SetActorHiddenInGame(true);
    for(auto* A:Shrapnel)A->SetActorHiddenInGame(true);
    Opponent->SetWorldLocationAndRotation({-1440,-6540,-6},FRotator(0,178,0));
    RivalTower->SetRelativeLocationAndRotation({0,0,184},FRotator(0,-58,0));
    RivalGun->SetRelativeLocationAndRotation(FVector::ZeroVector,FRotator::ZeroRotator);
    for(int J=0;J<2;J++)BeltSide[J]->SetRelativeLocationAndRotation({0,J?139.:-139.,0},FRotator::ZeroRotator);
    RivalBanner->SetVisibility(true);
    Banner->SetVisibility(true);
}

void ARangeGameMode::HitRival(FVector Point,FVector Normal)
{
    if(!RivalHP)return;
    const FVector Local=Opponent->GetComponentTransform().InverseTransformPosition(Point);
    const double Angle=FMath::Abs(Velocity.GetSafeNormal()|Normal);
    const bool Top=Local.Z>=138,Low=Local.Z<65;
    if(Low){
        TrackHit=true;
        const int J=Local.Y>0;
        BeltSide[J]->SetRelativeLocationAndRotation({-18,J?201.:-201.,-6},FRotator(0,J?9:-9,J?72:-72));
        BeltSide[J]->AddLocalOffset({0,0,-32});
    }
    if(Top)TurretHit=true;
    RivalHP=FMath::Max(0,RivalHP-FMath::RoundToInt((Low?33.:Top?49.:55.)*(.64+.36*Angle)*(FootRocket?.68:1.)));
    Reload=FMath::Max(Reload,2.f);Cue(5,.7f);
    Status=Low?TEXT("Повреждена гусеница"):Top?TEXT("Башня заклинила"):TEXT("Повреждён корпус");
    if(!RivalHP){
        BrokenPose=RivalTower->GetRelativeRotation();
        for(auto& Pair:RivalPaint)Pair.Key->SetVectorParameterValue(TEXT("Color"),Pair.Value*.19f);
        Burn[0]=0;RivalBanner->SetVisibility(false);Cue(3,1);Cue(2,.8f);
        Status=TEXT("Танк противника уничтожен");
    }
    else if(!TrackHit&&Lost<4&&DuelClock<0){Mode=ETravel::Withdraw;ClearRoute();}
    UE_LOG(LogTemp,Display,TEXT("Rival hit HP=%d track=%d tower=%d"),RivalHP,TrackHit,TurretHit);
}

void ARangeGameMode::UpdateRival(float Dt)
{
    Dt=FMath::Min(.05f,Dt);
    auto* PC=GetWorld()->GetFirstPlayerController();
    const bool Enabled=!Protected30&&Duel&&GuardClock<0&&RideClock<0&&CityClock<0&&TestDrive<0&&TestTime<0&&DemoTime<0;
    if(Enabled!=TargetVisible||!Enabled){
        TargetVisible=Enabled;
        Opponent->GetOwner()->SetActorHiddenInGame(!Enabled);
        Opponent->GetOwner()->SetActorEnableCollision(Enabled);
        if(!Enabled){
            RivalMotor->SetVolumeMultiplier(0.f);
            for(auto* A:Trail)A->SetActorHiddenInGame(true);
            RoundAge=-1;RoundFX->SetActorHiddenInGame(true);
            for(auto* A:CloudsFX)A->SetActorHiddenInGame(true);
            for(auto* A:Shrapnel)A->SetActorHiddenInGame(true);
            GunLight->SetIntensity(0);BurnFX(1,Dt);return;
        }
    }
    
    Reload-=Dt;
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(Opponent->GetOwner());Q.AddIgnoredActor(PC->GetPawn());
    const FVector Target=HullRoot->GetComponentLocation()+FVector(0,0,110);
    const bool Mobile=DuelClock<0&&DamageClock<0;
    const bool Sees=FVector::DistSquared(Target,RivalTower->GetComponentLocation())<FMath::Square(13600.)&&
        !GetWorld()->LineTraceTestByChannel(RivalTower->GetComponentLocation(),Target,ECC_Visibility,Q);
    if(Mobile)Navigate(Dt,Q,Sees,Target);
    else{
        RivalMotor->SetVolumeMultiplier(.001f);
        for(auto* A:Trail)A->SetActorHiddenInGame(true);
    }
    const FVector Root=RivalTower->GetComponentLocation();
    const FVector Aim=Target-Root;
    if(RivalHP>0&&HullHP>0&&!TurretHit&&Sees){
        auto Yaw=FRotator(0,Aim.Rotation().Yaw,0);
        RivalTower->SetWorldRotation(FMath::RInterpConstantTo(RivalTower->GetComponentRotation(),Yaw,Dt,49));
        RivalGun->SetRelativeRotation(FRotator(Aim.Rotation().Pitch,0,0));
        if(Reload<=0&&RoundAge<0&&(!Mobile||Mode==ETravel::Engage)&&(RivalGun->GetForwardVector()|Aim.GetSafeNormal())>.999&&
           !GetWorld()->LineTraceTestByChannel(Root,Target,ECC_Visibility,Q)){
            RoundAge=0;Reload=TrackHit?10:7;
            RivalShots++;
            if(Mobile&&!TrackHit){Mode=ETravel::Withdraw;ClearRoute();}
            const auto Direction=(Aim+(Mobile?ShotOffset():FVector::ZeroVector)).GetSafeNormal();
            RoundPos=Root+Direction*FMath::Min(370.,Aim.Size()*.45);
            RoundVelocity=Direction*4650;
            RoundFX->SetActorHiddenInGame(false);Cue(2,.5f);
            GunLight->SetWorldLocation(RoundPos);
        }
    }
    GunLight->SetIntensity(RoundAge>=0&&RoundAge<.09f?165000:0);
    RivalGun->SetRelativeLocation({RoundAge>=0?-24.*FMath::Max(0.,1.-RoundAge*3.):0,0,0});
    if(RoundAge>=0){
        RoundAge+=Dt;
        const FVector End=RoundPos+RoundVelocity*Dt;
        FHitResult Block;
        const bool Solid=GetWorld()->LineTraceSingleByChannel(Block,RoundPos,End,ECC_Visibility,Q);
        FVector Contact;EModule Zone;
        if(TraceArmor(RoundPos,Solid?Block.ImpactPoint:End,Contact,Zone)){
            RoundAge=-1;RoundHit=true;Cue(5,1);
            BurstAxis=-RoundVelocity.GetSafeNormal();ApplyStrike(22,Zone,Contact);
        }else if(Solid){
            Blast=Block.ImpactPoint;BlastAge=0;RoundAge=-1;Cue(5,.4f);
            HitCar(Block.GetComponent(),RoundVelocity.GetSafeNormal());
        }else if(RoundAge>3.4f)RoundAge=-1;
        RoundPos=End;
        RoundFX->SetActorLocationAndRotation(End,RoundVelocity.Rotation());
        RoundFX->SetActorHiddenInGame(RoundAge<0);
    }
    BurnFX(0,Dt);BurnFX(1,Dt);
}

void ARangeGameMode::DuelDemo(float Dt)
{
    float Prev=DuelClock;DuelClock+=FMath::Min(.05f,Dt);
    auto At=[&](float T){return Prev<T&&DuelClock>=T;};
    const auto Origin=Opponent->GetComponentLocation();
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(DuelClock<2.1f||DuelClock>6.2f){
        const FVector Eye=Origin+FVector(-780,948,317);
        PC->GetPawn()->SetActorLocation(Eye);
        PC->SetControlRotation((Origin+FVector(0,0,178)-Eye).Rotation());
    }else ChaseCamera();
    if(At(3.52f))Fire(Origin+FVector(0,0,30));
    if(At(5.f))Fire(Origin+FVector(0,0,185));
    if(At(6.65f)||At(8.2f))if(RivalHP>0)Fire(Origin+FVector(0,0,88));
    if(AutoDuel){
        if(At(.91f))FScreenshotRequest::RequestScreenshot(TEXT("Rival07.png"),true,false);
        if(At(2.64f))FScreenshotRequest::RequestScreenshot(TEXT("Combat07.png"),true,false);
        if(Burn[0]>=.29f&&Burn[0]-FMath::Min(.05f,Dt)<.29f)FScreenshotRequest::RequestScreenshot(TEXT("Blast07.png"),true,false);
        if(At(10.7f))FScreenshotRequest::RequestScreenshot(TEXT("Wreck07.png"),true,false);
    }
    if(DuelClock>11.5f){
        DuelClock=-1;Following=true;ChaseCamera();
        if(AutoDuel){
            bool Pass=RoundHit&&HullHP==78&&RivalHP==0&&TurretHit&&TrackHit&&Burn[0]>1;
            UE_LOG(LogTemp,Display,TEXT("DuelTest %s player=%d rival=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),HullHP,RivalHP);
            ResetCity();
            Pass=Pass&&HullHP==100&&RivalHP==100&&!TrackHit&&!TurretHit&&Burn[0]<0;
            FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
        }
    }
}

void ARangeGameMode::BurnFX(int Id,float Dt)
{
    const int VehicleHealth=Id?HullHP:RivalHP;
    if(VehicleHealth==100)return;
    const bool Exhaust=Id&&VehicleHealth>0&&PartHP[2]<100;
    const auto P=Exhaust?HullRoot->GetComponentTransform().TransformPosition(FVector(-211,0,144)):
        (Id?HullRoot:Opponent)->GetComponentLocation()+FVector(0,0,146);
    const bool Dead=VehicleHealth==0;
    if(Dead)Burn[Id]+=Dt;
    const double Age=Dead?Burn[Id]:GetWorld()->GetTimeSeconds();
    if(!Id&&Dead){
        const double Lift=FMath::Max(0.,410*Age-490*Age*Age);
        RivalTower->SetRelativeLocation({-38*FMath::Min(Age*2,1.),0,184+Lift});
        RivalTower->SetRelativeRotation(BrokenPose+FRotator(-12,18,16)*FMath::Min(1.,Age*2));
    }
    auto* L=FireLight[Id];
    L->SetWorldLocation(P+FVector(0,0,168));
    L->SetIntensity(Dead?float(380000*FMath::Exp(-Age*5)+(20000+6000*FMath::Sin(19*Age))*FMath::Clamp(14-Age,0.,1.)):0.f);
    const FVector Eye=GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation();
    for(int J=0;J<21;J++){
        const int K=Id*21+J;
        auto* Actor=CloudsFX[K];
        const bool Initial=J<9,Flame=J>=9&&J<14;
        const double T=Initial?Age:FMath::Fmod(Age+J*.493,Flame?1.1:3.5);
        const bool Show=Dead?(Initial?Age<1.8:Age<(Flame?14:27)):(J>=(Exhaust&&!PartHP[2]?14:18));
        Actor->SetActorHiddenInGame(!Show);
        if(!Show)continue;
        const double Life=Initial?T/1.8:Flame?T/1.1:T/3.5;
        const double R=Initial?FMath::Min(T*510,185.)*(J%3)*.51:Flame?82.:48.;
        const double Radius=Initial?170+380*FMath::Min(T*2.6,1.):(Flame?142:Dead?235:88)*(1+Life);
        FVector Center=P+FVector(FMath::Cos(J*2.4)*R+T*T*24,FMath::Sin(J*2.4)*R,Initial?70+T*(117+J*19):T*(Flame?161:212));
        if(Dead&&!Initial)Center.Z=FMath::Min(Center.Z,P.Z+90+Age*345);
        Actor->SetActorLocationAndRotation(Center,FRotationMatrix::MakeFromZ(Eye-Center).Rotator());
        Actor->SetActorScale3D({Radius*.01,Radius*.01,1});
        auto* Mat=CloudMaterials[K];
        const float Heat=Initial?FMath::Clamp(1.35-T*1.55,0.,1.):Flame?.94*(1-Life*.53):0;
        Mat->SetVectorParameterValue(TEXT("State"),FLinearColor(float(T),Heat,float(J)*.113f));
        const double Alpha=Initial?1-Life:4*Life*(1-Life)*(Dead?.83:.45);
        Mat->SetScalarParameterValue(TEXT("Fade"),float(Alpha*(Dead?FMath::Clamp((Flame?14.:27.)-Age,0.,1.):1.)));
    }
    if(!Dead||Age>3.5)return;
    for(int J=0;J<38;J++){
        auto* A=Shrapnel[Id*38+J];
        FVector V(FMath::Cos(J*2.4)*(190+J*12),FMath::Sin(J*2.4)*(190+J*12),315+(J*457)%970);
        FVector X=P+V*Age-FVector(0,0,490*Age*Age);
        A->SetActorHiddenInGame(X.Z<P.Z-135||Age>2.9);
        A->SetActorLocationAndRotation(X,J%4?FRotationMatrix::MakeFromZ(V-FVector(0,0,980*Age)).Rotator():FRotator(Age*373,J*26,Age*265));
    }
}
