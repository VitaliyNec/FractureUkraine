#include "RangeGameMode.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "UnrealClient.h"

void ARangeGameMode::SampleRate()
{
    double Now=FPlatformTime::Seconds();
    if(SampleStart==0){SampleStart=Now;return;}
    ++SampleFrames;
    if(Now-SampleStart>=.45){
        FrameRate=SampleFrames/(Now-SampleStart);
        SampleStart=Now;SampleFrames=0;
    }
}
void ARangeGameMode::SightLine(FVector Origin,FVector Ray,bool Shoot)
{
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
    auto Trace=[&](FVector From,FVector End,FVector& Point){
        FHitResult H;
        bool Solid=GetWorld()->LineTraceSingleByChannel(H,From,End,ECC_Visibility,Q);
        if(StructureClock>=0&&Shoot)UE_LOG(LogTemp,Display,TEXT("Measure %s dist=%.2f"),*GetNameSafe(H.GetComponent()),H.Distance);
        Point=Solid?H.ImpactPoint:End;
        FVector Soft;
        if(SoftTarget(From,Point,Soft)!=-1){Point=Soft;return true;}
        return Solid;
    };
    HasSight=Trace(Origin,Origin+Ray*1200000.,SightPoint);
    if(!HasSight)return;
    const auto Delta=SightPoint-Turret->GetComponentLocation();
    if(Following&&((Delta|Ray)<390||Delta.Size2D()<395)){
        AimLimit=BlockedSight=true;RangeM=0;
        if(Shoot)Status=TEXT("Слишком близко к танку");
        return;
    }
    AimAt(SightPoint);
    if(AimLimit){
        BlockedSight=true;RangeM=Delta.Size()*.01;
        if(Shoot)Status=TEXT("Цель вне угла наведения");
        return;
    }
    FVector Earlier;
    BlockedSight=Trace(Turret->GetComponentLocation(),SightPoint,Earlier)&&FVector::Distance(Earlier,SightPoint)>55;
    RangeM=FVector::Distance(Muzzle,BlockedSight?Earlier:SightPoint)*.01;
    if(Shoot)Fire(SightPoint);
}
void ARangeGameMode::DustAt(FVector Pos,bool Brick,float Size)
{
    const int Limit=Profile==0?30:Profile==1?70:116;
    for(int I=0;I<(Size>1.3?16:Size>.8?11:4);I++){
        const int K=CloudCursor++%Limit;
        if(!Powder.IsValidIndex(K)){
            auto& New=Powder.AddDefaulted_GetRef();
            New.Plane=Detail(nullptr,Pos,{1,1,1},0x978878);
            auto* Mesh=New.Plane->GetStaticMeshComponent();
            Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
            Mesh->SetCastShadow(false);
            New.Mat=Mesh->CreateDynamicMaterialInstance(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_MasonryDust.M_MasonryDust")));
        }
        auto& C=Powder[K];C.Plane->SetActorHiddenInGame(true);
        double A=CloudCursor*2.39996;
        C.Pos=Pos;C.Drift=FVector(FMath::Cos(A),FMath::Sin(A),.4+.15*(I%5))*(120+I*33)*Size;
        C.Size=Size;C.Brick=Brick;C.Life=2.6f+Size*1.92f+.13f*I;C.Age=-.036f*I;
    }
}
void ARangeGameMode::DriftDust(float Dt)
{
    if(Powder.IsEmpty())return;
    const auto Eye=GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation();
    for(int I=0;I<Powder.Num();I++){
        auto& C=Powder[I];if(C.Life<=0||!C.Mat)continue;
        C.Age+=Dt;if(C.Age<0)continue;
        const float T=C.Age/C.Life;
        if(T>=1){C.Plane->SetActorHiddenInGame(true);C.Life=0;continue;}
        const auto Pos=C.Pos+C.Drift*(1-FMath::Exp(-C.Age*1.7))+FVector(32*C.Age,0,46*C.Age);
        const float Fade=FMath::Clamp(float((FVector::Dist(Eye,Pos)-40)/175),0.f,1.f);
        C.Plane->SetActorHiddenInGame(false);
        C.Plane->SetActorLocationAndRotation(Pos,FRotationMatrix::MakeFromZ(Eye-Pos).Rotator());
        C.Plane->SetActorScale3D(FVector((1.1+7.5*FMath::Sqrt(T))*C.Size));
        C.Mat->SetVectorParameterValue(TEXT("State"),FLinearColor(T,C.Brick?1:0,I*.127f));
        C.Mat->SetScalarParameterValue(TEXT("Fade"),.76f*Fade*FMath::Min(1.f,C.Age*7)*(1-T)*(1-T));
    }
}
void ARangeGameMode::TestStructure(float Dt)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    float Last=StructureClock;StructureClock+=FMath::Min(.04f,Dt);
    auto At=[&](float T){return Last<T&&StructureClock>=T;};
    FVector Eye=PC->GetPawn()->GetActorLocation();
    ShowFPS=true;
    if(StructureClock<1.3f)SightLine(Eye,(FVector(-1420,-8100,845)-Eye).GetSafeNormal(),At(1.f));
    if(At(.86f))FScreenshotRequest::RequestScreenshot(TEXT("Sight11.png"),true,false);
    if(At(2.28f)){HasSight=false;}
    if(At(2.68f))FScreenshotRequest::RequestScreenshot(TEXT("Dust11.png"),true,false);
    if(StructureClock>3.1f){
        FVector Look(-1420,-8100,845);
        FVector Close=Look+FVector(-180,1360,65);
        PC->GetPawn()->SetActorLocation(Close);PC->SetControlRotation((Look-Close).Rotation());
    }
    if(At(7.3f))FScreenshotRequest::RequestScreenshot(TEXT("Facade15.png"),true,false);
    if(StructureClock>7.7f){
        int Posts=0,Loose=0,Walls=0;
        for(int Id:ActiveHouses)for(auto& P:Houses[Id].Parts){
            if(P.Post())Posts++;else if(P.Column>=0)Walls++;
            if(P.Loose)Loose++;
        }
        UE_LOG(LogTemp,Display,TEXT("Facade coverage %.6f"),ClippedTrim/FMath::Max(SourceTrim,1.));
        bool Pass=SourceTrim>0&&FMath::Abs(ClippedTrim-SourceTrim)<SourceTrim*.001&&RangeM>5&&RangeM<150&&Posts&&Walls&&Loose&&CloudCursor>0;
        UE_LOG(LogTemp,Display,TEXT("WindowTest openings=%d cut=%.1f expected=%.1f"),WindowCount,OpenArea,WindowCount*142.*156.);
        Pass&=WindowCount>0&&FMath::Abs(OpenArea-WindowCount*142.*156.)<WindowCount*142.*156.*.015;
        FCityPart* TestPost=nullptr;
        for(int Id:ActiveHouses)for(auto& P:Houses[Id].Parts)if(P.Post()&&!P.Loose&&P.Integrity==1&&P.Level==0){TestPost=&P;break;}
        if(TestPost){
            auto* B=TestPost->Body;
            for(int N=1;N<=3&&TestPost->Body;N++){
                DamageHouse(B,TestPost->Center,FVector(0,-1,0));
                Pass&=N<3?!TestPost->Loose:TestPost->Loose;
            }
            Pass&=TestPost->Body==nullptr;
        }else Pass=false;
        UE_LOG(LogTemp,Display,TEXT("StructureTest %s range=%.1f posts=%d walls=%d loose=%d dust=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),RangeM,Posts,Walls,Loose,CloudCursor);
        FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
    }
}
