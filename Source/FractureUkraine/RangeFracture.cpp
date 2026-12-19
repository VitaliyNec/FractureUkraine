#include "RangeGameMode.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "Kismet/GameplayStatics.h"

namespace {
using FOutline=TArray<FVector2D>;
FOutline Bisect(const FOutline& Poly,FVector2D P,FVector2D Q)
{
    FOutline Out;
    const FVector2D Center=(P+Q)*.5, Axis=Q-P;
    for(int i=0;i<Poly.Num();i++){
        const FVector2D A=Poly[i],B=Poly[(i+1)%Poly.Num()];
        const double U=(A-Center)|Axis,V=(B-Center)|Axis;
        if(U<=0) Out.Add(A);
        if((U<=0)!=(V<=0)) Out.Add(A+(B-A)*(U/(U-V)));
    }
    return Out;
}
bool Contains(const FOutline& Poly,FVector2D P)
{
    for(int i=0;i<Poly.Num();i++)
        if(((Poly[(i+1)%Poly.Num()]-Poly[i])^(P-Poly[i]))<-.1) return false;
    return true;
}
FVector PostXY(int N){return FVector(N&1?370:-370,N&2?270:-270,0);}
}

void ARangeGameMode::Floor(int32 Level,FRandomStream& Random)
{
    FOutline Sites;
    for(int pass=0;pass<300 && Sites.Num()<19;pass++){
        FVector2D P(Random.FRandRange(-399,399),Random.FRandRange(-303,303));
        if(!Sites.ContainsByPredicate([&](FVector2D Q){return (Q-P).Size()<92;}))Sites.Add(P);
    }
    const int First=Pieces.Num();
    for(int N=0;N<Sites.Num();N++){
        FOutline Poly={{-420,-320},{420,-320},{420,320},{-420,320}};
        for(int K=0;K<Sites.Num();K++)if(N!=K)Poly=Bisect(Poly,Sites[N],Sites[K]);
        FVector2D Center(0,0);
        double Area=0;
        TArray<int32> Adj;
        for(int I=0;I<Poly.Num();I++){
            const auto A=Poly[I],B=Poly[(I+1)%Poly.Num()],Mid=(A+B)*.5;
            const double Cross=A^B;
            Center+=(A+B)*Cross;
            Area+=Cross*.5;
            for(int K=0;K<Sites.Num();K++)
                if(K!=N && (B-A).Size()>3 && FMath::Abs((Mid-Sites[K]).Size()-(Mid-Sites[N]).Size())<.001)
                    Adj.AddUnique(First+K);
        }
        Center/=6*Area;
        const FVector Pos(Center,315.+330*Level);
        auto* OwnerActor=GetWorld()->SpawnActor<AActor>();
        auto* M=NewObject<UProceduralMeshComponent>(OwnerActor);
        OwnerActor->SetRootComponent(M);
        M->SetMobility(EComponentMobility::Movable);
        M->bUseComplexAsSimpleCollision=false;
        M->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        M->RegisterComponent();
        M->SetWorldLocation(Pos);
        TArray<FVector> V,Normals,Hull;
        TArray<int32> Indices;
        auto Triangle=[&](FVector A,FVector B,FVector C){
            const int J=V.Num();
            V.Add(A);V.Add(C);V.Add(B);
            Indices.Append({J,J+1,J+2});
            const FVector Normal=((B-A)^(C-A)).GetSafeNormal();
            for(int k=0;k<3;k++)Normals.Add(Normal);
        };
        const FVector Up(0,0,15);
        for(int i=0;i<Poly.Num();i++){
            const FVector A((Poly[i]-Center)*.996,0),B((Poly[(i+1)%Poly.Num()]-Center)*.996,0);
            Hull.Add(A+Up);Hull.Add(A-Up);
            Triangle(Up,A+Up,B+Up); Triangle(-Up,B-Up,A-Up);
            Triangle(A-Up,B-Up,B+Up); Triangle(A-Up,B+Up,A+Up);
        }
        M->CreateMeshSection(0,V,Indices,Normals,TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        M->AddCollisionConvexMesh(Hull);
        M->SetMaterial(0,Paint(0xceccc0));
        M->SetMassOverrideInKg(NAME_None,Area*.072,true);
        Pieces.Add(FRangePiece{M,Level,-1,false,Pos,Poly,Adj});
    }
}

void ARangeGameMode::Rebuild(int32 Seed)
{
    for(auto* C:Ties)if(IsValid(C))C->DestroyComponent();
    Ties.Reset();
    for(auto& P:Pieces)if(IsValid(P.Mesh))P.Mesh->GetOwner()->Destroy();
    for(auto* D:Debris)if(IsValid(D))D->Destroy();
    Pieces.Reset();Debris.Reset();
    Pattern=Seed; DemoTime=-1; Shots=0; Flying=false; Cooldown=0; BlastAge=10;
    if(Tracer)Tracer->SetActorHiddenInGame(true);
    FRandomStream Random(Seed);
    for(int L=0;L<3;L++){
        for(int I=0;I<4;I++){
            const FVector Pos=PostXY(I)+FVector(0,0,150.+330*L);
            auto* A=Box(Pos,{60,60,300});
            auto* M=A->GetStaticMeshComponent();
            M->SetMaterial(0,Paint(0xd58a41));
            M->SetMassOverrideInKg(NAME_None,2592,true);
            for(int N=0;N<3;N++){
                auto* Band=NewObject<UStaticMeshComponent>(A);
                Band->SetMobility(EComponentMobility::Movable);
                Band->SetStaticMesh(Cube);
                Band->SetMaterial(0,Paint(N==1?0xffb226:0x32373a));
                Band->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Band->SetupAttachment(M);
                Band->SetRelativeLocation(FVector(0,0,-38+N*4));
                Band->SetRelativeScale3D(FVector(1.02,1.02,.04));
                Band->RegisterComponent();
            }
            Pieces.Add(FRangePiece{M,L,I,false,Pos,{},{}});
        }
        Floor(L,Random);
    }
    Status=TEXT("Полигон готов");
}

void ARangeGameMode::Release(int32 Index)
{
    auto& P=Pieces[Index];
    if(P.Loose||!IsValid(P.Mesh))return;
    P.Loose=true;
    P.Mesh->SetSimulatePhysics(true);
    P.Mesh->WakeAllRigidBodies();
}

void ARangeGameMode::Chip(const FTransform& Pose,FVector Kick)
{
    auto* D=Box(Pose.GetLocation(),Pose.GetScale3D()*100);
    D->SetActorRotation(Pose.GetRotation());
    auto* M=D->GetStaticMeshComponent();
    M->SetMaterial(0,Paint(0x978878));
    M->SetSimulatePhysics(true);
    M->SetPhysicsLinearVelocity(Kick);
    M->SetPhysicsAngularVelocityInDegrees(Kick*.72);
    Debris.Add(D);
}

// Follow connected pieces upward from the remaining supports. A strip of
// supports along only one edge cannot keep an entire storey suspended.
void ARangeGameMode::Collapse()
{
    TSet<int32> Falling;
    for(int L=0;L<3;L++){
        int Mask=0;
        for(int I=0;I<Pieces.Num();I++){
            auto& P=Pieces[I];
            if(P.Level!=L||P.Post<0||P.Loose)continue;
            const bool Supported=L==0||Pieces.ContainsByPredicate([&](const FRangePiece& Q){
                return Q.Level==L-1&&Q.Post<0&&!Q.Loose&&Contains(Q.Polygon,FVector2D(P.Origin));
            });
            if(Supported) Mask|=1<<P.Post;
            else {Release(I);Falling.Add(I);}
        }
        TSet<int32> Seen;
        for(int I=0;I<Pieces.Num();I++){
            if(Pieces[I].Level!=L||Pieces[I].Post>=0||Pieces[I].Loose||Seen.Contains(I))continue;
            TArray<int32> Group={I}; Seen.Add(I);
            int Under=0;
            for(int J=0;J<Group.Num();J++){
                const auto& P=Pieces[Group[J]];
                for(int K=0;K<4;K++)
                    if((Mask&(1<<K))&&Contains(P.Polygon,FVector2D(PostXY(K))))Under|=1<<K;
                for(int K:P.Neighbors)if(!Seen.Contains(K)&&!Pieces[K].Loose){
                    Group.Add(K);Seen.Add(K);
                }
            }
            if((Under&9)==9||(Under&6)==6)continue;
            for(int K:Group){Release(K);Falling.Add(K);}
        }
    }
    for(int I:Falling)for(int J:Pieces[I].Neighbors){
        if(J<=I||!Falling.Contains(J))continue;
        auto* A=Pieces[I].Mesh;
        auto* B=Pieces[J].Mesh;
        auto* Link=NewObject<UPhysicsConstraintComponent>(A->GetOwner());
        Link->RegisterComponent();
        Link->SetWorldLocation((A->GetComponentLocation()+B->GetComponentLocation())*.5);
        Link->SetDisableCollision(true);
        Link->SetAngularSwing1Limit(ACM_Limited,9);
        Link->SetAngularSwing2Limit(ACM_Limited,9);
        Link->SetAngularTwistLimit(ACM_Limited,8);
        Link->SetLinearBreakable(true,4800000.f);
        Link->SetAngularBreakable(true,68000000.f);
        Link->SetConstrainedComponents(A,NAME_None,B,NAME_None);
        Ties.Add(Link);
    }
}

void ARangeGameMode::Impact(UPrimitiveComponent* Hit,FVector Point,FVector Direction)
{
    const int I=Pieces.IndexOfByPredicate([Hit](const FRangePiece& P){return P.Mesh==Hit;});
    if(I==INDEX_NONE){Status=TEXT("Попадание вне каркаса");return;}
    auto& P=Pieces[I];
    if(P.Post>=0){
        const auto Transform=Hit->GetComponentTransform();
        const FVector Speed=Hit->GetPhysicsLinearVelocity();
        Hit->GetOwner()->Destroy(); P.Mesh=nullptr; P.Loose=true;
        for(int K=0;K<24;K++){
            const FVector Offset(K&1?15:-15,K&2?15:-15,(K/4-2.5)*50);
            const FVector Pos=Transform.GetLocation()+Transform.GetRotation().RotateVector(Offset);
            const FVector Push=(Pos-Point).GetSafeNormal()*130+Direction*170;
            Chip(FTransform(Transform.GetRotation(),Pos,{.275,.275,.465}),Speed+Push);
        }
        Status=TEXT("Колонна разрушена");
    }else{
        Release(I);
        Hit->AddImpulseAtLocation(Direction*Hit->GetMass()*235,Point);
        for(int K:P.Neighbors){
            auto& Q=Pieces[K];
            if(Q.Loose)continue;
            for(int N=0;N<Q.Polygon.Num();N++){
                const FVector2D A=Q.Polygon[N], B=Q.Polygon[(N+1)%Q.Polygon.Num()];
                if(!Contains(P.Polygon,(A+B)*.5))continue;
                const FVector Along=FVector(B-A,0).GetSafeNormal();
                const FVector Across(Along.Y,-Along.X,0);
                for(int J=1;J<=3;J++){
                    auto* Rod=NewObject<UStaticMeshComponent>(Q.Mesh->GetOwner());
                    Rod->SetStaticMesh(Cube);
                    Rod->SetMaterial(0,Paint(0x7e4026));
                    Rod->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Rod->SetupAttachment(Q.Mesh);
                    Rod->SetRelativeLocation(FVector(A+(B-A)*(J*.25),Q.Origin.Z-4)-Q.Origin+Across*7);
                    Rod->SetRelativeRotation(Across.Rotation()+FRotator(-6*J,0,0));
                    Rod->SetRelativeScale3D({.34,.023,.023});
                    Rod->RegisterComponent();
                }
            }
        }
        Status=TEXT("Пролом в перекрытии");
    }
    Collapse();
    UE_LOG(LogTemp,Display,TEXT("Range impact: level=%d post=%d debris=%d"),P.Level,P.Post,Debris.Num());
}

void ARangeGameMode::SaveState()
{
    auto* S=NewObject<URangeSave>();
    S->Seed=Pattern;
    for(int I=0;I<Pieces.Num();I++){
        const auto& P=Pieces[I];
        if(P.Loose)S->Released.Add(I);
        S->Poses.Add(P.Mesh?P.Mesh->GetComponentTransform():FTransform(FQuat::Identity,FVector::ZeroVector,FVector::ZeroVector));
    }
    for(auto* D:Debris)S->Rubble.Add(D->GetActorTransform());
    Status=UGameplayStatics::SaveGameToSlot(S,TEXT("FractureRange_v2"),0)?TEXT("Сохранено"):TEXT("Ошибка записи");
}
void ARangeGameMode::LoadState()
{
    auto* S=Cast<URangeSave>(UGameplayStatics::LoadGameFromSlot(TEXT("FractureRange_v2"),0));
    if(!S){Status=TEXT("Нет сохранения");return;}
    Rebuild(S->Seed);
    for(int I:S->Released)if(Pieces.IsValidIndex(I)&&S->Poses.IsValidIndex(I)){
        auto& P=Pieces[I];
        if(S->Poses[I].GetScale3D().IsNearlyZero()){
            P.Mesh->GetOwner()->Destroy();P.Mesh=nullptr;P.Loose=true;
        }else{
            P.Mesh->SetWorldTransform(S->Poses[I]);Release(I);
        }
    }
    for(const auto& T:S->Rubble)Chip(T,FVector::ZeroVector);
    Status=TEXT("Загружено");
}
