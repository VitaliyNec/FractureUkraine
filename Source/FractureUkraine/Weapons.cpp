#include "RangeGameMode.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "UnrealClient.h"

void ARangeGameMode::SelectTube(bool Use)
{
    if(Tube!=Use)AimBlend=0;
    Tube=Use;MagazineTime=0;
    Carbine->GetOwner()->SetActorHiddenInGame(Use);
    Launcher->GetOwner()->SetActorHiddenInGame(!Use);
    Status=Use?TEXT("Базука  ·  автоматическая перезарядка"):TEXT("Автомат");
}

void ARangeGameMode::FireTube()
{
    if(!Tube||!OnFoot||Health<=0||Flying||TubeDelay>0||!Rockets)return;
    auto Ray=GetWorld()->GetFirstPlayerController()->GetControlRotation().Vector();
    const auto T=HullRoot->GetComponentTransform();
    const auto L=T.InverseTransformPosition(FootEye),D=T.InverseTransformVector(Ray)*800;
    if(FMath::LineBoxIntersection(FBox(FVector(-285,-174,2),FVector(285,174,150)),L,L+D,D)||
       FMath::LineBoxIntersection(FBox(FVector(-140,-110,142),FVector(140,110,223)),L,L+D,D)){
        Status=TEXT("Танк перекрывает линию огня");return;
    }
    --Rockets;Feed[1]->SetVisibility(false,true);TubeDelay=2.2f;Flying=FootRocket=true;FlightAge=0;Shots++;
    Travel=FootEye;Velocity=Ray*12000;
    Tracer->SetActorLocationAndRotation(Travel,Ray.Rotation());
    Tracer->SetActorHiddenInGame(false);Cue(2,.54f);
}

void ARangeGameMode::HurtHull(int Loss)
{
    if(!HullHP)return;
    HullHP=FMath::Max(0,HullHP-Loss);LockTime=1.3f;HitGlow=.38f;
    Status=HullHP<=75?TEXT("Повреждён привод  ·  скорость снижена"):TEXT("Попадание  ·  орудие временно заблокировано");
    if(!HullHP){Burn[1]=0;Banner->SetVisibility(false);Cue(3);Status=TEXT("Танк уничтожен  ·  E выйти   R заново");}
}

void ARangeGameMode::StepArms(float Dt)
{
    Dt=FMath::Min(.05f,Dt);
    LockTime=FMath::Max(0.f,LockTime-Dt);
    TubeDelay=FMath::Max(0.f,TubeDelay-Dt);
    if(Hostiles&&!OnFoot)EnemyDelay-=Dt;
    if(Incoming>0){
        const auto A=FMath::Lerp(LaunchTo,LaunchFrom,Incoming/.64f);
        Incoming=Hostiles?FMath::Max(0.f,Incoming-Dt):0;
        const auto B=FMath::Lerp(LaunchTo,LaunchFrom,Incoming/.64f);
        FHitResult H;FCollisionQueryParams Q;
        Q.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
        bool Solid=Hostiles&&GetWorld()->LineTraceSingleByChannel(H,A,B,ECC_Visibility,Q);
        FVector Contact;EModule Zone;
        bool Hit=Hostiles&&TraceArmor(A,Solid?H.ImpactPoint:B,Contact,Zone);
        if(Hit||Solid){
            if(Hit)ApplyStrike(16,Zone,Contact);
            Blast=Hit?Contact:H.ImpactPoint;BurstAxis=(A-B).GetSafeNormal();BlastAge=0;SoftKind=0;
            Incoming=0;Cue(3,.65f);
        }
        Missile->SetActorLocationAndRotation(B,(B-A).Rotation());
        Missile->SetActorHiddenInGame(Incoming<=0);
    }
    if(ArmsTime<0)return;
    float Prev=ArmsTime;ArmsTime+=Dt;
    auto At=[&](float S){return Prev<S&&ArmsTime>=S;};
    if(At(6.4f)){ToggleFoot();SelectTube(true);}
    if(At(7))FScreenshotRequest::RequestScreenshot(TEXT("Launcher17.png"),true,false);
    if(At(7.3f)){FireTube();FireTube();}
    if(At(9.7f)){SelectTube(false);ToggleFoot();}
    if(ArmsTime>10){
        bool OK=!OnFoot&&!Tube&&Rockets==3&&TubeDelay==0&&HullHP==84&&Effects.Num()>=10&&Effects[8]&&Effects[9];
        UE_LOG(LogTemp,Display,TEXT("ArmsTest %s HP=%d rockets=%d aboard=%d"),OK?TEXT("PASS"):TEXT("FAIL"),HullHP,Rockets,!OnFoot);
        FPlatformMisc::RequestExitWithStatus(false,OK?0:1);
    }
}
