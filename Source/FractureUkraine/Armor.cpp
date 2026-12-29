#include "RangeGameMode.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "UnrealClient.h"

FVector ARangeGameMode::ShotOffset()
{
    // Spread changes only the projectile path. Actual contact determines damage.
    if(ArmsTime>=0)return FVector::ZeroVector;
    return HullRoot->GetComponentQuat().RotateVector(
        FVector(FMath::FRandRange(-170.,170.),FMath::FRandRange(-158.,158.),FMath::FRandRange(-86.,91.)));
}

bool ARangeGameMode::TraceArmor(FVector From,FVector To,FVector& Point,EModule& Zone) const
{
    double First=2;
    auto Test=[&](const USceneComponent* Frame,FVector Min,FVector Max,EModule Part){
        const auto T=Frame->GetComponentTransform();
        const auto A=T.InverseTransformPosition(From);
        const auto D=T.InverseTransformVector(To-From);
        double NearT=0,FarT=1;
        for(int I=0;I<3;I++){
            if(FMath::Abs(D[I])<1.e-8){
                if(A[I]<Min[I]||A[I]>Max[I])return;
                continue;
            }
            double U=(Min[I]-A[I])/D[I],V=(Max[I]-A[I])/D[I];
            if(U>V)Swap(U,V);
            NearT=FMath::Max(NearT,U);FarT=FMath::Min(FarT,V);
            if(NearT>FarT)return;
        }
        if(NearT<First){First=NearT;Zone=Part;}
    };
    Test(HullRoot,{-275,-167,0},{275,-108,99},EModule::Left);
    Test(HullRoot,{-275,108,0},{275,167,99},EModule::Right);
    Test(Turret,{-146,-113,-43},{146,113,55},EModule::Tower);
    Test(HullRoot,{-283,-122,37},{-133,122,151},EModule::Motor);
    Test(HullRoot,{-133,-122,37},{285,122,151},EModule::Body);
    if(First>1)return false;
    Point=From+(To-From)*First;
    return true;
}

void ARangeGameMode::ApplyStrike(int Loss,EModule Zone,FVector Point)
{
    Blast=Point;BlastAge=0;SoftKind=0;
    if(!HullHP)return;
    HurtHull(Loss);
    if(Zone==EModule::Body||!HullHP)return;
    const int Id=int(Zone);
    const int Before=PartHP[Id];
    PartHP[Id]=FMath::Max(0,Before-(Loss>=22?55:40));
    if(Zone==EModule::Tower&&Before&&!PartHP[Id]){
        JamYaw=HullRoot->GetComponentQuat().UnrotateVector(Turret->GetForwardVector()).Rotation().Yaw;
        JamPitch=BarrelPitch;
    }
    if(!PartHP[2]||(!PartHP[0]&&!PartHP[1]))DriveSpeed=0;
    const TCHAR* Names[]={TEXT("Левая гусеница"),TEXT("Правая гусеница"),TEXT("Двигатель"),TEXT("Башня")};
    Status=FString::Printf(TEXT("%s  ·  %d%%  %s"),Names[Id],PartHP[Id],PartHP[Id]?TEXT(""):TEXT("ОТКАЗ"));
}

void ARangeGameMode::CheckModules()
{
    ++ModuleFrame;
    if(ModuleFrame==1){
        auto T=HullRoot->GetComponentTransform();
        auto Strike=[&](FVector A,FVector B,EModule Expected){
            FVector P;EModule Part;
            bool Hit=TraceArmor(T.TransformPosition(A),T.TransformPosition(B),P,Part);
            ModuleOK&=Hit&&Part==Expected;
            if(Hit)ApplyStrike(22,Part,P);
        };
        FVector Miss;EModule Other;
        ModuleOK&=!TraceArmor(T.TransformPosition({0,500,60}),T.TransformPosition({0,230,60}),Miss,Other);
        Strike({0,-500,51},{0,500,51},EModule::Left);
        ModuleOK&=PartHP[0]==45&&PartHP[1]==100&&PartHP[2]==100&&PartHP[3]==100;
        Strike({0,500,51},{0,-500,51},EModule::Right);
        Strike({-600,0,109},{600,0,109},EModule::Motor);
        Strike({0,0,600},{0,0,0},EModule::Tower);
        ModuleOK&=PartHP[1]==45&&PartHP[2]==45&&PartHP[3]==45&&HullHP==12;
        ResetCity();StreetStart();
        Strike({600,0,109},{-600,0,109},EModule::Body);
        ModuleOK&=HullHP==78&&PartHP[2]==100;
        Strike({0,-500,51},{0,500,51},EModule::Left);
        Strike({0,-500,51},{0,500,51},EModule::Left);
        const auto Yaw=HullRoot->GetComponentRotation().Yaw;
        MoveHull(.05f,1,0);
        ModuleOK&=!PartHP[0]&&DriveSpeed>0&&HullRoot->GetComponentRotation().Yaw<Yaw;
        ResetCity();StreetStart();
        for(int I=0;I<2;I++){
            Strike({-600,0,109},{600,0,109},EModule::Motor);
            Strike({0,0,600},{0,0,0},EModule::Tower);
        }
        LockTime=0;MoveHull(.05f,1,0);Fire(T.TransformPosition({5000,50,120}));
        ModuleOK&=!DriveSpeed&&!Flying&&!PartHP[2]&&!PartHP[3]&&HullHP==12;
    }
    ChaseCamera();
    if(ModuleFrame==42)FScreenshotRequest::RequestScreenshot(TEXT("Modules18.png"),true,false);
    if(ModuleFrame==45){
        ResetCity();StreetStart();
        ApplyStrike(22,EModule::Left,HullRoot->GetComponentLocation());
        ModuleOK&=PartHP[0]==45&&PartHP[1]==100;
    }
    if(ModuleFrame==48)FScreenshotRequest::RequestScreenshot(TEXT("TrackLeft.png"),true,false);
    if(ModuleFrame==49){
        ResetCity();StreetStart();
        for(int I=0;I<2;++I)ApplyStrike(22,EModule::Right,HullRoot->GetComponentLocation());
        ModuleOK&=PartHP[0]==100&&!PartHP[1];
    }
    if(ModuleFrame==52)FScreenshotRequest::RequestScreenshot(TEXT("TrackRight.png"),true,false);
    if(ModuleFrame==55){
        ResetCity();
        for(int Condition:PartHP)ModuleOK&=Condition==100;
        UE_LOG(LogTemp,Display,TEXT("ModuleTest %s"),ModuleOK?TEXT("PASS"):TEXT("FAIL"));
        FPlatformMisc::RequestExitWithStatus(false,ModuleOK?0:1);
    }
}
