#include "RangeGameMode.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryReader.h"
#include "UnrealClient.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void ARangeGameMode::InitStreet()
{
    LoadSceneMesh(TEXT("Gardens"));
    TArray<uint8> RoadBytes;
    if(!FFileHelper::LoadFileToArray(RoadBytes,*(FPaths::ProjectContentDir()/TEXT("City/Roads.bin"))))return;
    FMemoryReader Edges(RoadBytes);
    while(Edges.Tell()+28<=Edges.TotalSize()){
        float E[7];for(float& X:E)Edges<<X;
        int A=int(E[0]),B=int(E[1]);
        if(A<0||B<0||FMath::Max(A,B)>100000)return;
        if(Streets.Num()<=FMath::Max(A,B))Streets.SetNum(1+FMath::Max(A,B));
        Streets[A].P={100.*E[2],100.*E[3],-5};
        Streets[B].P={100.*E[4],100.*E[5],-5};
        Streets[A].Links.Add(B,E[6]*100);Streets[B].Links.Add(A,E[6]*100);
    }
    TArray<uint8> Data;
    if(!FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectContentDir()/TEXT("City/Traffic.bin"))))return;
    FMemoryReader R(Data);
    while(R.Tell()+32<=R.TotalSize()){
        float P[8];for(float& X:P)R<<X;
        auto& C=Cars.AddDefaulted_GetRef();
        C.Start=FVector(P[0]*100,P[1]*100,-5);
        C.Forward=FRotator(0,P[2],0).Vector();
        C.From=C.A=int(P[3]);C.To=C.B=int(P[4]);
        C.Pos=C.Start;C.Dir=C.Forward;C.Width=C.Radius=P[6]*100;
        C.Run=C.Speed=P[5]*100;C.Span=C.Speed;
        C.HalfZ=P[7]==1?114.:P[7]==2?76.:P[7]==4?81.:73.;
        auto* Actor=GetWorld()->SpawnActor<AActor>();
        auto* BoxMesh=NewObject<UBoxComponent>(Actor);
        C.Root=BoxMesh;Actor->SetRootComponent(BoxMesh);
        BoxMesh->SetMobility(EComponentMobility::Movable);
        BoxMesh->InitBoxExtent({225,96,C.HalfZ});
        BoxMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        BoxMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
        BoxMesh->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        BoxMesh->RegisterComponent();
        auto* Offset=NewObject<USceneComponent>(Actor);
        Offset->SetupAttachment(BoxMesh);Offset->SetRelativeLocation({0,0,-BoxMesh->GetUnscaledBoxExtent().Z});
        Offset->RegisterComponent();
        const int Model26=P[7]==1&&Cars.Num()%2!=0?5:int(P[7]);
        LoadSceneMesh(*FString::Printf(TEXT("Auto26_%d"),Model26),Offset);
        C.Shell=Actor->FindComponentByClass<UProceduralMeshComponent>();
        if(C.Shell)for(int J=0;J<C.Shell->GetNumMaterials();J++)C.Finish.Add(C.Shell->GetMaterial(J));
        C.TireSection29=C.Finish.IndexOfByKey(Paint(0x272929));
        C.RimSection29=C.Finish.IndexOfByKey(Paint(0x8c9294));
        LoadSceneMesh(*FString::Printf(TEXT("AutoFar26_%d"),Model26),Offset);
        C.Distant26=Cast<UProceduralMeshComponent>(Offset->GetAttachChildren().Last());
        if(C.Distant26==C.Shell)C.Distant26=nullptr;
        if(C.Distant26)C.Distant26->SetVisibility(false);
        Actor->SetActorHiddenInGame(true);
    }
}

void ARangeGameMode::RestoreTraffic()
{
    for(auto& Part:CarParts)if(Part.IsValid())Part->Destroy();
    Switch30(-1);CarParts.Reset();Driver25=-1;CarMotion={};
    for(auto& C:Cars){
        PoseWheels29(C,false,0);
        C.Ride={};C.Steer29=C.LastSpeed29=C.SampleDelay29=0;
        for(double& Angle:C.Roll29)Angle=0;
        if(C.Broken)FoldCar(C,0,FVector::ZeroVector);
        C.Pos=C.Start;C.Dir=C.Forward;C.From=C.A;C.To=C.B;C.Width=C.Radius;
        C.Speed=C.Span;C.Run=C.Speed;C.Phase=C.Bypass=C.Delay=C.Spin=C.Cool=0;C.Turns=0;
        C.Shove=C.Shifted=C.ScrapeWait=0;
        C.Slide=FVector::ZeroVector;
        if(C.BurnTime>=0&&C.Shell){
            for(int J=0;J<C.Finish.Num();J++)C.Shell->SetMaterial(J,C.Finish[J]);
            C.Shell->SetRelativeRotation(FRotator::ZeroRotator);
            for(auto* Plane:C.Smoke)Plane->DestroyComponent();
            C.Smoke.Reset();C.SmokeMats.Reset();
            if(C.Glow)C.Glow->DestroyComponent();
            C.Glow=nullptr;
        }
        C.Wreck=false;C.BurnTime=-1;
    }
}
void ARangeGameMode::CarFire(FStreetCar& C,float Dt,FVector Eye)
{
    if(C.BurnTime<0||!C.Glow||C.BurnTime>42)return;
    C.BurnTime+=Dt;
    const double Age=C.BurnTime;
    const auto Base=C.Root->GetComponentLocation();
    const auto Front=C.Root->GetForwardVector();
    const bool Seen=!C.Root->GetOwner()->IsHidden()&&Age<42;
    auto* L=C.Glow;
    L->SetIntensity(Seen&&Age<28?(Age<.36?660000*(1.-Age/.36):90000*(1.+.21*FMath::Sin(Age*24)+.18*FMath::Sin(Age*39))*FMath::Min(1.,28.-Age)):0.);
    C.Shell->SetRelativeRotation(FRotator(10*FMath::Exp(-Age*4)*FMath::Sin(13*Age),0,3.1*FMath::Min(Age*2,1.)));
    for(int I=0;I<C.Smoke.Num();I++){
        auto* Plane=C.Smoke[I];
        const bool Flashing=I<5,Flame=I>=5&&I<11;
        double Duration=Flashing?1.05:Flame?28.:42.;
        const double Cycle=Flashing?1.05:Flame?.96:4.28;
        double T=Flashing?Age:FMath::Fmod(Age+I*.563,Cycle);
        const double Life=T/Cycle;
        const double Height=Flashing?T*160:Flame?T*154:T*234;
        bool Active=Seen&&Age<Duration&&T<=Age+.07;
        Plane->SetVisibility(Active);
        if(!Active)continue;
        auto Pos=Base+Front*(Flashing?42:I%3==0?-36:105)+FVector(FMath::Cos(I*2.4)*58+T*T*17,FMath::Sin(I*2.4)*52,34+Height);
        double Size=Flashing?185+395*FMath::Sqrt(Life):Flame?155+Life*107:168+Life*418;
        Plane->SetWorldLocationAndRotation(Pos,FRotationMatrix::MakeFromZ(Eye-Pos).Rotator());
        Plane->SetWorldScale3D(FVector(Size*.01,Size*.01,1));
        auto* Material=C.SmokeMats[I];
        double Heat=Flashing?FMath::Max(0.,1.-Life*1.45):Flame?.96-Life*.39:0.;
        Material->SetVectorParameterValue(TEXT("State"),FLinearColor(T,Heat,I*.121));
        Material->SetScalarParameterValue(TEXT("Fade"),(Flashing?1-Life:3.7*Life*(1-Life))*FMath::Min(1.,Duration-Age));
    }
}
bool ARangeGameMode::HitCar(UPrimitiveComponent* Component,FVector Push,bool ShellHit)
{
    for(auto& C:Cars)if(C.Root==Component){
        if(!C.Wreck){
            C.Wreck=true;Cue(5,.65);
            C.Run=0;
            if(ShellHit){C.Slide=Push.GetSafeNormal2D()*280;C.Spin=64;}
            if(ShellHit)Deform(C,C.Pos-Push.GetSafeNormal2D()*160,Push,1600);
            DustAt(C.Root->GetComponentLocation(),false,ShellHit?.8f:.28f);
        }
        if(ShellHit&&C.BurnTime<0&&C.Shell){
            if(!C.Broken)Deform(C,C.Pos-Push.GetSafeNormal2D()*160,Push,1600);
            C.BurnTime=0;Cue(3,1.f);Status=TEXT("Машина горит");
            for(int J=0;J<C.Finish.Num();J++)C.Shell->SetMaterial(J,Paint(J%3==0?0x34302c:0x1e1c1a));
            auto* A=C.Root->GetOwner();
            C.Glow=NewObject<UPointLightComponent>(A);
            C.Glow->SetupAttachment(C.Root);
            C.Glow->SetRelativeLocation({80,0,135});
            C.Glow->SetLightColor(FLinearColor(1,.27,.038));C.Glow->SetAttenuationRadius(980);
            C.Glow->SetCastShadows(false);C.Glow->RegisterComponent();
            auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
            auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_Plume.M_Plume"));
            for(int I=0;I<(Profile==0?15:22);I++){
                auto* Plane=NewObject<UStaticMeshComponent>(A);
                Plane->SetupAttachment(C.Root);Plane->SetStaticMesh(Mesh);
                Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision);Plane->SetCastShadow(false);
                Plane->RegisterComponent();Plane->SetVisibility(false);
                C.Smoke.Add(Plane);C.SmokeMats.Add(Plane->CreateDynamicMaterialInstance(0,Mat));
            }
        }
        return true;
    }
    return false;
}

void ARangeGameMode::Traffic(float Dt)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    FVector Eye=PC->PlayerCameraManager->GetCameraLocation();
    const auto Hull=HullRoot->GetComponentLocation();
    // Keep scripted demonstrations repeatable and allow traffic in free play.
    bool Demo=TestDrive>=0||RideClock>=0||GuardClock>=0||CityClock>=0||TestTime>=0||DemoTime>=0||DuelClock>=0||WatchRival||FootTest>=0||SoftTest>=0||StructureClock>=0||StabilityFrame>=0||DamageClock>=0;
    MoveCars(Dt,Eye,Hull,Demo);
}

void ARangeGameMode::WindowFall()
{
    auto& G=Guards[0];
    if(NoGuard||G.House<0)return;
    FallDir=G.Out.GetSafeNormal2D();
    FallPos=G.Home+FallDir*98-FVector(0,0,54);
    FallSpeed=FallDir*210+FVector(0,0,48);
    FallTime=GroundTime=0;
    HideGuard(G);DisabledGuards++;NoGuard=true;Defeated++;
    FallenGuard.Model->SetWorldLocation(FallPos);
    FallenGuard.Model->GetOwner()->SetActorHiddenInGame(false);
    FallenGuard.Weapon->SetVisibility(false,true);
    for(int J=0;J<2;J++){
        FallenGuard.Shoulder[J]->SetRelativeRotation(FRotator(-49, J?34:-45,0));
        FallenGuard.Elbow[J]->SetRelativeRotation(FRotator(-32,0,0));
    }
}
void ARangeGameMode::StepBody(float Dt)
{
    if(FallTime<0||GroundTime>3)return;
    FallTime+=Dt;
    auto* M=FallenGuard.Model;
    FCollisionQueryParams Q;Q.AddIgnoredActor(M->GetOwner());Q.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
    FCollisionObjectQueryParams Types;
    Types.AddObjectTypesToQuery(ECC_WorldStatic);
    Types.AddObjectTypesToQuery(ECC_WorldDynamic);
    Types.AddObjectTypesToQuery(ECC_PhysicsBody);
    for(float Left=FMath::Min(Dt,.12f);Left>0;Left-=.012f){
        float H=FMath::Min(Left,.012f);
        FallSpeed.Z-=980*H;
        FVector Next=FallPos+FallSpeed*H;
        TArray<FHitResult> Hits;
        GetWorld()->LineTraceMultiByObjectType(Hits,FallPos+FVector(0,0,48),Next-FVector(0,0,26),Types,Q);
        double Floor=PavementZ(Next);
        for(auto& Hit:Hits)if(Hit.ImpactNormal.Z>.46&&!Hit.bStartPenetrating&&Hit.ImpactPoint.Z<=FallPos.Z+12&&
            (Hit.GetComponent()->ComponentHasTag(TEXT("RoadBed"))||Hit.GetComponent()->ComponentHasTag(TEXT("Rubble"))))
            Floor=FMath::Max(Floor,Hit.ImpactPoint.Z);
        if(Next.Z<=Floor+21){
            Next.Z=Floor+21;FallSpeed.Z=0;FallSpeed*=FMath::Exp(-11.*H);GroundTime+=H;
        }else GroundTime=0;
        FallPos=Next;
    }
    double T=FMath::Clamp(FallTime*1.7+GroundTime*3,0.,1.);
    FRotator Pose(-89*T,FallDir.Rotation().Yaw+32*T,15*T);
    M->SetWorldLocationAndRotation(FallPos+Pose.RotateVector(FVector(0,0,57)),Pose);
    FallenGuard.Head->SetRelativeRotation(FRotator(-12*T,23*T,0));
    if(GroundTime>.45&&Stains.IsEmpty()){
        for(int J=0;J<8;J++){
            const auto P=FallPos+FallDir*31+FVector(21*FMath::Sin(J*2.2),19*FMath::Cos(J*2.2),-20.5+J*.045);
            auto* A=Detail(nullptr,P,{J?18.:48.,J?14.:36.,.46},0x561a16,true);
            A->GetStaticMeshComponent()->SetCastShadow(false);Stains.Add(A);
        }
    }
}
void ARangeGameMode::CheckStreet(float Dt)
{
    float Last=StreetClock;StreetClock+=FMath::Min(.045f,Dt);
    auto* PC=GetWorld()->GetFirstPlayerController();
    PC->GetPawn()->SetActorLocation({-1420,-5670,222});
    PC->SetControlRotation(FRotator(4,-164,0));
    if(FParse::Param(FCommandLine::Get(),TEXT("FleetCapture"))){
        if(Cars.Num()<5){FPlatformMisc::RequestExitWithStatus(false,1);return;}
        const FVector Spot(-5150,-6500,-5);
        if(Last==0){
            for(auto& Auto:Cars)if(FVector::Dist2D(Auto.Pos,Spot)<3300){Auto.Pos.Y+=7500;Auto.Run=Auto.Speed=0;}
            int Row=-1;
            for(int I:{0,2,3}){
                auto& Auto=Cars[I];
                Auto.Speed=Auto.Run=0;Auto.Dir=FRotator(0,27,0).Vector();
                Auto.Pos=Spot+FVector(0,Row++*397.,0);
            }
        }
        if(Last<1.65&&StreetClock>=1.65){
            for(int I=0;I<5;I++){
                auto& Car=Cars[I];Car.Run=Car.Speed=0;
                Car.Dir=FRotator(0,I==1?32:205,0).Vector();
                Car.Pos=Spot+FVector(0,(I==1?-1:I==4?0:I==0?1:5+I)*411.,0);
            }
        }
        FVector Camera=Spot+FVector(895,40,287);
        PC->GetPawn()->SetActorLocation(Camera);PC->SetControlRotation((Spot+FVector(0,0,69)-Camera).Rotation());
        if(Last<1.4&&StreetClock>=1.4)FScreenshotRequest::RequestScreenshot(TEXT("Cars15.png"),true,false);
        if(Last<2.6&&StreetClock>=2.6)FScreenshotRequest::RequestScreenshot(TEXT("Van24.png"),true,false);
        if(StreetClock>2.85){
            const FVector F=HullRoot->GetForwardVector(),R=HullRoot->GetRightVector();
            const FVector Target=HullRoot->GetComponentLocation()+FVector(0,0,132);
            FVector Eye=Target+F*412-R*762+FVector(0,0,192);
            PC->GetPawn()->SetActorLocation(Eye);
            PC->SetControlRotation((Target+F*112-Eye).Rotation());
        }
        if(Last<3.45&&StreetClock>=3.45)FScreenshotRequest::RequestScreenshot(TEXT("Armor26.png"),true,false);
        if(StreetClock>3.65){
            int Id=StreetClock<4.55?1:StreetClock<5.45?2:0;
            auto& C=Cars[Id];
            if((Last<=3.65&&StreetClock>3.65)||(Last<4.55&&StreetClock>=4.55)||(Last<5.45&&StreetClock>=5.45)){
                for(int I=0;I<5;I++)Cars[I].Pos=Spot+FVector(-2600,600*I,0);
                C.Pos=Spot;C.Dir=FVector::ForwardVector;
            }
            FVector Aim=Spot+FVector(0,0,C.HalfZ);
            const FVector Eye=Aim+FVector(394,-400,94);
            PC->GetPawn()->SetActorLocation(Eye);PC->SetControlRotation((Aim+FVector(80,80,5)-Eye).Rotation());
            if(Last<4.3&&StreetClock>=4.3)FScreenshotRequest::RequestScreenshot(TEXT("TruckFront26.png"),true,false);
            if(Last<5.2&&StreetClock>=5.2)FScreenshotRequest::RequestScreenshot(TEXT("Sedan26.png"),true,false);
            if(Last<6.1&&StreetClock>=6.1)FScreenshotRequest::RequestScreenshot(TEXT("Classic26.png"),true,false);
        }
        if(StreetClock>6.45){
            bool Ok=true;
            for(int I=0;I<5;I++)Ok&=Cars[I].Shell&&Cars[I].Distant26&&Cars[I].Finish.Num()>=10&&!Cars[I].Broken;
            UE_LOG(LogTemp,Display,TEXT("FleetTest %s"),Ok?TEXT("PASS"):TEXT("FAIL"));
            FPlatformMisc::RequestExitWithStatus(false,Ok?0:1);
        }
        return;
    }
    if(Last<1.1&&StreetClock>=1.1)FScreenshotRequest::RequestScreenshot(TEXT("Street12.png"),true,false);
    if(Cars.Num()<40){FPlatformMisc::RequestExitWithStatus(false,1);return;}
    auto* Parked=Cars.FindByPredicate([](const FStreetCar& C){return C.Span==0;});
    if(!Parked){FPlatformMisc::RequestExitWithStatus(false,1);return;}
    auto& C=StreetClock<3.45f?Cars[0]:*Parked;
    auto Center=C.Root->GetComponentLocation();
    auto Side=C.Root->GetRightVector();
    if(StreetClock>1.35f){
        FVector Cam=Center+FVector(660,930,254);
        PC->GetPawn()->SetActorLocation(Cam);PC->SetControlRotation((Center+FVector(0,0,132)-Cam).Rotation());
    }
    if((Last<1.75f&&StreetClock>=1.75f)||(Last<3.75f&&StreetClock>=3.75f)){
        Fire(Center);
        Travel=Center+Side*385;Velocity=-Side*8600;
    }
    if(Last<2.1f&&StreetClock>=2.1f)FScreenshotRequest::RequestScreenshot(TEXT("Ignition12.png"),true,false);
    if(Last<6.f&&StreetClock>=6.f)FScreenshotRequest::RequestScreenshot(TEXT("Fire12.png"),true,false);
    if(StreetClock>6.5f){
        bool Ok=Cars[0].Phase>280&&Cars[0].BurnTime>3&&Parked->BurnTime>1&&Parked->Glow&&Parked->Smoke.Num()>10;
        RestoreTraffic();
        Ok&=!Parked->Glow&&!Cars[0].Wreck&&Parked->Smoke.IsEmpty();
        UE_LOG(LogTemp,Display,TEXT("StreetTest %s vehicles=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),Cars.Num());
        FPlatformMisc::RequestExitWithStatus(false,Ok?0:1);
    }
}
