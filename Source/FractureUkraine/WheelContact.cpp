#include "RangeGameMode.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARangeGameMode::CheckWalk29()
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto Key=[&](FKey K,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,Press?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));
    };
    ++WalkFrame29;
    const int Frame=WalkFrame29;
    if(Frame==3||Frame==4)Key(EKeys::E,Frame==3);
    if(Frame==9){
        WalkOrigin29=FootEye;
        WalkOK29=OnFoot&&Health>0;
        Key(EKeys::W,true);
    }
    if(Frame==80){
        Key(EKeys::W,false);
        const double Walked=FVector::Dist2D(WalkOrigin29,FootEye);
        WalkOK29&=OnFoot&&Walked>120;
        UE_LOG(LogTemp,Display,TEXT("WalkProbe travelled=%.1f hp=%d"),Walked,Health);
    }
    if(Frame==90||Frame==91)Key(EKeys::F2,Frame==90);
    if(Frame==100||Frame==101)Key(EKeys::F2,Frame==100);
    if(Frame==110){WalkOK29&=!Options&&OnFoot;Key(EKeys::S,true);}
    if(Frame==165){Key(EKeys::S,false);WalkOK29&=FVector::Dist2D(WalkOrigin29,FootEye)<158;}
    if(Frame==195)Health=0;
    if(Frame==199)FScreenshotRequest::RequestScreenshot(TEXT("Respawn29.png"),true,false);
    if(Frame==206||Frame==207)Key(EKeys::R,Frame==206);
    if(Frame==240){
        WalkOK29&=!OnFoot&&Health==100&&Following;
        UE_LOG(LogTemp,Display,TEXT("WalkTest %s hp=%d foot=%d"),WalkOK29?TEXT("PASS"):TEXT("FAIL"),Health,int(OnFoot));
        FPlatformMisc::RequestExitWithStatus(false,WalkOK29?0:1);
    }
}

#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"

namespace {
FVector Hub29(int Index){
    return FVector(Index<2?142.:-142.,Index%2?85.5:-85.5,36.);
}
bool Loose29(const UPrimitiveComponent* Mesh){
    return Mesh->ComponentHasTag(TEXT("Rubble"))&&(!Mesh->IsSimulatingPhysics()||
        (Mesh->GetPhysicsLinearVelocity().SizeSquared()<8464.&&Mesh->GetPhysicsAngularVelocityInRadians().SizeSquared()<2.25));
}
}

void ARangeGameMode::SampleWheels29(FStreetCar& C,FVector P,FVector D,const FCollisionQueryParams& Q)
{
    FCollisionObjectQueryParams Types;
    Types.AddObjectTypesToQuery(ECC_WorldDynamic);
    Types.AddObjectTypesToQuery(ECC_WorldStatic);
    Types.AddObjectTypesToQuery(ECC_PhysicsBody);
    TArray<FHitResult> Hits;
    const FVector R=FVector::UpVector^D;
    for(int I=0;I<4;++I){
        const FVector Hub=Hub29(I);
        const FVector Spot=P+D*Hub.X+R*Hub.Y;
        double FloorZ29=PavementZ(Spot);
        Hits.Reset();
        GetWorld()->SweepMultiByObjectType(Hits,Spot+FVector(0,0,106),Spot-FVector(0,0,82),
            FQuat::Identity,Types,FCollisionShape::MakeSphere(30.f),Q);
        for(const auto& H:Hits){
            auto* Mesh=H.GetComponent();
            if(!Mesh||H.bStartPenetrating||H.Normal.Z<.26)continue;
            if(!Mesh->ComponentHasTag(TEXT("RoadBed"))&&!Loose29(Mesh))continue;
            const double Z=H.Location.Z-30.;
            if(Z<=P.Z+34.&&Z>FloorZ29)FloorZ29=Z;
        }
        C.Surface29[I]=FloorZ29;
    }
}

void ARangeGameMode::PoseWheels29(FStreetCar& C,bool Active,double Steering)
{
    if(!C.Shell)return;
    Active=Active&&!C.Missing&&!C.Wreck&&!C.Broken&&!C.Crush&&C.BurnTime<0&&!C.Low26;
    if(Active&&!C.Tire29[0]){
        // Split the two original sections once. The intact buffers remain available to Reskin.
        if(C.TireSection29<0||C.RimSection29<0)return;
        auto* Rubber=C.Shell->GetProcMeshSection(C.TireSection29);
        auto* Alloy=C.Shell->GetProcMeshSection(C.RimSection29);
        if(!Rubber||!Alloy)return;
        FProcMeshSection Parts[4][2];
        for(int J=0;J<2;J++){
            const auto& Source=J?*Alloy:*Rubber;
            for(auto Id:Source.ProcIndexBuffer){
                auto Vertex=Source.ProcVertexBuffer[Id];
                const int I=(Vertex.Position.X<0?2:0)+(Vertex.Position.Y>0?1:0);
                Vertex.Position-=Hub29(I);
                auto& Part=Parts[I][J];
                Part.SectionLocalBox+=Vertex.Position;
                Part.ProcIndexBuffer.Add(Part.ProcVertexBuffer.Add(Vertex));
            }
        }
        for(int I=0;I<4;I++){
            auto* Wheel=NewObject<UProceduralMeshComponent>(C.Root->GetOwner());
            Wheel->SetupAttachment(C.Root);
            Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Wheel->SetGenerateOverlapEvents(false);
            Wheel->SetCanEverAffectNavigation(false);
            Wheel->SetCastShadow(false);
            for(int J=0;J<2;++J){
                Wheel->SetProcMeshSection(J,Parts[I][J]);
                Wheel->SetMaterial(J,C.Finish[J?C.RimSection29:C.TireSection29]);
            }
            Wheel->RegisterComponent();
            C.Tire29[I]=Wheel;
        }
    }
    if(C.Animated29!=Active){
        C.Animated29=Active;
        C.Shell->SetMeshSectionVisible(C.TireSection29,!Active);
        C.Shell->SetMeshSectionVisible(C.RimSection29,!Active);
        for(auto* Wheel:C.Tire29)Wheel->SetVisibility(Active);
    }
    if(!Active)return;
    for(int I=0;I<4;I++){
        FVector Local=Hub29(I);
        const double Bend=FMath::Tan(Steering);
        const double Angle=I<2?FMath::Atan2(Bend,1.-Local.Y*Bend/284.):0.;
        const double Stroke=C.Surface29[I]-C.Ride.Z-Local.X*C.Ride.Pitch+Local.Y*C.Ride.Roll;
        Local.Z+=FMath::Clamp(Stroke,-18.,19.)-C.HalfZ;
        const FQuat Rotation=FQuat(FVector::UpVector,Angle)*FQuat(FVector::RightVector,C.Roll29[I]);
        C.Tire29[I]->SetRelativeLocationAndRotation(Local,Rotation);
    }
}

void ARangeGameMode::CheckWheels29()
{
    ++WheelFrame29;
    // Runtime-only fixture above the map, using the same component tags as the city.
    const FVector Origin(-2350,-6300,2200);
    if(WheelFrame29==1){
        for(int I=0;I<Cars.Num();++I)if(Cars[I].HalfZ==81&&!Cars[I].Span){Driver25=I;break;}
        if(Driver25<0){FPlatformMisc::RequestExitWithStatus(false,1);return;}
        auto& Vehicle=Cars[Driver25];
        Vehicle.Dir=FVector::ForwardVector;Vehicle.Pos=Origin;Vehicle.Run=Vehicle.Speed=0;
        Vehicle.Root->GetOwner()->SetActorHiddenInGame(false);
        Vehicle.Ride={};Vehicle.Ride.Ready=true;Vehicle.Ride.Z=Origin.Z;
        for(double& Z:Vehicle.Surface29)Z=Origin.Z;
        CarMotion={};CarMotion.Speed=270;
        auto Slab=[&](FVector Offset,FVector Size,FName Tag){
            auto* M=Box(Origin+Offset,Size)->GetStaticMeshComponent();
            M->ComponentTags.AddUnique(Tag);
        };
        Slab({800,0,-30},{4200,1800,60},TEXT("RoadBed"));
        Slab({360,-85,7},{96,102,14},TEXT("RoadBed"));
        Slab({890,85,12},{110,105,24},TEXT("Rubble"));
        Slab({1650,0,90},{50,1100,180},TEXT("Rubble"));
        WalkOrigin29=FVector::ZeroVector;WalkOK29=true;
    }
    auto& C=Cars[Driver25];
    const int N=WheelFrame29;
    if(N<292)WheelStep25(1./60,CarMotion.Speed<285?.06:0,0,false);
    if(N==292)WheelStep25(1./60,0,.85,false);
    Drive25(0);
    const double DX=C.Pos.X-Origin.X;
    WalkOrigin29.X=FMath::Max(WalkOrigin29.X,C.Surface29[0]-C.Surface29[1]);
    WalkOrigin29.Y=FMath::Max(WalkOrigin29.Y,C.Surface29[1]-C.Surface29[0]);
    WalkOrigin29.Z=FMath::Max(WalkOrigin29.Z,C.Ride.Z-Origin.Z);
    if(N==46||N==162||N==293){
        auto* PC29=GetWorld()->GetFirstPlayerController();
        const FVector Eye29=C.Pos+FVector(380,-560,165);
        PC29->GetPawn()->SetActorLocation(Eye29);
        PC29->SetControlRotation((C.Pos+FVector(0,0,68)-Eye29).Rotation());
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("WheelProbe%d.png"),N),true,false);
    }
    if(N==46||N==162){
        UE_LOG(LogTemp,Display,TEXT("WheelProbe frame=%d distance=%.1f heights=%.1f %.1f %.1f %.1f"),N,DX,C.Surface29[0],C.Surface29[1],C.Surface29[2],C.Surface29[3]);
        WalkOK29&=C.Animated29&&FMath::Abs(C.Roll29[2])>.01;
    }
    if(N==295){
        const bool Turned=C.Animated29&&C.Tire29[0]->GetRelativeRotation().Yaw>1&&FMath::Abs(C.Tire29[3]->GetRelativeRotation().Yaw)<.1;
        WalkOK29&=Turned&&WalkOrigin29.X>11&&WalkOrigin29.Y>21&&WalkOrigin29.Z>1&&DX>1170&&DX<1450;
        UE_LOG(LogTemp,Display,TEXT("WheelTest %s travel=%.1f kerb=%.1f rubble=%.1f lift=%.1f steer=%d"),WalkOK29?TEXT("PASS"):TEXT("FAIL"),DX,WalkOrigin29.X,WalkOrigin29.Y,WalkOrigin29.Z,int(Turned));
        FPlatformMisc::RequestExitWithStatus(false,WalkOK29?0:1);
    }
}

