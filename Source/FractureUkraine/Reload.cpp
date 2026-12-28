#include "RangeGameMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

void ARangeGameMode::InitReload()
{
    auto Piece=[&](USceneComponent* Root,const TCHAR* Name){
        auto* Part=NewObject<USceneComponent>(Root->GetOwner());
        Part->SetupAttachment(Root);Part->RegisterComponent();
        LoadSceneMesh(Name,Part);
        return Part;
    };
    for(int I=0;I<2;I++){
        auto* Base=I?Launcher:Carbine;
        Glove[I]=Piece(Base,TEXT("RigGlove20"));
        Forearm[I]=Piece(Base,TEXT("RigSleeve20"));
        RightSleeve[I]=Piece(Base,TEXT("RigSleeve20"));
        Feed[I]=Piece(Base,I?TEXT("FP_Round20"):TEXT("FP_Mag20"));
    }
    Spare=Piece(Carbine,TEXT("FP_Spare20"));Spare->SetVisibility(false,true);
    auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_Vapor20.M_Vapor20"));
    for(auto& E:Ejections){
        auto* A=GetWorld()->SpawnActor<AActor>();
        E.Brass=NewObject<USceneComponent>(A);A->SetRootComponent(E.Brass);
        E.Brass->RegisterComponent();LoadSceneMesh(TEXT("Case20"),E.Brass);
        A->SetActorHiddenInGame(true);
        for(auto& V:E.Vapor){
            V=Detail(nullptr,FVector::ZeroVector,{1,1,1},0x999999);
            auto* M=V->GetStaticMeshComponent();
            M->SetStaticMesh(Plane);M->SetCastShadow(false);
            M->CreateDynamicMaterialInstance(0,Material);V->SetActorHiddenInGame(true);
        }
    }
}

void ARangeGameMode::PoseHands(const FRotator& View,double Phase)
{
    const int I=Tube?1:0;
    const auto Weapon=(Tube?Launcher:Carbine)->GetComponentTransform();
    const auto Eye=FTransform(View,FootEye);
    auto S=[&](double A,double B){return FMath::SmoothStep(A,B,Phase);};
    FVector Hand=Tube?FVector(48,-10,-2):FVector(42,0,0);
    FQuat Orientation=FQuat::Identity;
    FVector Part=FVector::ZeroVector;
    if(Tube){
        // The round comes up from the pouch and seats along the tube axis.
        double Lift=S(.31,.54),Insert=S(.55,.75);
        double Reach=S(.10,.30)*(1-S(.75,.94));
        Part=FVector(17*(1-Insert),-12*(1-Lift),-79*(1-Lift));
        if(Phase==0)Part=FVector::ZeroVector;
        Hand=FMath::Lerp(Hand,Part+FVector(72,-.7,-1.3),Reach);
        Feed[I]->SetVisibility(Rockets>0&&(TubeDelay<=0||Phase>.31),true);
    }else{
        // Keep the palm locked to the magazine until it goes below the camera.
        const double Reach=S(.075,.245)*(1.-S(.79,.95));
        const double Pull=S(.245,.385)-S(.635,.785);
        const double Pouch=S(.38,.49)-S(.50,.635);
        Part=FVector(2*Pull+8*Pouch,5*Pouch,-13.5*Pull);
        Part+=Weapon.InverseTransformVector(View.RotateVector(FVector(0,-10,-52)))*Pouch;
        Hand=FMath::Lerp(Hand,FVector(25,-.35,-10.2)+Part,Reach);
        const bool NewMag=AlternateMag!=(Phase>=.495);
        Feed[0]->SetVisibility(!NewMag,true);
        Spare->SetVisibility(NewMag,true);
        Spare->SetRelativeLocation(Part);
        Orientation=FQuat::Slerp(FQuat::Identity,FRotator(75,-9,-9).Quaternion(),Reach);
    }
    Feed[I]->SetRelativeLocation(Part);
    Glove[I]->SetRelativeLocationAndRotation(Hand,Orientation);
    // Fit the sleeve between the moving wrist and the elbow below the viewport.
    const auto Wrist=Weapon.TransformPosition(Hand+Orientation.RotateVector({-7.4,-5.3,-5.7}));
    const auto Elbow=Eye.TransformPosition({9,-19,-28});
    const auto Span=Wrist-Elbow;
    Forearm[I]->SetWorldLocationAndRotation(Wrist,Span.Rotation());
    Forearm[I]->SetRelativeScale3D({Span.Size()/34.,1,1});
    const auto RightWrist=Weapon.TransformPosition({Tube?24.:9.,4.7,-13});
    const auto RightSpan=RightWrist-Eye.TransformPosition({-3,27,-37});
    RightSleeve[I]->SetWorldLocationAndRotation(RightWrist,RightSpan.Rotation());
    RightSleeve[I]->SetRelativeScale3D({RightSpan.Size()/34.,1.,1.});
}

void ARangeGameMode::EmitBrass()
{
    auto& E=Ejections[BrassIndex++%10];
    const auto T=Carbine->GetComponentTransform();
    E.Age=0;E.Bounces=0;
    E.Drift=GetWorld()->GetFirstPlayerController()->GetControlRotation().RotateVector(FVector(0,1,0));
    E.Start=T.TransformPosition({80,0,0});E.Axis=T.GetUnitAxis(EAxis::X);
    E.Brass->SetWorldLocationAndRotation(T.TransformPosition({23,3,1}),T.GetRotation());
    E.Brass->GetOwner()->SetActorHiddenInGame(false);
    E.Speed=T.TransformVector({FMath::FRandRange(73.,115.),FMath::FRandRange(186.,252.),FMath::FRandRange(166.,233.)});
    E.Spin={FMath::FRandRange(540.,950.),FMath::FRandRange(770.,1170.),320};
    for(auto* V:E.Vapor)V->SetActorHiddenInGame(true);
}

void ARangeGameMode::TickBrass(float Dt)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    const FVector Eye=PC->PlayerCameraManager->GetCameraLocation();
    FCollisionQueryParams Query;Query.AddIgnoredActor(PC->GetPawn());
    for(auto& E:Ejections){
        if(E.Age>=1)continue;
        E.Age+=Dt;
        if(!OnFoot||Health<=0)E.Age=1;
        if(E.Age>=1){
            E.Brass->GetOwner()->SetActorHiddenInGame(true);
            for(auto* V:E.Vapor)V->SetActorHiddenInGame(true);
            continue;
        }
        if(E.Bounces<3){
            const auto A=E.Brass->GetComponentLocation();
            FVector B=A+E.Speed*Dt-FVector(0,0,490*Dt*Dt);
            E.Speed.Z-=980*Dt;
            FHitResult H;
            if(GetWorld()->LineTraceSingleByChannel(H,A,B,ECC_Visibility,Query)){
                B=H.ImpactPoint+H.ImpactNormal*.9;
                E.Speed=E.Speed.MirrorByVector(H.ImpactNormal)*.38;
                E.Spin*=.44;E.Bounces++;
            }
            E.Brass->SetWorldLocation(B);
            E.Brass->AddLocalRotation(FRotator(E.Spin.X*Dt,E.Spin.Y*Dt,E.Spin.Z*Dt));
        }
        for(int K=0;K<2;K++){
            const double T=(E.Age-K*.052)/(.37+K*.19);
            auto* V=E.Vapor[K];V->SetActorHiddenInGame(T<0||T>=1);
            if(T<0||T>=1)continue;
            const auto Center=E.Start+E.Axis*(3+T*(K?10:29))+E.Drift*(T*(K?67.:53.)+4*T*FMath::Sin(8*T+K))+FVector(0,0,T*T*6+T*3);
            V->SetActorLocationAndRotation(Center,FRotationMatrix::MakeFromZ(Eye-Center).Rotator());
            V->SetActorScale3D(FVector(.10+T*(K?.29:.42)));
            if(auto* Mat=Cast<UMaterialInstanceDynamic>(V->GetStaticMeshComponent()->GetMaterial(0))){
                Mat->SetVectorParameterValue(TEXT("State"),FLinearColor(T,0,K*.46+E.Start.Y*.01));
                Mat->SetScalarParameterValue(TEXT("Fade"),.76*(1-T)*(1-T));
            }
        }
    }
}

void ARangeGameMode::TestReload(float Dt)
{
    const float Last=ReloadClock;ReloadClock+=FMath::Min(.05f,Dt);
    auto At=[&](float T){return Last<T&&ReloadClock>=T;};
    if(At(.3f))ToggleFoot();
    if(At(.63f)||At(.81f)||At(.99f))FireRifle();
    if(At(1.04f)){
        ReloadOK&=BrassIndex==3&&!Ejections[2].Brass->GetOwner()->IsHidden()&&!Ejections[2].Vapor[0]->IsHidden();
        FScreenshotRequest::RequestScreenshot(TEXT("Brass20.png"),true,false);
    }
    if(At(1.43f))StartMagazine();
    if(At(2.02f)){
        ReloadOK&=Ammo==27&&Feed[0]->GetRelativeLocation().Size()>8;
        FScreenshotRequest::RequestScreenshot(TEXT("Out20.png"),true,false);
    }
    if(At(2.51f))ReloadOK&=Spare->IsVisible()&&!Feed[0]->IsVisible();
    if(At(2.51f))FScreenshotRequest::RequestScreenshot(TEXT("In20.png"),true,false);
    if(At(3.35f)){
        ReloadOK&=Ammo==30&&Reserve==117&&Feed[0]->GetRelativeLocation().IsNearlyZero();
        SelectTube(true);
    }
    if(At(3.81f))FireTube();
    if(At(4.13f))ReloadOK&=!Feed[1]->IsVisible()&&TubeDelay>0;
    if(At(5.02f)){
        ReloadOK&=Feed[1]->IsVisible()&&Feed[1]->GetRelativeLocation().Size()>10;
        FScreenshotRequest::RequestScreenshot(TEXT("Round20.png"),true,false);
    }
    if(At(5.42f))FScreenshotRequest::RequestScreenshot(TEXT("Seat20.png"),true,false);
    if(ReloadClock>6.37f){
        ReloadOK&=Rockets==3&&TubeDelay==0&&Feed[1]->GetRelativeLocation().IsNearlyZero();
        UE_LOG(LogTemp,Display,TEXT("ReloadTest %s magazine=%d reserve=%d shots=%d rockets=%d"),ReloadOK?TEXT("PASS"):TEXT("FAIL"),Ammo,Reserve,BrassIndex,Rockets);
        FPlatformMisc::RequestExitWithStatus(false,ReloadOK?0:1);
    }
}

void ARangeGameMode::TestDaylight()
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    ++MenuFrame;
    const int F=MenuFrame;
    auto Press=[&](FKey Key,int Frame){
        if(F==Frame||F==Frame+1)
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,F==Frame?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));
    };
    if(F==1){Profile=1;UpdateOptions(false,true);}
    if(F==36)FScreenshotRequest::RequestScreenshot(TEXT("BeforeF2.png"),true,false);
    Press(EKeys::F2,42);Press(EKeys::Up,53);Press(EKeys::F2,68);
    if(F==61)ReloadOK&=Options&&Profile==2;
    if(F==96){
        ReloadOK&=!Options;
        FScreenshotRequest::RequestScreenshot(TEXT("AfterF2.png"),true,false);
    }
    Press(EKeys::F2,102);Press(EKeys::Down,113);Press(EKeys::Enter,124);
    if(F==150)FScreenshotRequest::RequestScreenshot(TEXT("AfterEnter.png"),true,false);
    if(F>156){
        ReloadOK&=!Options&&Profile==1;
        UE_LOG(LogTemp,Display,TEXT("DaylightTest %s profile=%d"),ReloadOK?TEXT("PASS"):TEXT("FAIL"),Profile);
        FPlatformMisc::RequestExitWithStatus(false,ReloadOK?0:1);
    }
}
