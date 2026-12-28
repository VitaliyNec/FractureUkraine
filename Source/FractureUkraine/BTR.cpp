#include "RangeGameMode.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "UnrealClient.h"

void ARangeGameMode::BuildBTR()
{
    BTRActor=GetWorld()->SpawnActor<AActor>();
    auto Part=[&](USceneComponent* Parent,const TCHAR* Name){
        auto* P=NewObject<USceneComponent>(BTRActor);
        if(Parent)P->SetupAttachment(Parent);else BTRActor->SetRootComponent(P);
        P->RegisterComponent();LoadSceneMesh(Name,P);return P;
    };
    BTRRoot=Part(nullptr,TEXT("BTRHull"));
    BMPTower=Part(BTRRoot,TEXT("BMPTower"));
    BTRGun=Part(BMPTower,TEXT("BTRGun"));
    auto Bounds=[&](USceneComponent* Parent,FVector Center,FVector Half){
        auto* B=NewObject<UBoxComponent>(BTRActor);
        B->SetupAttachment(Parent);B->SetRelativeLocation(Center);B->InitBoxExtent(Half);
        B->SetCollisionResponseToAllChannels(ECR_Ignore);
        B->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        B->SetCollisionResponseToChannel(ECC_Vehicle,ECR_Block);
        B->RegisterComponent();
        return B;
    };
    BTRHullBox=Bounds(BTRRoot,{0,0,88},{362,150,92});
    BMPTowerBox=Bounds(BMPTower,{10,0,26},{64,64,30});
    BTRTracer=Detail(nullptr,FVector::ZeroVector,{56,6,6},0xffc04a);
    BTRFlash=NewObject<UPointLightComponent>(BTRActor);
    BTRFlash->SetupAttachment(BTRGun);
    BTRFlash->SetRelativeLocation({132,0,0});
    BTRFlash->SetCastShadows(false);
    BTRFlash->SetLightColor(FLinearColor(1,.42f,.12f));
    BTRFlash->SetAttenuationRadius(1100);
    BTRFlash->SetIntensity(0);
    BTRFlash->RegisterComponent();
    ResetBTR();
}

void ARangeGameMode::ResetBTR()
{
    BTRAimMax=0;
    BTRHP=100;BTRShots=0;BTRDead=false;BTRReload=4;BTRRoundAge=-1;BTRSpeed=0;BTRArmorHits=0;
    BTRBurst=0;BTRMode=3;BTRDistMin=1e9;BTRHitFlash=0;
    for(auto& Pair:BTRPaint)Pair.Key->SetVectorParameterValue(TEXT("Color"),Pair.Value);
    BMPTower->SetRelativeLocationAndRotation({30,0,170},FRotator::ZeroRotator);
    BTRGun->SetRelativeLocationAndRotation({52,-16,24},FRotator(0,0,-4));
    BTRRoot->SetWorldLocationAndRotation({-3800,-10600,-6},FRotator(0,76,0));
    BTRStart=BTRRoot->GetComponentLocation();
    BTRTracer->SetActorHiddenInGame(true);
    BTRFlash->SetIntensity(0);
    BTRActor->SetActorHiddenInGame(false);
    BTRActor->SetActorEnableCollision(true);
    BTRVisible=true;
}

void ARangeGameMode::UpdateBTR(float Dt)
{
    if(!BTRRoot)return;
    Dt=FMath::Clamp(Dt,0.f,.05f);
    auto* PC=GetWorld()->GetFirstPlayerController();
    const bool Enabled=Hostiles&&Duel&&GuardClock<0&&RideClock<0&&CityClock<0&&TestDrive<0&&DemoTime<0&&TestTime<0&&DuelClock<0&&!BTRDead;
    if(BTRVisible!=Enabled){
        BTRVisible=Enabled;
        BTRActor->SetActorHiddenInGame(!Enabled);
        BTRActor->SetActorEnableCollision(Enabled);
        if(!Enabled){BTRRoundAge=-1;BTRTracer->SetActorHiddenInGame(true);BTRFlash->SetIntensity(0);}
    }
    if(!Enabled)return;
    BTRReload-=Dt;
    BTRHitFlash=FMath::Max(0,BTRHitFlash-Dt);
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(BTRActor);
    if(PC&&PC->GetPawn())Q.AddIgnoredActor(PC->GetPawn());
    const FVector Root=BTRRoot->GetComponentLocation();
    const bool Aboard=OnFoot&&PC&&PC->GetPawn();
    const FVector Aim=Aboard?PC->GetPawn()->GetActorLocation()+FVector(0,0,64):HullRoot->GetComponentLocation()+FVector(0,0,110);
    const double Dist=FVector::Dist(Root,Aim);
    const FVector TowerPos=BMPTower->GetComponentLocation();
    FHitResult SeesHit;
    const bool SeesAny=GetWorld()->LineTraceSingleByChannel(SeesHit,TowerPos,Aim,ECC_Visibility,Q);
    // the target itself must not count as a sight blocker
    const bool Sees=Dist<9000&&(!SeesAny||SeesHit.GetActor()==HullRoot->GetOwner());
    BTRDistMin=FMath::Min(BTRDistMin,Dist);
    // engagement doctrine: hold standoff, peel off when hit or too close,
    // flee once badly damaged - never ram the target
    if(BTRHP<=55)BTRMode=2;
    else if(BTRHitFlash>0||Dist<1150)BTRMode=1;
    else if(Dist>3200)BTRMode=0;
    else if(Dist<1900)BTRMode=1;
    else BTRMode=3;
    auto Probe=[&](float Off,float Len)->bool{
        const auto Dir=FRotator(0,BTRRoot->GetComponentRotation().Yaw+Off,0).Vector();
        FHitResult H;
        return !GetWorld()->LineTraceSingleByChannel(H,Root+FVector(0,0,72),Root+FVector(0,0,72)+Dir*Len,ECC_Visibility,Q);
    };
    float Want=(Aim-Root).Rotation().Yaw;
    float Target=0;
    if(BTRMode==0)Target=620;
    else if(BTRMode==1)Target=-430;
    else if(BTRMode==2){Target=760;Want+=180;}
    const bool PF=Probe(0,560);
    if(Target>0&&!PF){
        // obstacle ahead: arc around it through the clear side instead of stopping
        const bool L=Probe(40,560),R=Probe(-40,560);
        if(L)Want+=38;else if(R)Want-=38;else Target=0;
    }
    if(Target<0&&!Probe(180,430))Target=0;
    if(Dist<700&&BTRMode!=1)Target=FMath::Min(Target,-300);
    const float Steer=FMath::Clamp(FMath::FindDeltaAngleDegrees(BTRRoot->GetComponentRotation().Yaw,Want)*(BTRMode==3?.9f:2.2f),-46.f,46.f);
    BTRSpeed=FMath::FInterpConstantTo(BTRSpeed,FMath::Abs(Target),Dt,700);
    const float Yaw=BTRRoot->GetComponentRotation().Yaw+Steer*Dt;
    BTRRoot->SetWorldRotation(FRotator(0,Yaw,0));
    const auto Dir=FRotator(0,Yaw,0).Vector();
    const float Sgn=Target<0?-1.f:1.f;
    FVector Next=Root+Dir*BTRSpeed*Sgn*Dt;
    const double RoadZ=RoadHeight(Next,Q);
    if(RoadZ<Root.Z-260)BTRSpeed=0;
    else BTRRoot->SetWorldLocation(FVector(Next.X,Next.Y,RoadZ));
    const FVector TowerAim=Aim-TowerPos;
    if(Sees)BTRAimMax=FMath::Max(BTRAimMax,(BMPTower->GetForwardVector()|TowerAim.GetSafeNormal()));
    if(Sees&&BTRHP>0){
        BMPTower->SetWorldRotation(FMath::RInterpConstantTo(BMPTower->GetComponentRotation(),FRotator(0,TowerAim.Rotation().Yaw,0),Dt,40));
        BTRGun->SetRelativeRotation(FRotator(FMath::Clamp(TowerAim.Rotation().Pitch,-6.f,16.f),0,0));
        if((BMPTower->GetForwardVector()|TowerAim.GetSafeNormal())>.995&&BTRReload<=0&&BTRRoundAge<0&&BTRMode!=2){
            BTRRoundAge=0;BTRShots++;BTRBurst++;
            BTRReload=BTRBurst>=3?5.6f:.55f;
            if(BTRBurst>=3)BTRBurst=0;
            BTRRoundPos=BTRGun->GetComponentTransform().TransformPosition({132,0,0});
            BTRRoundVel=(TowerAim+ShotOffset()*.4f).GetSafeNormal()*5200;
            BTRFlash->SetWorldLocation(BTRRoundPos);
            Cue(2,.42f);
        }
    }
    BTRGun->SetRelativeLocation({52-16.*FMath::Max(0.f,1.f-BTRRoundAge*3.f),-16,24});
    BTRFlash->SetIntensity(BTRRoundAge>=0&&BTRRoundAge<.09f?90000:0);
    if(BTRRoundAge>=0)StepBTRRound(Dt);
}

void ARangeGameMode::StepBTRRound(float Dt)
{
    BTRRoundAge+=Dt;
    const FVector End=BTRRoundPos+BTRRoundVel*Dt;
    auto* PC=GetWorld()->GetFirstPlayerController();
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(BTRActor);
    FHitResult Block;
    const bool Solid=GetWorld()->LineTraceSingleByChannel(Block,BTRRoundPos,End,ECC_Visibility,Q);
    if(OnFoot&&PC&&PC->GetPawn()){
        const FVector D=End-BTRRoundPos;
        const double T=FMath::Clamp(double((FootEye-BTRRoundPos)|D)/FMath::Max(1.,double(D|D)),0.,1.);
        if(FVector::Dist(BTRRoundPos+D*T,FootEye)<170){
            Health=FMath::Max(0,Health-18);HitGlow=.31f;Cue(7,.3f);
            Status=Health?TEXT("Попадание · вы ранены"):TEXT("Вы выбыли · R Заново");
        }
    }
    FVector Contact;EModule Zone;
    if(!Solid&&TraceArmor(BTRRoundPos,End,Contact,Zone)){
        BTRRoundAge=-1;BTRTracer->SetActorHiddenInGame(true);
        Cue(5,1);BurstAxis=-BTRRoundVel.GetSafeNormal();
        BTRArmorHits++;
        ApplyStrike(12,Zone,Contact);
    }else if(Solid){
        BTRRoundAge=-1;BTRTracer->SetActorHiddenInGame(true);
        Blast=Block.ImpactPoint;BlastAge=0;Cue(5,.4f);
        if(!HitCar(Block.GetComponent(),BTRRoundVel.GetSafeNormal()))
            Impact(Block.GetComponent(),Blast,BTRRoundVel.GetSafeNormal());
    }else if(BTRRoundAge>3.4f){
        BTRRoundAge=-1;BTRTracer->SetActorHiddenInGame(true);
    }
    if(BTRRoundAge>=0){
        BTRRoundPos=End;
        BTRTracer->SetActorLocationAndRotation(End,BTRRoundVel.Rotation());
        BTRTracer->SetActorHiddenInGame(false);
    }
}

void ARangeGameMode::HitBTR(FVector Point,FVector Normal)
{
    if(!BTRHP)return;
    const FVector Local=BTRRoot->GetComponentTransform().InverseTransformPosition(Point);
    const double Angle=FMath::Abs(Velocity.GetSafeNormal()|Normal);
    const bool Top=Local.Z>=150;
    BTRHP=FMath::Max(0,BTRHP-FMath::RoundToInt((Top?52.:Local.Z>=60?38.:26.)*(.64+.36*Angle)));
    BTRReload=FMath::Max(BTRReload,2.f);BTRHitFlash=6;Cue(5,.7f);
    if(!BTRHP){
        BTRDead=true;BTRRoundAge=-1;BTRTracer->SetActorHiddenInGame(true);BTRFlash->SetIntensity(0);
        BMPTower->SetRelativeRotation(FRotator(6,0,0));
        for(auto& Pair:BTRPaint)Pair.Key->SetVectorParameterValue(TEXT("Color"),Pair.Value*.19f);
        Status=TEXT("БТР-80 уничтожен");
    }else Status=FString::Printf(TEXT("БТР-80 повреждён · %d%%"),BTRHP);
}

void ARangeGameMode::TestBTR(float Dt)
{
    BTRTest+=Dt;
    if(BTRCheck==0){
        BTRCheck=1;
        StreetStart();ResetBTR();
        BTRStart=BTRRoot->GetComponentLocation();
        BTRDist0=FVector::Dist(BTRRoot->GetComponentLocation(),HullRoot->GetComponentLocation());
    }
    UpdateBTR(Dt);
    const double Dist=FVector::Dist(BTRRoot->GetComponentLocation(),HullRoot->GetComponentLocation());
    const auto ToAim=(HullRoot->GetComponentLocation()+FVector(0,0,110)-BMPTower->GetComponentLocation()).GetSafeNormal();
    if(BTRCheck==1&&BTRTest>4){
        BTRCheck=2;
        BTRCheckMoved=FVector::Dist(BTRStart,BTRRoot->GetComponentLocation())>250&&Dist<BTRDist0-150;
        BTRCheckStand=BTRDistMin>1000;
        FScreenshotRequest::RequestScreenshot(TEXT("BTRInGame.png"),true,false);
    }
    if(BTRCheck==2&&BTRTest>13)FScreenshotRequest::RequestScreenshot(TEXT("BTRClose.png"),true,false);
    if(BTRCheck==2&&BTRTest>14)BTRCheck=3;
    if(BTRCheck==3){
        BTRHP=1;
        HitBTR(BTRRoot->GetComponentLocation()+FVector(0,0,120),FVector::ZeroVector);
        BTRCheck=4;
    }
    if(BTRCheck==4&&BTRTest>17){
        BTRCheckAim=BTRAimMax>.95;
        const bool Pass=BTRCheckMoved&&BTRCheckAim&&BTRCheckStand&&BTRShots>=2&&(HullHP<100||Health<100||BTRArmorHits>0)&&BTRDead;
        UE_LOG(LogTemp,Display,TEXT("BTRTest %s moved=%d aim=%d stand=%d shots=%d armorHits=%d hull=%d dead=%d aimmax=%.2f"),
            Pass?TEXT("PASS"):TEXT("FAIL"),BTRCheckMoved,BTRCheckAim,BTRCheckStand,BTRShots,BTRArmorHits,HullHP,BTRDead,BTRAimMax);
        FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
    }
}