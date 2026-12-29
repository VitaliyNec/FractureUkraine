#include "RangeGameMode.h"
#include "Engine/StaticMeshActor.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "UnrealClient.h"

void ARangeGameMode::InitGuards()
{
    for(int I=0;I<3;I++){
        auto& G=Guards.AddDefaulted_GetRef();
        auto* Actor=GetWorld()->SpawnActor<AActor>();
        G.Model=NewObject<USceneComponent>(Actor);
        Actor->SetRootComponent(G.Model);
        G.Model->RegisterComponent();
        // Bone transforms are relative to the parent joint. Meshes use bind-pose coordinates.
        auto Bone=[&](USceneComponent* Parent,FVector Pivot,FVector Origin,const TCHAR* Asset){
            auto* Joint=NewObject<USceneComponent>(Actor);
            Joint->SetupAttachment(Parent);
            Joint->SetRelativeLocation(Pivot-Origin);
            Joint->RegisterComponent();
            auto* Bind=NewObject<USceneComponent>(Actor);
            Bind->SetupAttachment(Joint);
            Bind->SetRelativeLocation(-Pivot);
            Bind->RegisterComponent();
            LoadSceneMesh(Asset,Bind);
            return Joint;
        };
        const FVector Spine(-4,0,-52);
        G.Chest=Bone(G.Model,Spine,FVector::ZeroVector,TEXT("RigChest"));
        G.Head=Bone(G.Chest,{2,-2,-2},Spine,TEXT("RigHead"));
        for(int J=0;J<2;J++){
            double Side=J?1:-1;
            FVector A(5,23*Side,-14),B(21,29*Side,-36),C(J?32:61,5*Side,-10);
            G.Shoulder[J]=Bone(G.Chest,A,Spine,J?TEXT("RigArmR"):TEXT("RigArmL"));
            G.Elbow[J]=Bone(G.Shoulder[J],B,A,J?TEXT("RigSleeveR"):TEXT("RigSleeveL"));
            G.Hand[J]=Bone(G.Elbow[J],C,B,J?TEXT("RigGloveR"):TEXT("RigGloveL"));
        }
        G.Weapon=Bone(G.Hand[1],{32,5,-10},{32,5,-10},TEXT("RigRifle"));
        if(I==2){
            RunnerTube=NewObject<USceneComponent>(Actor);
            RunnerTube->SetupAttachment(G.Chest);
            RunnerTube->SetRelativeLocation({12,16,45});
            RunnerTube->RegisterComponent();LoadSceneMesh(TEXT("Launcher"),RunnerTube);
        }
        if(I>0){
            Bone(G.Model,{0,0,-65},FVector::ZeroVector,TEXT("Belt09"))->GetChildComponent(0)->SetRelativeLocation(FVector::ZeroVector);
            for(int J=0;J<2;J++){
                Legs[J]=NewObject<USceneComponent>(Actor);
                Legs[J]->SetupAttachment(G.Model);Legs[J]->SetRelativeLocation({0,J?10.:-10.,-68});
                Legs[J]->RegisterComponent();LoadSceneMesh(J?TEXT("Leg0R"):TEXT("Leg0L"),Legs[J]);
                Knees[J]=NewObject<USceneComponent>(Actor);Knees[J]->SetupAttachment(Legs[J]);
                Knees[J]->SetRelativeLocation({0,0,-40});Knees[J]->RegisterComponent();
                LoadSceneMesh(J?TEXT("Leg1R"):TEXT("Leg1L"),Knees[J]);
            }
        }
        Actor->SetActorHiddenInGame(true);
        G.Beam=Detail(nullptr,FVector::ZeroVector,{40,3,3},0xffbc3c);
        G.Flare=Detail(nullptr,FVector::ZeroVector,{11,11,11},0xffcf66,true);
        for(auto* A:{G.Beam,G.Flare}){
            A->SetActorHiddenInGame(true);
            A->GetStaticMeshComponent()->SetCastShadow(false);
        }
        G.Light=NewObject<UPointLightComponent>(Actor);
        G.Light->SetMobility(EComponentMobility::Movable);
        G.Light->SetLightColor(FLinearColor(1,.51f,.14f));
        G.Light->SetAttenuationRadius(210);
        G.Light->SetCastShadows(false);
        G.Light->SetIntensity(0);G.Light->RegisterComponent();
    }
    Runner=Guards.Pop();
    FallenGuard=Guards.Pop();
    auto* A=GetWorld()->SpawnActor<AActor>();
    Carbine=NewObject<USceneComponent>(A);A->SetRootComponent(Carbine);
    for(int I=0;I<3;I++){
        RifleTrace[I]=Detail(nullptr,FVector::ZeroVector,{1,1,1},I==0?0xff8e27:0xffec9a);
        RifleTrace[I]->GetStaticMeshComponent()->SetCastShadow(false);
        RifleTrace[I]->SetActorHiddenInGame(true);
    }
    RifleLight=NewObject<UPointLightComponent>(A);
    RifleLight->SetMobility(EComponentMobility::Movable);
    RifleLight->SetLightColor(FLinearColor(1,.54f,.19f));
    RifleLight->SetAttenuationRadius(138);
    RifleLight->SetCastShadows(false);RifleLight->SetIntensity(0);
    RifleLight->RegisterComponent();
    Carbine->RegisterComponent();LoadSceneMesh(TEXT("FP_Rifle20"),Carbine);
    auto* B=GetWorld()->SpawnActor<AActor>();
    Launcher=NewObject<USceneComponent>(B);B->SetRootComponent(Launcher);
    Launcher->RegisterComponent();LoadSceneMesh(TEXT("FP_Tube20"),Launcher);
    B->SetActorHiddenInGame(true);
    InitReload();
    Missile=Detail(nullptr,FVector::ZeroVector,{65,11,11},0xffaa46);
    Missile->SetActorHiddenInGame(true);
    A->SetActorHiddenInGame(true);
}
void ARangeGameMode::HideGuard(FWindowActor& G)
{
    G.House=-1;G.Clear=false;G.Burst=0;G.Flight=2;
    G.Model->GetOwner()->SetActorHiddenInGame(true);
    G.Flare->SetActorHiddenInGame(true);G.Beam->SetActorHiddenInGame(true);
    G.Light->SetIntensity(0);
}

void ARangeGameMode::SuppressWindows(FVector NearPoint)
{
    for(auto& G:Guards){
        if(G.House<0||FVector::DistSquared(G.Home,NearPoint)>FMath::Square(1050.))continue;
        G.Cover=GuardRandom.FRandRange(3.2f,5.1f);
        G.Wait=G.Cover+GuardRandom.FRandRange(.82f,1.24f);
        G.Burst=0;
    }
}

UPrimitiveComponent* ARangeGameMode::WindowSupport(int Id,FVector Home,FVector Out) const
{
    if(!Houses.IsValidIndex(Id))return nullptr;
    // The centre is empty. Test the masonry below the 156 cm glazing.
    FVector Sill=Home-FVector(0,0,100);
    for(auto& Piece:Houses[Id].Parts){
        if(Piece.Loose||Piece.Post()||Piece.Column<0||!Piece.Body)continue;
        if((Piece.Extrusion.GetSafeNormal()|Out)<.95)continue;
        if(!Piece.Body->Bounds.GetBox().ExpandBy(30).IsInsideOrOn(Sill))continue;
        FHitResult Hit;
        if(Piece.Body->LineTraceComponent(Hit,Sill+Out*40,Sill-Out*60,FCollisionQueryParams()))return Piece.Body;
    }
    return nullptr;
}

void ARangeGameMode::UpdateGuards(float Dt)
{
    Dt=FMath::Min(Dt,.05f);
    const FVector Tank=OnFoot?FootEye:Turret->GetComponentLocation();
    const FVector Destination=OnFoot?Tank-FVector(0,0,28):Tank+HullRoot->GetForwardVector()*54;
    auto* PC=GetWorld()->GetFirstPlayerController();
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(PC->GetPawn());
    const auto Free=[&](FVector P){
        return !GetWorld()->LineTraceTestByChannel(P,Destination,ECC_Visibility,Params);
    };
    HitGlow=FMath::Max(0.f,HitGlow-Dt);
    const bool Enabled=!Protected30&&Hostiles&&(OnFoot?Health>0:HullHP>0)&&TestDrive<0&&RideClock<0&&TestTime<0&&DemoTime<0;
    GuardTimer-=Dt;
    if(!Enabled){
        if(!NoRunner)HideGuard(Runner);
        for(auto& G:Guards)if(G.House>=0)HideGuard(G);
        VisibleGuards=0;
        return;
    }
    if(GuardTimer<=0){
        GuardTimer=.35f;
        VisibleGuards=0;
        int Vacant=0;
        for(auto& G:Guards){
            if(G.House>=0){
                if(FVector::DistSquared(Tank,G.Home)>FMath::Square(11800.)||((Tank-G.Home)|G.Out)<0)
                    HideGuard(G);
                else if(Houses[G.House].Active&&!WindowSupport(G.House,G.Home,G.Out))HideGuard(G);
            }
            if(G.House<0){Vacant++;continue;}
            G.Clear=Free(G.Home+G.Out*60);
        }
        if(Vacant&&!NoGuard){
            struct FCandidate { int House; FVector Point,Out; double Score; };
            TArray<FCandidate> Choices;
            for(int Id=0;Id<Houses.Num();Id++){
                const auto& H=Houses[Id];
                if(H.Active||H.Bounds.ComputeSquaredDistanceToPoint(Tank)>1.e8)continue;
                for(auto& F:H.Faces){
                    // Interior of an open or broken window only. Closed panes never qualify.
                    if((F.Paint!=0x111619&&F.Paint!=0x15191c)||F.B.Z-F.A.Z<100||F.A.Z<275||F.A.Z>1380||!H.Walls.IsValidIndex(F.Edge))continue;
                    if(FVector::DistSquared2D(F.A,F.B)>1)continue;
                    const auto& W=H.Walls[F.Edge];
                    const FVector D=(W.B-W.A).GetSafeNormal(),Out(D.Y,-D.X,0);
                    const FVector P=(F.A+F.C)*.5;
                    const auto Delta=Tank-P;
                    if((Delta.GetSafeNormal()|Out)<.55||Delta.SizeSquared()>1.e8)continue;
                    Choices.Add({Id,P,Out,Delta.SizeSquared()});
                }
            }
            Choices.Sort([](const auto& A,const auto& B){return A.Score<B.Score;});
            int Tested=0;
            for(auto& C:Choices){
                if(!Vacant||Tested>75)break;
                if(Guards.ContainsByPredicate([&](const FWindowActor& Other){
                    return Other.House>=0&&FVector::DistSquared(Other.Home,C.Point)<FMath::Square(740.);}))continue;
                Tested++;
                if(!Free(C.Point+C.Out*60))continue;
                int Slot=Guards.IndexOfByPredicate([](const FWindowActor& Other){return Other.House<0;});
                if(Slot<0)break;
                auto& G=Guards[Slot];
                G.House=C.House;G.Home=C.Point;G.Out=C.Out;G.Clear=true;
                G.Model->GetOwner()->SetActorHiddenInGame(false);
                G.Exposure=0;G.Cover=Slot*.35f;
                G.Lean=Slot%2?-1:1;
                G.Wait=1.25f+Slot*.78f;
                Vacant--;
            }
        }
    }
    VisibleGuards=0;
    MoveRunner(Dt,Destination);
    for(auto* Unit:{&Guards[0],&Runner}){
        auto& G=*Unit;
        const bool Street=Unit==&Runner;
        if(Street?!Running:G.House<0)continue;
        if(G.Cover>0&&G.Cover<=Dt)G.Lean*=-1;
        G.Cover=FMath::Max(0.f,G.Cover-Dt);
        const bool Peek=Street||(G.Clear&&G.Cover<=0);
        G.Exposure=FMath::FInterpConstantTo(G.Exposure,Peek?1.f:0.f,Dt,Peek?1.65f:3.85f);
        const double T=G.Exposure*G.Exposure*(3-2*G.Exposure);
        G.Model->SetVisibility(T>.001,true);
        if(T>.72)VisibleGuards++;
        const double Breath=FMath::Sin(GetWorld()->GetTimeSeconds()*3.1+G.Lean);
        const double Duck=1-T;
        const FVector Base=Street?G.Home:G.Home+G.Out*(10-148*Duck)+(G.Out^FVector::UpVector)*(G.Lean*(13+37*Duck)+Breath*1.4)
            -FVector(0,0,14+34*Duck-Breath*1.3);
        const auto View=(Destination-Base).Rotation();
        const auto Forward=View.Vector();
        G.Wait-=Dt;
        const bool Heavy=Street&&!OnFoot&&GuardClock<0&&DuelClock<0&&DamageClock<0&&FootTest<0&&SoftTest<0;
        if(Street){
            RunnerTube->SetVisibility(Heavy&&T>.001,true);
            G.Weapon->SetVisibility(!Heavy&&T>.001,true);
        }
        if(Heavy){
            if(G.Clear&&G.Exposure>=.99f&&EnemyDelay<=0&&Incoming<=0&&Free(Base)){
                LaunchFrom=Base;LaunchTo=HullRoot->GetComponentLocation()+FVector(0,0,110)+ShotOffset();
                Incoming=.64f;EnemyDelay=6.5f;Cue(2,.36f);
                Status=TEXT("Пуск ракеты по танку");
            }
        }else if(Peek&&G.Clear&&G.Exposure>=.99f&&G.Wait<=0&&Free(Base+G.Out*30)){
            if(G.Burst<=0)G.Burst=3;
            G.Flight=0;
            G.Start=G.Weapon->GetComponentTransform().TransformPosition({70,-5,6});
            if(--G.Burst)G.Wait=.235f;
            else{
                G.Cover=GuardRandom.FRandRange(1.55f,3.05f);
                G.Wait=G.Cover+GuardRandom.FRandRange(.86f,1.46f);
            }
            Cue(6,.28f);
        }
        const float Old=G.Flight;
        G.Flight+=Dt;
        FRotator Pose=View;
        if(Street)Pose.Pitch=0;
        const double Kick=FMath::Max(0.f,1-G.Flight*9);
        G.Model->SetWorldLocationAndRotation(Base-Forward*(Kick*3),Pose);
        G.Chest->SetRelativeRotation(FRotator(-12*Duck+Kick*1.3+Breath*.6,9*G.Lean*Duck,G.Lean*(4+9*Duck)));
        G.Head->SetRelativeRotation(FRotator(8*Duck-3*Kick, -14*G.Lean*Duck+Breath*2,-4*G.Lean));
        for(int J=0;J<2;J++){
            const double Side=J?1:-1;
            G.Shoulder[J]->SetRelativeRotation(FRotator(-16*Duck+Kick*2,Side*4*Duck,-Side*Duck*6));
            G.Elbow[J]->SetRelativeRotation(FRotator(9*Duck+Kick,Side*Duck*3,0));
            G.Hand[J]->SetRelativeRotation(FRotator(-3*Duck,0,Side*2*Breath));
        }
        G.Weapon->SetRelativeRotation(FRotator(-5*Duck+Kick,0,-2*Breath));
        bool FiringFlash=G.Flight<.071f;
        const bool Spark=G.Flight>=.17f&&G.Flight<.232f;
        if(Old<.17f&&G.Flight>=.17f&&Free(G.Start)){
            if(OnFoot)Health=FMath::Max(0,Health-5);else ArmorHits++;
            HitGlow=.31f;Cue(7,.24f);
        }
        G.Beam->SetActorHiddenInGame(G.Flight>=.17f);
        if(G.Flight<.17f){
            FVector A=FMath::Lerp(G.Start,Destination,float(FMath::Clamp(G.Flight/.17f,0.f,1.f)));
            const double Len=FMath::Min(450.,FVector::Distance(A,Destination));
            G.Beam->SetActorLocationAndRotation(A+Forward*(Len*.5),View);
            G.Beam->SetActorScale3D({Len/100.,.037,.037});
        }
        G.Flare->SetActorHiddenInGame(!FiringFlash&&!Spark);
        G.Light->SetIntensity((FiringFlash||Spark)?3200:0);
        if(FiringFlash||Spark){
            const FVector P=FiringFlash?G.Start:Destination-Forward*105+FVector(0,0,37);
            G.Light->SetWorldLocation(P);
            G.Flare->SetActorLocationAndRotation(P,View);
            G.Flare->SetActorScale3D(FiringFlash?FVector(.105,.105,.18):FVector(.09,.09,.12));
        }
    }
}

void ARangeGameMode::GuardTest(float Dt)
{
    const float Prev=GuardClock;GuardClock+=FMath::Min(Dt,.05f);
    auto Crossed=[&](float T){return Prev<T&&GuardClock>=T;};
    if(Crossed(.72f))UE_LOG(LogTemp,Display,TEXT("GuardTest active=%d"),VisibleGuards);
    auto& G=Guards[0];
    if(G.House>=0&&(GuardClock<2.65f||(GuardClock>4.6f&&GuardClock<7.05f))){
        auto* PC=GetWorld()->GetFirstPlayerController();
        const FVector P=G.Home+G.Out*274+(G.Out^FVector::UpVector)*206+FVector(0,0,22);
        PC->GetPawn()->SetActorLocation(P);
        PC->SetControlRotation((G.Home-P).Rotation());
    }else ChaseCamera();
    if(!ShowGuard&&Crossed(1.29f))FScreenshotRequest::RequestScreenshot(TEXT("Window06.png"),true,false);
    if(Crossed(1.39f)&&G.House>=0)Fire(G.Home+(G.Out^FVector::UpVector)*895.-G.Out*60.);
    if(!ShowGuard&&Crossed(2.32f)){
        SawCover=G.House>=0&&G.Cover>0&&G.Exposure==0&&G.Flight>.5f&&G.Burst==0&&!G.Model->IsVisible();
        FScreenshotRequest::RequestScreenshot(TEXT("Cover06.png"),true,false);
    }
    if(!ShowGuard&&Crossed(3.25f))FScreenshotRequest::RequestScreenshot(TEXT("Fire06.png"),true,false);
    if(SawCover&&!SawReturn&&G.Exposure>.98f&&G.Flight<.1f&&GuardClock>4.6f){
        SawReturn=true;
        FScreenshotRequest::RequestScreenshot(TEXT("Return06.png"),true,false);
    }
    // Strike the masonry below the opening even when the actor is in cover.
    if(Crossed(8.2f)&&G.House>=0)Fire(G.Home-G.Out*12.-FVector(0,0,111));
    if(ShowGuard){
        if(GuardClock>11.2){GuardClock=-1;ShowGuard=false;Following=true;ChaseCamera();}
        return;
    }
    if(Crossed(10.5f))FScreenshotRequest::RequestScreenshot(TEXT("Wall06.png"),true,false);
    if(GuardClock>11.5&&FallTime>0){
        auto* PC=GetWorld()->GetFirstPlayerController();
        auto Eye=FallPos+FallDir*545+FVector(0,0,270);
        PC->GetPawn()->SetActorLocation(Eye);
        PC->SetControlRotation((FallPos-Eye).Rotation());
    }
    if(Crossed(12.3f))FScreenshotRequest::RequestScreenshot(TEXT("Aftermath12.png"),true,false);
    if(GuardClock>12.7){
        bool Pass=SawCover&&SawReturn&&ArmorHits>0&&CityHits>0&&DisabledGuards>0&&FallTime>0&&Stains.Num()>0;
        UE_LOG(LogTemp,Display,TEXT("GuardTest cover=%d return=%d"),SawCover,SawReturn);
        UE_LOG(LogTemp,Display,TEXT("GuardTest %s hits=%d impacts=%d removed=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),ArmorHits,CityHits,DisabledGuards);
        GuardClock=-1;
        FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
    }
}

