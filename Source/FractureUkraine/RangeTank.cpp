#include "RangeGameMode.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

AStaticMeshActor* ARangeGameMode::Detail(USceneComponent* Base,FVector Offset,FVector Size,uint32 Color,bool Round)
{
    auto* A=Box(Offset,Size);
    auto* M=A->GetStaticMeshComponent();
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if(Round)M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
    M->SetMaterial(0,Paint(Color));
    if(Base){
        A->AttachToComponent(Base,FAttachmentTransformRules::KeepWorldTransform);
        A->SetActorRelativeLocation(Offset);
        A->SetActorRelativeRotation(FRotator::ZeroRotator);
    }
    return A;
}

void ARangeGameMode::BuildTank()
{
    const FVector Base(-1260,620,-4);
    const FRotator Heading(0,-25,0);
    constexpr uint32 Green=0x59664b,Olive=0x78835c,Dark=0x282d27;
    auto Hull=[&](FVector Offset,FVector Size,uint32 Color,bool Round=false){
        auto* A=Detail(nullptr,Base+Heading.RotateVector(Offset),Size,Color,Round);
        A->SetActorRotation(Heading);
        return A;
    };
    Hull({0,0,102},{484,286,72},Green);
    Hull({0,0,140},{445,295,16},Olive);
    for(int S:{-1,1}){
        Hull({0,S*138.,53},{474,64,104},Dark);
        for(int I=-3;I<=3;I++){
            auto* Wheel=Hull({I*65.,S*138.,44},{75,75,69},Green,true);
            Wheel->SetActorRotation(FRotator(0,-25,90));
        }
        for(int I=-2;I<=2;I++)Hull({I*94.,S*168.,96},{90,12,51},Green);
        Hull({0,S*134.,123},{512,89,9},Olive);
    }
    for(int I=0;I<6;I++)Hull({-211.+I*12,0,151},{6,162,6},Dark);
    for(int I=0;I<2;I++){
        auto* Pivot=GetWorld()->SpawnActor<AActor>();
        auto* Root=NewObject<USceneComponent>(Pivot);
        Pivot->SetRootComponent(Root);Root->RegisterComponent();
        if(I==0)Turret=Root;else Barrel=Root;
        Root->SetWorldLocation(Base+FVector(0,0,184));
    }
    Detail(Turret,{0,0,0},{272,237,74},Green);
    Detail(Turret,{0,0,38},{221,213,12},Olive);
    Detail(Turret,{-30,-50,52},{85,85,16},Green,true);
    Detail(Turret,{28,55,53},{32,48,23},Dark);
    Detail(Turret,{-140,0,0},{42,212,55},Olive);
    Detail(Turret,{-90,83,108},{2,2,133},Dark);
    Detail(Barrel,{110,0,0},{72,61,54},Olive);
    Detail(Barrel,{237,0,0},{251,21,21},Green);
    Detail(Barrel,{165,0,0},{76,34,34},Dark);
    Detail(Barrel,{360,0,0},{27,28,28},Dark);
    Tracer=Detail(nullptr,FVector::ZeroVector,{85,12,12},0xffbc3c);
    Tracer->SetActorHiddenInGame(true);
    Flash=NewObject<UPointLightComponent>(Tracer);
    Flash->SetMobility(EComponentMobility::Movable);
    Flash->SetLightColor(FLinearColor(1,.42f,.09f));
    Flash->SetAttenuationRadius(650);
    Flash->SetIntensity(0);Flash->RegisterComponent();
    auto* Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    for(int I=0;I<17;I++){
        auto* A=Detail(nullptr,FVector::ZeroVector,{10,10,10},I%2?0x9a9182:0xb4a998);
        A->GetStaticMeshComponent()->SetStaticMesh(Sphere);
        A->GetStaticMeshComponent()->SetCastShadow(false);
        A->SetActorHiddenInGame(true);
        Dust.Add(A);
    }
    AimAt({-420,0,315});
}

void ARangeGameMode::AimAt(FVector Target)
{
    const FVector D=Target-Turret->GetComponentLocation();
    const FRotator Rot=D.Rotation();
    Turret->SetWorldRotation(FRotator(0,Rot.Yaw,0));
    Barrel->SetWorldRotation(Rot);
    Muzzle=Turret->GetComponentLocation()+D.GetSafeNormal()*FMath::Min(375.,D.Size()*.9);
}

void ARangeGameMode::Fire(FVector Target)
{
    if(Flying||Cooldown>0)return;
    AimAt(Target);
    Travel=Muzzle; Velocity=(Target-Muzzle).GetSafeNormal()*3100;
    Flying=true; FlightAge=0; Cooldown=.88f;Shots++;
    Tracer->SetActorLocationAndRotation(Travel,Velocity.Rotation());
    Tracer->SetActorHiddenInGame(false);
    Status=FString::Printf(TEXT("Выстрел %d"),Shots);
}

void ARangeGameMode::AdvanceShot(float Delta)
{
    Cooldown=FMath::Max(0.f,Cooldown-Delta);
    Barrel->SetWorldLocation(Turret->GetComponentLocation()-Barrel->GetForwardVector()*FMath::Max(0.f,Cooldown-.65f)*100);
    BlastAge+=Delta;
    if(Flying){
        FlightAge+=Delta;
        FHitResult H;
        FCollisionQueryParams Params;
        Params.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
        const FVector End=Travel+Velocity*Delta;
        if(GetWorld()->LineTraceSingleByChannel(H,Travel,End,ECC_Visibility,Params)){
            Blast=H.ImpactPoint;BlastAge=0;
            Impact(H.GetComponent(),Blast,Velocity.GetSafeNormal());
            Flying=false;
        }else if(FlightAge>1.5f){Flying=false;Status=TEXT("Промах");}
        Travel=End;
        Tracer->SetActorLocation(End);
        Tracer->SetActorHiddenInGame(!Flying);
    }
    Flash->SetWorldLocation(Flying?Travel:Blast+FVector(0,0,60));
    Flash->SetIntensity(Flying?12000.f:180000.f*FMath::Max(0.f,1-BlastAge*6));
    for(int I=0;I<Dust.Num();I++){
        auto* A=Dust[I];
        const float T=BlastAge*(1+I*.035f);
        A->SetActorHiddenInGame(T>=1);
        if(T>=1)continue;
        A->SetActorLocation(Blast+FVector(FMath::Cos(I*2.4f)*170*T,FMath::Sin(I*2.4f)*170*T,T*(80+I*9)));
        A->SetActorScale3D(FVector(.05f+.68f*FMath::Sin(PI*T)));
    }
}
