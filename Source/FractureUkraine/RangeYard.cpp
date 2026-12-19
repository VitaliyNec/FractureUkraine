#include "RangeGameMode.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

UMaterialInstanceDynamic* ARangeGameMode::Paint(uint32 RGB)
{
    if(auto* Existing=Palette.Find(RGB)) return Existing->Get();
    auto* Mat=UMaterialInstanceDynamic::Create(BaseMaterial,this);
    Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(RGB>>16,(RGB>>8)&255,RGB&255)));
    Palette.Add(RGB,Mat);
    return Mat;
}

void ARangeGameMode::BuildYard()
{
    auto* W=GetWorld();
    if(auto* Sky=LoadClass<AActor>(nullptr,TEXT("/Engine/EngineSky/BP_Sky_Sphere.BP_Sky_Sphere_C")))
        W->SpawnActor<AActor>(Sky,FVector::ZeroVector,FRotator::ZeroRotator);
    auto* Sun=W->SpawnActor<ADirectionalLight>(FVector(0,0,4000),FRotator(-33,78,0))->GetLightComponent();
    Sun->SetMobility(EComponentMobility::Movable);
    CastChecked<UDirectionalLightComponent>(Sun)->SetForwardShadingPriority(1);
    Sun->SetIntensity(5.5f);
    Sun->SetLightColor(FLinearColor(1,.84f,.68f));
    auto* Fill=W->SpawnActor<ADirectionalLight>(FVector(0,0,3500),FRotator(-32,-48,0))->GetLightComponent();
    Fill->SetMobility(EComponentMobility::Movable);
    CastChecked<UDirectionalLightComponent>(Fill)->SetAtmosphereSunLight(false);
    Fill->SetCastShadows(false);
    Fill->SetIntensity(1.5f);
    Fill->SetLightColor(FLinearColor(.72f,.84f,1));
    auto* Ambient=W->SpawnActor<ASkyLight>()->GetLightComponent();
    Ambient->SetMobility(EComponentMobility::Movable);
    Ambient->SetLowerHemisphereColor(FLinearColor(.17f,.19f,.23f));
    Ambient->SetIntensity(1.1f);
    Ambient->RecaptureSky();
    auto* Fog=W->SpawnActor<AExponentialHeightFog>()->GetComponent();
    Fog->SetFogDensity(.035f);
    Fog->SetFogHeightFalloff(.12f);
    Fog->SetStartDistance(2500);
    Fog->SetFogInscatteringColor(FLinearColor(.53f,.65f,.74f));

    // Batch static scenery by material. Keep decorations out of the damage trace.
    auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Scenery=W->SpawnActor<AActor>();
    TMap<uint32,UInstancedStaticMeshComponent*> Groups;
    auto Add=[&](uint32 Color,FVector P,FVector Size,bool Round=false){
        auto& Group=Groups.FindOrAdd(Color|(Round?0x1000000:0));
        if(!Group){
            Group=NewObject<UInstancedStaticMeshComponent>(Scenery);
            Group->SetStaticMesh(Round?Cylinder:Cube.Get());
            Group->SetMaterial(0,Paint(Color));
            Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Group->RegisterComponent();
        }
        Group->AddInstance(FTransform(FQuat::Identity,P,Size/100.),true);
    };
    constexpr uint32 Yellow=0xffb22e, Dark=0x283039, White=0xd6d7ca;
    for(int S : {-1,1}){
        Add(Yellow,{S*810.,0,1},{10,1440,1});
        Add(Yellow,{0,S*720.,1},{1620,10,1});
        for(int i=-6;i<=6;++i){
            Add(White,{S*760.,i*100.,1},{i%5==0?70.:34.,5,1});
            Add(White,{i*100.,S*670.,1},{5,i%5==0?70.:34.,1});
        }
        if(S>0) for(int i=-4;i<=4;++i){
            Add(0x565b5b,{i*190.,0,.3},{1.5,1599,.4});
            Add(0x565b5b,{0,i*190.,.3},{1799,1.5,.4});
        }
        for(int i=-12;i<=12;i++){
            Add(White,{i*420.,S*1600.,-4},{180,14,1});
            Add(White,{S*1950.,i*420.,-4},{14,180,1});
        }
    }
    // Perimeter barriers, cargo containers and floodlights.
    for(int S : {-1,1})for(int i=-4;i<=4;i++){
        const double X=i*490.,Y=S*1100.;
        Add(0x949994,{X,Y,39},{445,75,88});
        Add(Dark,{X,Y,89},{445,38,14});
        for(int j=-3;j<=3;j++) Add(Yellow,{X+j*62.,Y,89},{31,40,15});
    }
    auto Container=[&](FVector P,uint32 Color){
        Add(Color,P,{590,243,246});
        for(int s : {-1,1}){
            for(int i=-13;i<=13;i++)Add(Color,P+FVector(i*21,s*123,0),{8,6,226});
            for(int z : {-117,117})Add(Dark,P+FVector(0,s*123,z),{600,9,12});
            for(int y : {-104,-24,24,104})Add(White,P+FVector(s*299,y,0),{5,4,220});
        }
    };
    for(int S : {-1,1})for(int i=-3;i<=3;i++){
        const FVector P(i*625.,S*2200.,120);
        Container(P,i%2?0x37566a:0x9d4531);
        if(i%3)Container(P+FVector(0,0,250),i%2?0x416b6d:0xb8aa89);
    }
    for(int X : {-2400,1900,3900})for(int Y : {-2000,2000}){
        const FVector P(X,Y,0);
        Add(Dark,P+FVector(0,0,710),{23,23,1420},true);
        Add(Dark,P+FVector(0,0,1410),{34,290,84});
        for(int i=-2;i<=2;i++)Add(White,P+FVector(-19,54*i,1410),{8,48,65});
    }
    // Storage silos and connecting pipe racks on the far side of the yard.
    for(int i=-4;i<=4;i++){
        const double X=i*580., H=1250.+(i%3)*85;
        Add(0xa8b0af,{X,4800,H*.5},{530,530,H},true);
        for(int ring=1;ring<=5;ring++)
            Add(0x465157,{X,4800,H*ring/5.},{540,540,18},true);
        Add(0x616669,{X,4800,H+40},{155,155,80},true);
        Add(Dark,{X,4350,310},{33,33,620});
        Add(Dark,{X,4350,620},{45,240,25});
    }
    for(int r=0;r<3;r++)Add(r==0?0xb36546:0x747c7e,{0,4280.+r*70,660},{5500,56,56});
    FRandomStream Rng(23);
    for(int S : {-1,1})for(int i=-7;i<=7;i++){
        const double X=S*Rng.FRandRange(5300,7100),Y=i*1700.,H=Rng.FRandRange(640,1540);
        Add(i%2?0x606e77:0x928679,{X,Y,H/2},{1760,1650,H});
        Add(Dark,{X,Y,H},{1820,1690,50});
        for(int j=-5;j<=5;j++)
            Add(0x384856,{X-S*885,Y+135*j,H-220},{15,115,185});
        for(int j=-2;j<=2;j++){
            Add(0x535e62,{X-S*891,Y+320*j,H*.5},{28,20,H});
            Add(Dark,{X-S*899,Y+320*j,194},{22,264,388});
            for(int k=0;k<8;k++)
                Add(0x566064,{X-S*913,Y+320*j,29.+k*45},{10,238,41});
        }
        Add(0x525c61,{X,Y,H+80},{620,390,160});
        if(i%3==0){
            for(int n=0;n<9;n++)
                Add(n%2?0x994835:0xc6c3b3,{X,Y,185.+n*370},{230,230,370},true);
            Add(Dark,{X,Y,3325},{260,260,48},true);
        }
    }
}
