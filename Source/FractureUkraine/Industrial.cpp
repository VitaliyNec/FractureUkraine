#include "RangeGameMode.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryReader.h"
#include "UnrealClient.h"

void ARangeGameMode::FormSteel(FSteelMember& B,FVector Bend)
{
    auto* M=B.Body;
    const int D=B.Axis>=0?B.Axis:B.Size.X>=B.Size.Y&&B.Size.X>=B.Size.Z?0:B.Size.Y>B.Size.Z?1:2;
    const int U=(D+1)%3,V=(D+2)%3,N=B.Axis<0?4:16;
    const int Rows=Bend.IsNearlyZero()?1:8;
    Bend[D]=0;
    TArray<FVector> P,Normals,Hull;
    TArray<int32> Ind;
    auto Vertex=[&](int J,int K){
        double T=double(J)/Rows,Angle=2*PI*K/N;
        FVector X=Bend*FMath::Sin(T*PI);
        X[D]+=(T-.5)*B.Size[D];
        if(B.Axis<0){
            X[U]+=(K==1||K==2?.5:-.5)*B.Size[U];
            X[V]+=(K>=2?.5:-.5)*B.Size[V];
        }else{
            const double R=FMath::Lerp(B.Size[U]*.5,B.Tip,T);
            X[U]+=R*FMath::Cos(Angle);X[V]+=R*FMath::Sin(Angle);
        }
        return X;
    };
    auto Tri=[&](FVector A,FVector Y,FVector C){
        const int I=P.Num();
        FVector Normal=((C-A)^(Y-A)).GetSafeNormal();
        P.Append({A,Y,C});Normals.Append({Normal,Normal,Normal});Ind.Append({I,I+1,I+2});
    };
    for(int J=0;J<Rows;J++){
        TArray<FVector> Convex;
        for(int K=0;K<N;K++){
            int L=(K+1)%N;
            auto A=Vertex(J,K),Y=Vertex(J+1,K),C=Vertex(J+1,L),E=Vertex(J,L);
            Tri(A,Y,C);Tri(A,C,E);
            if(K>0&&L){if(!J)Tri(Vertex(0,0),A,E);if(J==Rows-1)Tri(Vertex(Rows,0),C,Y);}
            Convex.Add(A*.978);Convex.Add(Y*.978);
        }
        M->AddCollisionConvexMesh(Convex);
    }
    M->CreateMeshSection(0,P,Ind,Normals,{},{},{},false);M->SetMaterial(0,Paint(B.Color));
    M->SetMassOverrideInKg(NAME_None,FMath::Clamp(B.Size.X*B.Size.Y*B.Size.Z*.00034,45.,42000.),true);
}
void ARangeGameMode::BuildSteel()
{
    for(auto& B:Steel)if(IsValid(B.Body))B.Body->GetOwner()->Destroy();
    Steel.Reset();Tipping.Reset();Toppled=BentCount=0;
    TArray<uint8> Data;
    if(!FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectContentDir()/TEXT("City/Steel.bin"))))return;
    FMemoryReader Reader(Data);
    auto Read=[&](){float X;Reader<<X;return double(X);};
    while(Reader.TotalSize()-Reader.Tell()>=36){
        auto& B=Steel.AddDefaulted_GetRef();
        for(int I=0;I<3;I++)B.Base[I]=Read()*100;
        for(int I=0;I<3;I++)B.Size[I]=Read()*100;
        B.Color=uint32(Read());B.Axis=int(Read());B.Tip=Read()*100;
        int Line=FMath::RoundToInt((B.Base.Y-275800)/11000.);
        if(FMath::Abs(B.Base.Y-(275800+11000*Line))<60&&
          (FMath::Abs(B.Base.X+34600)<550||FMath::Abs(B.Base.X+15500)<550)&&
          (B.Axis==2||B.Size.Z>5000))B.Stack=Line*2+(B.Base.X>-25000);
        for(int I=Houses.Num()-1;I>=0;I--)if(Houses[I].Bounds.IsInsideXY(B.Base)){B.House=I;break;}
        auto* A=GetWorld()->SpawnActor<AActor>();
        auto* M=NewObject<UProceduralMeshComponent>(A);
        B.Body=M;A->SetRootComponent(M);M->SetMobility(EComponentMobility::Movable);
        M->bUseComplexAsSimpleCollision=false;M->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        M->RegisterComponent();M->SetWorldLocation(B.Base);
        FormSteel(B,FVector::ZeroVector);
    }
}
void ARangeGameMode::DropSteel(FSteelMember& B,FVector Push)
{
    auto* M=B.Body;
    B.Free=true;
    M->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    M->SetCollisionResponseToChannel(ECC_Vehicle,ECR_Ignore);
    M->ComponentTags.AddUnique(TEXT("Rubble"));
    M->SetAngularDamping(.84f);M->SetSimulatePhysics(true);
    M->SetPhysicsLinearVelocity(Push.GetClampedToMaxSize(2400));
    M->SetPhysicsAngularVelocityInDegrees((FVector::UpVector^Push.GetSafeNormal2D())*38);
}
bool ARangeGameMode::StrikeSteel(UPrimitiveComponent* Hit,FVector At,FVector Push)
{
    auto* Target=Steel.FindByPredicate([&](auto& B){return B.Body==Hit;});
    if(!Target)return false;
    Cue(5,.87f);
    if(Target->Free){if(Hit->IsSimulatingPhysics())Hit->AddImpulse(Push*255,NAME_None,true);return true;}
    auto Dir=Push.GetSafeNormal2D();
    if(Dir.IsNearlyZero())Dir=FVector(1,0,0);
    if(Target->Stack>=0){
        // Start from the axis of the stack even when the ladder is struck.
        auto& F=Tipping.AddDefaulted_GetRef();
        F.Pivot=Target->Base-FVector(0,0,Target->Size.Z*.5);
        F.Pivot.X=Target->Stack%2?-15500:-34600;
        F.Pivot.Y=275800+11000*(Target->Stack/2);
        F.Axis=FVector::UpVector^Dir;
        for(int I=0;I<Steel.Num();I++){
            auto& B=Steel[I];
            if(B.Stack!=Target->Stack||B.Free||B.Base.Z+B.Size.Z*.5<F.Pivot.Z+1)continue;
            F.Length=FMath::Max(F.Length,B.Base.Z+B.Size.Z*.5-F.Pivot.Z);
            F.Ids.Add(I);B.Free=true;B.Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
        Status=TEXT("Обрушение трубы");
    }else{
        const bool Bridge=Target->Base.Z<=1500&&Target->Base.X>=-30300&&Target->Base.X<=-19800;
        for(auto& B:Steel){
            if(B.Free||B.Stack>=0)continue;
            if(Bridge&&B.Base.Z<=1500&&FMath::Abs(B.Base.Y-Target->Base.Y)<650&&B.Size.X<100){
                DropSteel(B,Dir*65);continue;
            }
            if(&B!=Target&&B.Body->Bounds.GetBox().ComputeSquaredDistanceToPoint(At)>FMath::Square(570.))continue;
            FVector Flex=(Dir+FVector(0,0,-1.3))*FMath::Clamp(B.Size.GetMax()*.12,24.,370.);
            if(B.Size.Z==B.Size.GetMax())Flex.Z=0;
            B.Body->ClearCollisionConvexMeshes();FormSteel(B,Flex);B.Bent=true;BentCount++;
            DropSteel(B,Dir*137);
        }
        Status=TEXT("Деформация металла");
    }
    return true;
}
void ARangeGameMode::StepSteel(float Dt)
{
    // The remaining chimney rotates about the fractured edge until first contact.
    for(int I=Tipping.Num()-1;I>=0;I--){
        auto& F=Tipping[I];
        auto Old=FQuat(F.Axis,F.Angle);
        F.Speed+=Dt*1.5*980/FMath::Max(120.,F.Length)*FMath::Sin(F.Angle+.055);
        F.Angle+=Dt*F.Speed;
        auto Rot=FQuat(F.Axis,F.Angle);
        bool Stop=F.Angle>1.53;
        FHitResult Contact;
        for(int K:F.Ids){
            auto& B=Steel[K];
            auto Local=B.Base-F.Pivot;
            auto Next=F.Pivot+Rot.RotateVector(Local);
            if(!Stop&&Local.Z>600&&GetWorld()->LineTraceSingleByChannel(Contact,F.Pivot+Old.RotateVector(Local),Next,ECC_Visibility))Stop=true;
            B.Body->SetWorldLocationAndRotation(Next,Rot);
        }
        if(Stop){
            FVector TravelDir=F.Axis^FVector::UpVector;
            for(int K:F.Ids){
                auto& B=Steel[K];
                DropSteel(B,(F.Axis^(B.Body->GetComponentLocation()-F.Pivot))*F.Speed);
            }
            Tipping.RemoveAtSwap(I);Toppled++;Cue(3,.82f);
            if(Contact.bBlockingHit)Impact(Contact.GetComponent(),Contact.ImpactPoint,TravelDir);
        }
    }
    if(ActiveHouses.IsEmpty())return;
    for(auto& B:Steel){
        if(B.Free||B.House<0||!ActiveHouses.Contains(B.House))continue;
        auto& H=Houses[B.House];
        bool Held=false;
        for(auto& P:H.Parts)if(!P.Loose&&P.Level==H.Levels-1&&P.Body&&P.Column<0&&
          P.Body->Bounds.GetBox().ExpandBy(65).IsInsideXY(B.Base)){Held=true;break;}
        if(!Held){
            if(B.Stack>=0)StrikeSteel(B.Body,B.Base,(WorksPoint-B.Base).GetSafeNormal2D());
            else DropSteel(B,FVector(0,0,-50));
        }
    }
}
void ARangeGameMode::TestIndustry(float Dt)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto Eye=FVector(-24400,261900,7100);
    PC->GetPawn()->SetActorLocation(Eye);PC->SetControlRotation((FVector(-31400,276000,4210)-Eye).Rotation());
    float Last=IndustryClock;IndustryClock+=Dt;
    auto Cross=[&](float T){return Last<T&&IndustryClock>=T;};
    if(Cross(.25f))Fire({-34600,275800,3200});
    if(Cross(1.65f))Fire({-25100,275800,1200});
    if(Cross(2.9f))FScreenshotRequest::RequestScreenshot(TEXT("Chimney10.png"),true,false);
    if(Cross(3.1f))Fire({-30000,274500,850});
    if(Cross(5.2f))FScreenshotRequest::RequestScreenshot(TEXT("Metal10.png"),true,false);
    if(IndustryClock>8){
        bool Ok=Toppled>0&&BentCount>0&&Bars.Num()>0&&CityChips.Num()>0;
        UE_LOG(LogTemp,Display,TEXT("IndustryTest %s down=%d bent=%d bars=%d chips=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),Toppled,BentCount,Bars.Num(),CityChips.Num());
        ResetCity();FPlatformMisc::RequestExitWithStatus(false,Ok&&Tipping.IsEmpty()&&Bars.IsEmpty()?0:1);
    }
}
