#include "RangeGameMode.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"
#include "Engine/Engine.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"

void ARangeGameMode::BuildBTR()
{
    BTRActor=GetWorld()->SpawnActor<AActor>();
    auto Part=[&](USceneComponent* Parent,const TCHAR* Name){
        auto* P=NewObject<USceneComponent>(BTRActor);
        if(Parent)P->SetupAttachment(Parent);else BTRActor->SetRootComponent(P);
        P->RegisterComponent();LoadSceneMesh(Name,P);return P;
    };
    BTRRoot=Part(nullptr,TEXT("BTRHull33"));
    BMPTower=Part(BTRRoot,TEXT("BMPTower33"));
    BTRGun=Part(BMPTower,TEXT("BTRGun33"));
    auto Bounds=[&](USceneComponent* Parent,FVector Center,FVector Half){
        auto* B=NewObject<UBoxComponent>(BTRActor);
        B->SetupAttachment(Parent);B->SetRelativeLocation(Center);B->InitBoxExtent(Half);
        B->SetCollisionResponseToAllChannels(ECR_Ignore);
        B->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        B->SetCollisionResponseToChannel(ECC_Vehicle,ECR_Block);
        B->RegisterComponent();
        return B;
    };
    BTRHullBox=Bounds(BTRRoot,{30,0,88},{422,150,92});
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
    BTRWreckClock=BTRCarCool=BTRTankCool=BTRChipClock=BTRForceSpeed=BTRForceYaw=0;
    BTRYawKick=0;BTRPenetration=false;BTRCarHits=BTRWallHits=0;BTRShotsAtDeath=0;
    for(auto& Pair:BTRPaint)Pair.Key->SetVectorParameterValue(TEXT("Color"),Pair.Value);
    for(auto* A:BTRFx)if(IsValid(A))A->Destroy();
    BTRFx.Reset();
    for(auto* P:BTRSmoke)if(IsValid(P))P->Destroy();
    BTRSmoke.Reset();BTRSmokeMats.Reset();
    if(BTRGlow){BTRGlow->DestroyComponent();BTRGlow=nullptr;}
    BMPTower->SetRelativeLocationAndRotation({30,0,203},FRotator::ZeroRotator);
    BTRGun->SetRelativeLocationAndRotation({52,-16,35},FRotator(0,0,-4));
    BTRRoot->SetWorldLocationAndRotation({-3800,-10600,-6},FRotator(0,76,0));
    BTRStart=BTRRoot->GetComponentLocation();
    BTRTracer->SetActorHiddenInGame(true);
    BTRFlash->SetIntensity(0);
    BTRActor->SetActorHiddenInGame(false);
    BTRActor->SetActorEnableCollision(true);
    BTRVisible=true;
}

// Cosmetic only: throttled facade chips, dust and a local scar decal-quad at a
// ram contact. Never DamageHouse / StartPhysics - the structure stays intact.
void ARangeGameMode::BTRContactFX(FVector Point,FVector Normal)
{
    if(BTRChipClock>0||BTRFx.Num()>=90)return;
    BTRChipClock=.4f;
    DustAt(Point,false,.7f);
    Cue(5,.3f);
    const FRandomStream Rand(int(Point.X*7+Point.Y*13+Point.Z)&0x7fff);
    const int Count=Profile==0?2:4;
    for(int I=0;I<Count&&BTRFx.Num()<90;I++){
        const FVector N=Normal.GetSafeNormal();
        const FVector Side=(N^FVector::UpVector).GetSafeNormal();
        const FVector P=Point+N*1.3+Side*Rand.FRandRange(-40,40)+FVector(0,0,Rand.FRandRange(-50,50));
        auto* Chip=Detail(nullptr,P,{2,Rand.FRandRange(5,13),Rand.FRandRange(3,7)},
            I%2?0x8f8a80:0x6e6a62);
        Chip->SetActorRotation(Normal.Rotation());
        BTRFx.Add(Chip);
    }
    // flat soot scar hugging the facade, pushed clear of the wall surface
    auto* Scar=Detail(nullptr,Point+Normal.GetSafeNormal()*0.6,{1.2,46,46},0x2c2a26);
    Scar->SetActorRotation(Normal.Rotation());
    BTRFx.Add(Scar);
}

void ARangeGameMode::BuildBTRSmoke()
{
    auto* Sheet=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Plume=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_Plume.M_Plume"));
    for(int I=0;I<8;I++){
        auto* P=Detail(nullptr,FVector::ZeroVector,{1,1,1},0x34352f);
        auto* M=P->GetStaticMeshComponent();
        M->SetStaticMesh(Sheet);M->SetCastShadow(false);M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        auto* Material=UMaterialInstanceDynamic::Create(Plume?Plume:BaseMaterial.Get(),M);
        M->SetMaterial(0,Material);
        BTRSmoke.Add(P);BTRSmokeMats.Add(Material);
    }
    BTRGlow=NewObject<UPointLightComponent>(BTRActor);
    BTRGlow->SetupAttachment(BTRRoot);
    BTRGlow->SetRelativeLocation({-120,0,190});
    BTRGlow->SetLightColor(FLinearColor(1,.3f,.05f));
    BTRGlow->SetAttenuationRadius(560);
    BTRGlow->SetCastShadows(false);
    BTRGlow->SetIntensity(0);
    BTRGlow->RegisterComponent();
    BTRWreckClock=0;
}

// Persistent but limited wreck fire: eight looping plumes and a faint glow,
// bounded lifetimes, no new actors after death.
void ARangeGameMode::StepBTRSmoke(float Dt)
{
    if(BTRSmoke.IsEmpty())return;
    BTRWreckClock+=Dt;
    auto* PC=GetWorld()->GetFirstPlayerController();
    const FVector Eye=PC&&PC->PlayerCameraManager?PC->PlayerCameraManager->GetCameraLocation():FVector::ZeroVector;
    const auto T=BTRRoot->GetComponentTransform();
    const double Age=BTRWreckClock;
    if(BTRGlow)BTRGlow->SetIntensity(Age<2.4?26000*(1-Age/2.4):1500*(1+.25*FMath::Sin(Age*7.3)+.15*FMath::Sin(Age*11.7)));
    for(int I=0;I<BTRSmoke.Num();I++){
        auto* P=BTRSmoke[I];
        const bool Flame=I>=5;
        const double Cycle=Flame?1.5:5.2,Life=Flame?1.05:5.2;
        const double T0=FMath::Fmod(Age+I*.61,Cycle);
        const double U=T0/Cycle;
        const FVector Local(Flame?-40.-I*8:-140+(I%3)*70,(I%3-1)*46,186+U*(Flame?120:300));
        const FVector Pos=T.TransformPosition(Local);
        P->SetActorHiddenInGame(false);
        P->SetActorLocationAndRotation(Pos,FRotationMatrix::MakeFromZ(Eye-Pos).Rotator());
        const double Size=Flame?120+U*160:200+U*430;
        P->SetActorScale3D(FVector(Size*.01,Size*.01,1));
        auto* Mat=BTRSmokeMats[I];
        Mat->SetVectorParameterValue(TEXT("State"),FLinearColor(U,Flame?FMath::Max(0.,1.-U*1.3):0.,I*.13));
        Mat->SetScalarParameterValue(TEXT("Fade"),(Flame?1-U:3.2*U*(1-U))*.8);
    }
}

// Car / tank vs the BTR in both directions. Mass imbalance favours the 14t
// vehicle: the lighter car takes the push, spin and dent; the BTR only brakes
// and yaws on hard hits, and a wreck never moves. Overlap is always resolved
// so nothing sticks; effects are cooldown-gated so they never run constantly.
void ARangeGameMode::StepBTRCar(float Dt)
{
    if(!BTRRoot||!BTRVisible)return;
    BTRCarCool=FMath::Max(0.f,BTRCarCool-Dt);
    const auto HT=BTRRoot->GetComponentTransform();
    const FVector HC=HT.TransformPosition(FVector(0,0,88));
    const FVector HF=HT.GetRotation().GetForwardVector().GetSafeNormal2D();
    const FVector HR=FVector::UpVector^HF;
    const double Signed33=BTRDead?0.:(double)BTRSpeed*(BTRForceSpeed<0?-1.:(BTRMode==1?-1.:1.));
    const FVector HV=HF*(float)Signed33;
    const bool Solid=!BTRDead;
    // BTR hull: center offset x=30, half-length=422, half-width=146
    const double BTRHalfL=422.0;
    const double BTRHalfW=146.0;
    const FVector BTRCenter=HC+HF*30.0;
    const double BroadDist=740.0;
    const double BroadDistSq=BroadDist*BroadDist;
    auto Overlap=[&](FVector Center,FVector CF,float HL,float HW,float& Depth,FVector& N)->bool{
        const FVector Gap=Center-BTRCenter;
        if(Gap.SizeSquared2D()>BroadDistSq)return false;
        // Z overlap check
        const double BTRHalfZ=88.0;
        const double CarHalfZ=(double)HW*0.5;
        const double ZDist=FMath::Abs(Center.Z-(HC.Z));
        if(ZDist>(BTRHalfZ+CarHalfZ))return false;
        const FVector RF=FVector::UpVector^CF;
        double Best=1e6;
        FVector BN=FVector::ZeroVector;
        // SAT: 4 axes, each D = sum of 4 abs dot terms with individual half extents minus projected gap
        for(int i=0;i<4;i++){
            FVector Axis;
            if(i==0)Axis=HF;
            else if(i==1)Axis=HR;
            else if(i==2)Axis=CF;
            else Axis=RF;
            // BTR projected half-extent: sum of 2 abs dot terms (halfL and halfW)
            const double BTRProj=BTRHalfL*FMath::Abs((double)(HF|Axis))+BTRHalfW*FMath::Abs((double)(HR|Axis));
            // Car projected half-extent: sum of 2 abs dot terms (halfL and halfW)
            const double CarProj=(double)HL*FMath::Abs((double)(CF|Axis))+(double)HW*FMath::Abs((double)(RF|Axis));
            // Projected gap
            const double ProjGap=FMath::Abs((double)(Gap|Axis));
            // D = sum of 4 abs dot terms minus projected gap
            const double D=BTRProj+CarProj-ProjGap;
            if(D<=0.0)return false;
            if(D<Best){
                Best=D;
                BN=((Gap|Axis)<0)?-Axis:Axis;
            }
        }
        Depth=(float)Best;
        N=BN.GetSafeNormal();
        return true;
    };

    for(auto& C:Cars){
        auto* Actor=C.Root->GetOwner();
        if(!Actor||(Actor->IsHidden()&&!(Cars.IsValidIndex(Driver25)&&&C==&Cars[Driver25])))continue;
        FVector N;
        float Depth;
        const FVector Center=C.Pos+FVector(0,0,C.Root->GetUnscaledBoxExtent().Z);
        if(!Overlap(Center,C.Dir.GetSafeNormal2D(),222.f,94.f,Depth,N)){
            continue;
        }
        // Use CarMotion.Speed for hidden player car, otherwise C.Run
        double CarSpeed;
        if(Cars.IsValidIndex(Driver25)&&&C==&Cars[Driver25]){
            CarSpeed=(double)CarMotion.Speed;
        }else{
            CarSpeed=(double)C.Run;
        }
        const FVector CV=C.Dir.GetSafeNormal2D()*(float)CarSpeed+C.Slide;
        const double Closing=(double)((HV-CV)|N);
        // Separate car only; never move BTR directly
        C.Pos+=N*(Depth+1.0f);
        // Mass-weighted impulse: BTR ~14500 kg, car 1350/2100 kg
        const double BTRMass=14500.0;
        const double CarMass=C.HalfZ>100?2100.0:1350.0;
        // Compute impulse magnitude: j = (1+e) * v_rel * m1*m2/(m1+m2)
        // Only apply if closing (closing > 0), otherwise just positional correction
        double ImpulseMag=0.0;
        if(Closing>0.0){
            const double Restitution=0.3;
            ImpulseMag=(1.0+Restitution)*Closing*(BTRMass*CarMass)/(BTRMass+CarMass);
        }
        // Apply impulse to car velocity using CV as base
        // Post-impact car world velocity = CV + N*(ImpulseMag/CarMass)
        // For separating contact only positional correction, no impulse
        const FVector NewCV=CV+N*(float)(ImpulseMag/CarMass);
        // Assign slide = NewCV (car slides in direction of new velocity)
        C.Slide=NewCV;
        // Contact lever for angular impulse
        const FVector Lever=Center-BTRCenter;
        const FVector NormalImp=N*(float)ImpulseMag;
        const double Torque=(Lever^NormalImp).Z;
        // Prevent repeated impulses until separation (no damage while closing<=0)
        // Damage threshold: Closing > 95.0 (glance 105), slow contact should push without destroying
        if(Closing>95.0&&C.Cool<=0.f&&BTRCarCool<=0.f){
            BTRCarCool=0.4f;
            BTRCarHits++;
            const FVector Point=HC+N*(float)(BTRHalfL+FMath::Abs((double)((Center-HC)|N)))*0.5;
            // Do NOT HitCar player (would lock in wreck); brake and deform only
            if(Cars.IsValidIndex(Driver25)&&&C==&Cars[Driver25]){
                // Player car: brake and deform only, no HitCar
            }else{
                if(!C.Wreck)HitCar(C.Root,N.GetSafeNormal2D(),false);
            }
            Deform(C,Point,(N*0.8+HF*(BTRDead?0.0f:(Closing>0.0?0.3f:-0.3f))).GetSafeNormal2D(),(float)FMath::Max(120.0,FMath::Abs(Closing)));
            // Angular impulse from contact lever: torque drives spin
            double SpinImp=Torque*0.0004*(C.Wreck?1.8:1.0);
            SpinImp=FMath::Clamp(SpinImp,-3.0,3.0);
            C.Spin+=SpinImp;
            C.Cool=0.75f;
            if(!BTRDead&&Solid){
                // Signed velocity response: reciprocal impulse projected onto BTR forward and signed reverse
                // Never move solid dead wreck
                const double BTRForwardDot=(double)(HF|N); // projection of impulse onto BTR forward
                const double BTRSpeedDelta=ImpulseMag*BTRForwardDot/BTRMass;
                const double SignedReverse=BTRForceSpeed<0?-1.0:(BTRMode==1?-1.0:1.0);
                BTRSpeed=FMath::Max(0.f,BTRSpeed-(float)(BTRSpeedDelta*SignedReverse));
                BTRYawKick+=((N|HR)<0?-1.0:1.0)*FMath::Clamp(FMath::Abs(ImpulseMag)*0.012,0.0,26.0);
            }
            DustAt(Point,false,0.5f);
        }
    }
}

void ARangeGameMode::UpdateBTR(float Dt)
{
    if(!BTRRoot)return;
    Dt=FMath::Clamp(Dt,0.f,.05f);
    auto* PC=GetWorld()->GetFirstPlayerController();
    const bool Active=!Protected30&&Hostiles&&Duel&&GuardClock<0&&RideClock<0&&CityClock<0&&TestDrive<0&&DemoTime<0&&TestTime<0&&DuelClock<0;
    if(BTRDead){
        // the charred wreck stays visible and solid where it died
        if(!BTRVisible){
            BTRVisible=true;
            BTRActor->SetActorHiddenInGame(false);
            BTRActor->SetActorEnableCollision(true);
        }
        BTRRoundAge=-1;BTRTracer->SetActorHiddenInGame(true);BTRFlash->SetIntensity(0);
        StepBTRSmoke(Dt);
        StepBTRCar(Dt);
        return;
    }
    if(BTRVisible!=Active){
        BTRVisible=Active;
        BTRActor->SetActorHiddenInGame(!Active);
        BTRActor->SetActorEnableCollision(Active);
        if(!Active){BTRRoundAge=-1;BTRTracer->SetActorHiddenInGame(true);BTRFlash->SetIntensity(0);}
    }
    if(!Active)return;
    BTRChipClock=FMath::Max(0,BTRChipClock-Dt);
    BTRReload-=Dt;
    BTRHitFlash=FMath::Max(0,BTRHitFlash-Dt);
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(BTRActor);
    if(PC&&PC->GetPawn())Q.AddIgnoredActor(PC->GetPawn());
    StepBTRCar(Dt);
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
    if(BTRForceYaw!=0)Want=BTRForceYaw;
    if(BTRForceSpeed!=0)Target=BTRForceSpeed;
    float Steer=FMath::Clamp(FMath::FindDeltaAngleDegrees(BTRRoot->GetComponentRotation().Yaw,Want)*(BTRMode==3?.9f:2.2f),-46.f,46.f);
    BTRSpeed=FMath::FInterpConstantTo(BTRSpeed,FMath::Abs(Target),Dt,700);
    if(FMath::Abs(BTRYawKick)>.05){
        const float Kick=float(BTRYawKick*Dt);
        BTRYawKick*=FMath::Exp(-3.2f*Dt);
        Steer+=Kick/FMath::Max(.001f,Dt);
    }
    // full-hull swept move: substep translation AND rotation, reject any
    // penetration against intact city shells and active house bodies, brake
    // and steer away on contact instead of passing through.
    const float Yaw0=BTRRoot->GetComponentRotation().Yaw;
    const float SweepYaw=Yaw0+Steer*Dt;
    const FVector Root0=BTRRoot->GetComponentLocation();
    const float Sgn=Target<0?-1.f:1.f;
    const float Move=BTRSpeed*Sgn*Dt;
    const FVector Lift(0,0,112);
    const auto Shape=FCollisionShape::MakeBox(FVector(422,146,65));
    const int Steps=FMath::Clamp(int(FMath::CeilToInt(FMath::Max(FMath::Abs(Move)/55.f,FMath::Abs(Steer*Dt)/2.5f))),1,24);
    FVector ContactN=FVector::ZeroVector,ContactP=FVector::ZeroVector;
    bool Contact=false;bool Facade33=false;
    // building-only query: ignore car actors and player tank, only Shells and HouseBodies matter
    auto BuildingQ=[&](void){
        FCollisionQueryParams BQ;
        BQ.AddIgnoredActor(BTRActor);
        if(PC&&PC->GetPawn())BQ.AddIgnoredActor(PC->GetPawn());
        for(auto& C:Cars)if(C.Root&&C.Root->GetOwner())BQ.AddIgnoredActor(C.Root->GetOwner());
        if(HullRoot)BQ.AddIgnoredActor(HullRoot->GetOwner());
        return BQ;
    };
    const auto BQ=BuildingQ();
    for(int S=0;S<Steps&&!Contact;S++){
        const float YA=Yaw0+Steer*Dt*(float(S)/Steps),YB=Yaw0+Steer*Dt*(float(S+1)/Steps);
        const FVector PA=Root0+FRotator(0,YA,0).Vector()*Move*(float(S)/Steps);
        const FVector PB=Root0+FRotator(0,YB,0).Vector()*Move*(float(S+1)/Steps);
        FHitResult H;
        const bool Blocked=GetWorld()->SweepSingleByChannel(H,PA+Lift+FRotator(0,YB,0).Vector()*30,PB+Lift+FRotator(0,YB,0).Vector()*30,FRotator(0,YB,0).Quaternion(),ECC_Visibility,Shape,BQ);
        if(Blocked){
            Contact=true;ContactN=H.ImpactNormal.GetSafeNormal();ContactP=H.ImpactPoint;Facade33=Shells.Contains(H.GetComponent())||HouseBodies.Contains(H.GetComponent());
            BTRWallHits++;
            BTRPenetration|=H.bStartPenetrating;
            break;
        }
        // rotation-in-place corner check at the new heading
        FHitResult R;
        if(Steps>1&&GetWorld()->OverlapBlockingTestByChannel(PB+Lift+FRotator(0,YB,0).Vector()*30,FRotator(0,YB,0).Quaternion(),ECC_Visibility,Shape,BQ)){
            Contact=true;ContactN=R.ImpactNormal.GetSafeNormal();ContactP=R.ImpactPoint;
            BTRWallHits++;
            BTRPenetration|=R.bStartPenetrating;
            break;
        }
        BTRRoot->SetWorldLocationAndRotation(PB,FRotator(0,YB,0));
    }
    if(Contact){
        // brake hard and bias the steering away from the surface
        BTRSpeed*=.22f;
        const FVector Dir=FRotator(0,SweepYaw,0).Vector();
        const float Side=ContactN|(-FVector::UpVector^Dir);
        const float Away=FMath::Abs(Side)<.05f?(Sgn>0?40.f:-40.f):(Side>0?40.f:-40.f);
        Want=SweepYaw+Away;
        if(Facade33&&BTRSpeed>31)BTRContactFX(ContactP,ContactN);
    }
    const FVector Next=BTRRoot->GetComponentLocation();
    const double RoadZ=RoadHeight(Next,Q);
    if(RoadZ<Next.Z-260)BTRSpeed=0;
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
    BTRGun->SetRelativeLocation({52-16.*FMath::Max(0.f,1.f-BTRRoundAge*3.f),-16,35});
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
        BTRDeathPos=BTRRoot->GetComponentLocation();
        BTRShotsAtDeath=BTRShots;
        BuildBTRSmoke();
        Status=TEXT("БТР-80 уничтожен");
    }else Status=FString::Printf(TEXT("БТР-80 повреждён · %d%%"),BTRHP);
}

void ARangeGameMode::TestBTR(float Dt)
{
    BTRTest+=Dt;
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(BTRCheck==0){
        BTRCheck=1;
        ResetBTR();StreetStart();
        BTRStart=BTRRoot->GetComponentLocation();
        BTRDist0=FVector::Dist(BTRRoot->GetComponentLocation(),HullRoot->GetComponentLocation());
    }
    // close three-quarter camera helper for the new regression phases
    auto CloseUp=[&](FVector Focus){
        if(!PC||!PC->GetPawn())return;
        const FVector F=FRotator(0,BTRRoot->GetComponentRotation().Yaw,0).Vector();
        const FVector R=FVector::UpVector^F;
        const FVector Eye=Focus-F*760+R*640+FVector(0,0,330);
        PC->GetPawn()->SetActorLocation(Eye);
        PC->SetControlRotation((Focus+FVector(0,0,110)-Eye).Rotation());
    };
    UpdateBTR(Dt);
    const double Dist=FVector::Dist(BTRRoot->GetComponentLocation(),HullRoot->GetComponentLocation());
    const auto ToAim=(HullRoot->GetComponentLocation()+FVector(0,0,110)-BMPTower->GetComponentLocation()).GetSafeNormal();
    if(BTRCheck==1&&BTRTest>2&&BTRTest-Dt<=2){
        FScreenshotRequest::RequestScreenshot(TEXT("BTRStreet.png"),true,false);
    }
    if(BTRCheck==1&&BTRTest>4){
        BTRCheck=2;
        BTRCheckMoved=FVector::Dist(BTRStart,BTRRoot->GetComponentLocation())>250&&Dist<BTRDist0-150;
        BTRCheckStand=BTRDistMin>1000;
        FScreenshotRequest::RequestScreenshot(TEXT("BTRInGame.png"),true,false);
    }
    if(BTRCheck==2&&BTRTest>11&&BTRTest<14){
        if(PC&&PC->GetPawn()){
            const FVector Fwd=FRotator(0,BTRRoot->GetComponentRotation().Yaw,0).Vector();
            const FVector Rgt=FRotator(0,BTRRoot->GetComponentRotation().Yaw+90.f,0).Vector();
            const FVector BTRLoc=BTRRoot->GetComponentLocation();
            const FVector CamPos=BTRLoc+Fwd*680+Rgt*790+FVector(0,0,350);
            const FVector LookAt=BTRLoc+FVector(0,0,110);
            PC->GetPawn()->SetActorLocation(CamPos);
            PC->SetControlRotation((LookAt-CamPos).Rotation());
        }
    }
    if(BTRCheck==2&&BTRTest>13){
        if(!BTRTestDone){
            FScreenshotRequest::RequestScreenshot(TEXT("BTRClose.png"),true,false);
            BTRCheckAim=BTRAimMax>.95;BTRTestDone=true;
        }
    }
    if(BTRCheck==2&&BTRTest>14)BTRCheck=3;
    // wall blocking: drive the full hull into an intact house facade
    if(BTRCheck==3){
        BTRCheck=4;
        int Best=-1;double BestD=1e18;
        for(int I=0;I<Houses.Num();I++){
            if(Houses[I].Active)continue;
            const double D=FVector::Dist2D(Houses[I].Bounds.GetCenter(),BTRRoot->GetComponentLocation());
            if(D<BestD){BestD=D;Best=I;}
        }
        if(Best<0){FPlatformMisc::RequestExitWithStatus(false,1);return;}
        const auto& H=Houses[Best];
        FVector Out=BTRRoot->GetComponentLocation()-H.Bounds.GetCenter();Out.Z=0;
        if(Out.SizeSquared()<1)Out=FVector::ForwardVector;
        Out=Out.GetSafeNormal();
        const FVector P=H.Bounds.GetCenter()+Out*(H.Bounds.GetSize().Size2D()*.5+900);
        FVector Place=P;Place.Z=RoadHeight(Place,FCollisionQueryParams());
        BTRRoot->SetWorldLocationAndRotation(Place,(H.Bounds.GetCenter()-Place).Rotation());
        BTRForceYaw=(H.Bounds.GetCenter()-Place).Rotation().Yaw;
        BTRForceSpeed=620;
        CloseUp(Place);
    }
    if(BTRCheck==4&&BTRTest>17){
        CloseUp(BTRRoot->GetComponentLocation());
    }
    if(BTRCheck==4&&BTRTest>18.8f&&BTRTest-Dt<=18.8f){
        FScreenshotRequest::RequestScreenshot(TEXT("BTRWall.png"),true,false);
    }
    if(BTRCheck==4&&BTRTest>19){
        BTRCheck=5;
        FCollisionQueryParams FQ;
        FQ.AddIgnoredActor(BTRActor);
        const bool Overlaps=GetWorld()->OverlapBlockingTestByChannel(
            BTRRoot->GetComponentLocation()+FVector(0,0,112)+BTRRoot->GetForwardVector()*30,BTRRoot->GetComponentQuat(),ECC_Visibility,
            FCollisionShape::MakeBox(FVector(422,146,65)),FQ);
        BTRWallOK=!BTRPenetration&&!Overlaps&&BTRWallHits>0&&!BTRFx.IsEmpty()
            &&ActiveHouses.IsEmpty()&&BTRSpeed<220;
        // Restore BTR to start, face player tank, set speed for car tests
        BTRRoot->SetWorldLocationAndRotation(BTRStart,FRotator::ZeroRotator);
        if(PC&&PC->GetPawn()){
            const FVector ToPlayer=PC->GetPawn()->GetActorLocation()-BTRStart;
            BTRForceYaw=ToPlayer.Rotation().Yaw;
        }
        BTRForceSpeed=550;
        BTRSpeed=550;
        BTRRoot->SetWorldRotation(FRotator(0,BTRForceYaw,0));
        BTRMode=0;
        // Place Cars[0] directly in contact at F*620 (half lengths 422+222=644, BTR center offset 30)
        auto& C=Cars[0];
        const FVector F=FRotator(0,BTRForceYaw,0).Vector();
        const FVector CarSpot=BTRStart+F*620;
        C.Pos=CarSpot;C.Dir=-F;C.Run=C.Speed=0;C.Wreck=false;C.Cool=0;
        C.Root->GetOwner()->SetActorHiddenInGame(false);
        C.Root->SetWorldLocation(CarSpot);
        C.CarTestStart=C.Pos;
        BTRCarHits=0;
        BTRCarCool=0;
        StepBTRCar(.016f);
        BTRCarOK= BTRCarHits==1 && C.Wreck && C.Slide.Size2D()>100 && BTRSpeed<550;
        UE_LOG(LogTemp,Warning,TEXT("BTRCarTest1: Hits=%d Wreck=%d Slide2D=%.1f BTRSpeed=%.1f"),
            BTRCarHits,C.Wreck?1:0,FVector::Dist2D(C.Pos,C.CarTestStart),BTRSpeed);
    }
    if(BTRCheck==5&&BTRTest>23.5){
        BTRCheck=6;
        const auto& C=Cars[0];
        const bool Pushed=FVector::Dist2D(C.Pos,C.CarTestStart)>100;
        BTRCarOK&=Pushed&&C.Wreck;
        FScreenshotRequest::RequestScreenshot(TEXT("BTRCar.png"),true,false);
        // reverse into the wreck: second direction at -F*590
        const FVector F=FRotator(0,BTRRoot->GetComponentRotation().Yaw,0).Vector();
        auto& W=Cars[0];
        const FVector RevSpot=BTRRoot->GetComponentLocation()-F*590;
        W.Slide=FVector::ZeroVector;W.Pos=RevSpot;W.Dir=F;W.Run=W.Speed=0;W.Wreck=false;W.Cool=0;
        W.Root->SetWorldLocation(RevSpot);
        W.CarTestStart=W.Pos;
        BTRCarHits=0;
        BTRCarCool=0;
        BTRForceSpeed=-520;BTRSpeed=520;BTRMode=1;
        StepBTRCar(.016f);
        BTRCarOK &= BTRCarHits==1 && W.Wreck && W.Slide.Size2D()>100 && BTRSpeed<520;
        UE_LOG(LogTemp,Warning,TEXT("BTRCarTest2: Hits=%d Wreck=%d Slide2D=%.1f BTRSpeed=%.1f"),
            BTRCarHits,W.Wreck?1:0,FVector::Dist2D(W.Pos,W.CarTestStart),BTRSpeed);
    }
    if(BTRCheck==6&&BTRTest>27){
        BTRCheck=7;
        const auto& C=Cars[0];
        BTRCarOK&=BTRCarHits>=1;
        BTRForceSpeed=0;BTRForceYaw=0;
        // kill it, then verify the wreck persists
        BTRHP=1;
        HitBTR(BTRRoot->GetComponentLocation()+FVector(0,0,120),FVector::ZeroVector);
    }
    if(BTRCheck==7&&BTRTest>30){
        BTRCheck=8;
        CloseUp(BTRRoot->GetComponentLocation());
        FScreenshotRequest::RequestScreenshot(TEXT("BTRWreck.png"),true,false);
    }
    if(BTRCheck==8&&BTRTest>33){
        const auto& C=Cars[0];
        const bool WreckSolid=!BTRActor->IsHidden()&&BTRActor->GetActorEnableCollision();
        const bool WreckStill=FVector::Dist(BTRDeathPos,BTRRoot->GetComponentLocation())<5;
        const bool WreckQuiet=BTRShots==BTRShotsAtDeath&&!BTRSmoke.IsEmpty();
        BTRWreckOK=WreckSolid&&WreckStill&&WreckQuiet;
        const bool ContactsPass=TestBTRContacts();
        const bool Pass=BTRCheckMoved&&BTRCheckAim&&BTRCheckStand&&BTRShots>=2&&(HullHP<100||Health<100||BTRArmorHits>0)&&BTRDead
            &&BTRWallOK&&BTRCarOK&&BTRWreckOK&&ContactsPass;
        UE_LOG(LogTemp,Display,TEXT("BTRTest %s moved=%d aim=%d stand=%d shots=%d armorHits=%d hull=%d dead=%d aimmax=%.2f wall=%d(carhits=%d) car=%d wreck=%d pen=%d"),
            Pass?TEXT("PASS"):TEXT("FAIL"),BTRCheckMoved,BTRCheckAim,BTRCheckStand,BTRShots,BTRArmorHits,HullHP,BTRDead,BTRAimMax,
            BTRWallOK,BTRCarHits,BTRCarOK,BTRWreckOK,int(BTRPenetration));
        FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
    }
}

bool ARangeGameMode::TestBTRContacts()
{
    UE_LOG(LogTemp,Display,TEXT("BTR34Contacts: starting"));
    // Save original death state so it is restored after each sub-case
    const bool OrigDead=BTRDead;
    const bool OrigVisible=BTRVisible;
    const float OrigBTRSpeed=BTRSpeed;
    const FVector OrigBTRPos=BTRRoot->GetComponentLocation();
    const FRotator OrigBRTR=BTRRoot->GetComponentRotation();
    const int OrigBTRCarHits=BTRCarHits;
    const float OrigBTRCarCool=BTRCarCool;
    const int OrigBTRShotsAtDeath=BTRShotsAtDeath;
    const int OrigBTRShots=BTRShots;
    // Ensure StepBTRCar will execute (it early-returns when !BTRVisible)
    BTRVisible=true;
    if(!BTRRoot)return false;
    int Passed=0,Failed=0;
    // BTR is alive during all sub-tests (wreck state is restored afterward)
    BTRDead=false;
    // Hide all other cars except Cars[0] to prevent interference
    TArray<AActor*> HiddenCars;
    for(int i=1;i<Cars.Num();++i){
        auto* CarActor=Cars[i].Root->GetOwner();
        if(CarActor&&!CarActor->IsHidden()){
            CarActor->SetActorHiddenInGame(true);
            HiddenCars.Add(CarActor);
        }
    }
    // Helper: place car at BTR-local offset (BTRCenter-relative), return world pos
    auto PlaceCar=[&](const FVector& LocalOffset)->FVector{
        const auto HT=BTRRoot->GetComponentTransform();
        const FVector HC=HT.TransformPosition(FVector(0,0,88));
        const FVector HF=HT.GetRotation().GetForwardVector().GetSafeNormal2D();
        const FVector HR=FVector::UpVector^HF;
        const FVector BTRCenter=HC+HF*30.0;
        return BTRCenter+HF*LocalOffset.X+HR*LocalOffset.Y;
    };
    {
        auto& C=Cars[0];
        // BTR yaw=0: HF=(1,0,0), HR=(0,1,0)
        // Side impact: car at BTR-local offset (135,352,0) - original working position
        // Car heading world -Y toward stationary BTR
        C.Slide=FVector::ZeroVector;C.Spin=0;
        BTRCarHits=0;BTRCarCool=0;BTRSpeed=0;BTRForceSpeed=0;BTRMode=0;
        BTRRoot->SetWorldLocationAndRotation(BTRStart,FRotator(0,0,0));
        C.Pos=PlaceCar(FVector(135,352,0));
        C.Dir=FVector(0,-1,0);
        C.Run=400;C.Speed=400;C.Wreck=false;C.Cool=0;C.Root->SetWorldLocation(C.Pos);
        C.Root->GetOwner()->SetActorHiddenInGame(false);
        StepBTRCar(.016f);
        // Side impact: rebound 50..150, spin must be nonzero
        const double Rebound=C.Slide.Size2D();
        bool OK=BTRCarHits==1&&Rebound>=50&&Rebound<=150&&FMath::Abs(C.Spin)>0.05;
        UE_LOG(LogTemp,Warning,TEXT("BTR34Contacts Side: hits=%d slide=%.1f spin=%.3f %s"),
            BTRCarHits,Rebound,C.Spin,OK?TEXT("PASS"):TEXT("FAIL"));
        OK?++Passed:++Failed;
    }
    {
        auto& C=Cars[0];
        // BTR yaw=0: HF=(1,0,0), HR=(0,1,0)
        // Glancing test: car at (300,240,0), heading at angle to BTR
        // Contact at Y=240 (BTRHalfW+CarHalfW), but moving at angle for glancing
        C.Slide=FVector::ZeroVector;C.Spin=0;
        BTRCarHits=0;BTRCarCool=0;BTRSpeed=0;BTRForceSpeed=0;BTRMode=0;
        BTRRoot->SetWorldLocationAndRotation(BTRStart,FRotator(0,0,0));
        C.Pos=PlaceCar(FVector(300,240,0));
        // Car moves toward BTR (negative Y) with tangential component (positive X)
        // Angle produces glancing contact
        C.Dir=FVector(0.3,-0.95,0).GetSafeNormal2D();
        C.Run=100;C.Speed=100;C.Wreck=false;C.Cool=0;C.Root->SetWorldLocation(C.Pos);
        C.Root->GetOwner()->SetActorHiddenInGame(false);
        StepBTRCar(.016f);
        // Glance should preserve tangent and produce slide 30..200
        bool OK=BTRCarHits==1&&C.Slide.Size2D()>=30&&C.Slide.Size2D()<=200;
        UE_LOG(LogTemp,Warning,TEXT("BTR34Contacts Glance: hits=%d slide=%.1f %s"),
            BTRCarHits,C.Slide.Size2D(),OK?TEXT("PASS"):TEXT("FAIL"));
        OK?++Passed:++Failed;
    }
    {
        auto& C=Cars[0];
        // BTR yaw=0: car placed in front at realistic contact distance
        // Slow closing speed (80) should push car without destroying it
        // MUST require measurable separation AND !C.Wreck AND zero damaging hits
        C.Slide=FVector::ZeroVector;C.Spin=0;
        BTRCarHits=0;BTRCarCool=0;BTRSpeed=80;BTRForceSpeed=80;BTRMode=0;
        BTRRoot->SetWorldLocationAndRotation(BTRStart,FRotator(0,0,0));
        // Place car at contact distance: BTRHalfL(422) + CarHalfL(222) = 644, minus small gap
        // PlaceCar offset is relative to BTRCenter which is at HC+HF*30
        // So car center should be at ~644 from BTRCenter, meaning offset ~614 from HC
        C.Pos=PlaceCar(FVector(614,0,0));
        C.Dir=-FVector::ForwardVector; // facing BTR
        C.Run=0;C.Speed=0;C.Wreck=false;C.Cool=0;C.Root->SetWorldLocation(C.Pos);
        C.Root->GetOwner()->SetActorHiddenInGame(false);
        const FVector InitialPos=C.Pos;
        StepBTRCar(.016f);
        const double Separation=FVector::Dist2D(C.Pos,InitialPos);
        bool OK=BTRCarHits==0&&!C.Wreck&&Separation>1.0;
        UE_LOG(LogTemp,Warning,TEXT("BTR34Contacts Slow: hits=%d wreck=%d separation=%.1f %s"),
            BTRCarHits,C.Wreck?1:0,Separation,OK?TEXT("PASS"):TEXT("FAIL"));
        OK?++Passed:++Failed;
    }
    {
        auto& C=Cars[0];
        // BTR yaw=180: HF=(-1,0,0), HR=(0,-1,0)
        // Car behind at contact distance, BTR reversing into it
        // Original position from HANDOFF.md: (-450,0,0) from BTRCenter
        C.Slide=FVector::ZeroVector;C.Spin=0;
        BTRCarHits=0;BTRCarCool=0;BTRSpeed=450;BTRForceSpeed=-450;BTRMode=1;
        BTRRoot->SetWorldLocationAndRotation(BTRStart,FRotator(0,180,0));
        C.Pos=PlaceCar(FVector(-450,0,0));
        C.Dir=FVector::ForwardVector;
        C.Run=C.Speed=0;C.Wreck=false;C.Cool=0;C.Root->SetWorldLocation(C.Pos);
        C.Root->GetOwner()->SetActorHiddenInGame(false);
        StepBTRCar(.016f);
        bool OK=BTRCarHits==1&&C.Slide.Size2D()>=50&&BTRSpeed<450;
        UE_LOG(LogTemp,Warning,TEXT("BTR34Contacts Reverse: hits=%d slide=%.1f speed=%.1f %s"),
            BTRCarHits,C.Slide.Size2D(),BTRSpeed,OK?TEXT("PASS"):TEXT("FAIL"));
        OK?++Passed:++Failed;
    }
    {
        auto& C=Cars[0];
        // BTR yaw=0: car in front at contact distance, first step triggers hit, second step checks cooldown
        // Contact at 614 from BTRCenter (BTRHalfL=422 + CarHalfL=222, minus BTRCenter offset 30)
        C.Slide=FVector::ZeroVector;C.Spin=0;
        BTRCarHits=0;BTRCarCool=0;BTRSpeed=400;BTRForceSpeed=400;BTRMode=0;
        BTRRoot->SetWorldLocationAndRotation(BTRStart,FRotator(0,0,0));
        C.Pos=PlaceCar(FVector(614,0,0));
        C.Dir=-FVector::ForwardVector;
        C.Run=C.Speed=0;C.Wreck=false;C.Cool=0;C.Root->SetWorldLocation(C.Pos);
        C.Root->GetOwner()->SetActorHiddenInGame(false);
        StepBTRCar(.016f);
        int Hits1=BTRCarHits;
        StepBTRCar(.016f);
        bool OK=Hits1==1&&BTRCarHits==1;
        UE_LOG(LogTemp,Warning,TEXT("BTR34Contacts Repeat: hits1=%d hits2=%d %s"),
            Hits1,BTRCarHits,OK?TEXT("PASS"):TEXT("FAIL"));
        OK?++Passed:++Failed;
    }
    // Restore hidden cars
    for(auto* CarActor:HiddenCars){
        if(CarActor)CarActor->SetActorHiddenInGame(false);
    }
    // Restore original death state
    BTRDead=OrigDead;
    BTRVisible=OrigVisible;
    BTRSpeed=OrigBTRSpeed;
    BTRRoot->SetWorldLocationAndRotation(OrigBTRPos,OrigBRTR);
    BTRCarHits=OrigBTRCarHits;
    BTRCarCool=OrigBTRCarCool;
    BTRShotsAtDeath=OrigBTRShotsAtDeath;
    BTRShots=OrigBTRShots;
    const bool AllPass=Failed==0;
    return AllPass;
}