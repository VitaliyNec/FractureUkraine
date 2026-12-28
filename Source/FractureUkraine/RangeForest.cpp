#include "RangeGameMode.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryReader.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"

namespace RangeForest
{
constexpr int Size=10;
UProceduralMeshComponent* Create(UWorld* W,FVector P)
{
    auto* A=W->SpawnActor<AActor>();
    auto* M=NewObject<UProceduralMeshComponent>(A);
    A->SetRootComponent(M);
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetMobility(EComponentMobility::Movable);
    M->RegisterComponent();
    M->SetWorldLocation(P);
    return M;
}
}
void ARangeGameMode::LoadForest()
{
    TArray<uint8> Bytes;
    if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("City/Forest.bin"))))return;
    FMemoryReader Reader(Bytes);
    auto Read=[&](){float A=0;Reader<<A;return double(A);};
    auto Vector=[&](){double X=Read(),Y=Read(),Z=Read();return FVector(X,Y,Z)*100;};
    while(Reader.TotalSize()-Reader.Tell()>=12){
        const double X=Read(),Y=Read();
        const int Signed=int(Read());const int Count=FMath::Abs(Signed);
        if(Count<=0||Count>20000||Reader.TotalSize()-Reader.Tell()<Count*40LL)break;
        auto& Tree=Trees.AddDefaulted_GetRef();
        Tree.Foot=FVector(X*100,Y*100,-29);
        Tree.Pole=Signed<0;
        double High=0;
        Tree.Faces.Reserve(Count);
        for(int I=0;I<Count;I++){
            FCityFace F;
            F.Paint=uint32(Read());F.Edge=0;
            F.A=Vector();F.B=Vector();F.C=Vector();
            High=FMath::Max(High,FMath::Max3(F.A.Z,F.B.Z,F.C.Z));
            Tree.Faces.Add(F);
        }

        Tree.Length=Tree.Pole?High:High*.68;
        Tree.Radius=Tree.Pole?10.:FMath::Clamp(High*.021,13.,27.);
    }
    auto Key=[](const FCityTree& T){return FMath::FloorToInt(T.Foot.X/8500.)*512+FMath::FloorToInt(T.Foot.Y/8500.);};
    Trees.Sort([&](const FCityTree& A,const FCityTree& B){return Key(A)<Key(B);});
    for(int I=0;I<Trees.Num();I++)if(!Trees[I].Pole){
        auto& T=Trees[I];T.Original=T.Length;
        constexpr double Heights[]={1.41,.82,.62,1.12,1.};
        T.Length*=Heights[I%5];
    }
    for(int I=0;I<Trees.Num();I++)TreeCells.Add(FIntPoint(FMath::FloorToInt(Trees[I].Foot.X/4000),FMath::FloorToInt(Trees[I].Foot.Y/4000)),I);
    Species.Reset();
    for(int I=0;I<Trees.Num()&&Species.Num()<15;I++)if(Trees[I].Faces.Num()>1500)Species.Add(I);
    for(int I=0;I<Trees.Num();I+=RangeForest::Size){
        auto* M=RangeForest::Create(GetWorld(),FVector::ZeroVector);
        ForestGroups.Add(M);
        RenderTrees(M,I,I+RangeForest::Size,FVector::ZeroVector);
    }
    UE_LOG(LogTemp,Display,TEXT("Forest ready %d"),Trees.Num());
}

void ARangeGameMode::RenderTrees(UProceduralMeshComponent* M,int First,int Last,FVector Pivot)
{
    struct FSurface { TArray<FVector> V,N; TArray<int32> I; TArray<FVector2D> UV; };
    TMap<uint32,FSurface> Groups;
    M->ClearAllMeshSections();
    for(int I=First;I<FMath::Min(Last,Trees.Num());I++){
        const auto& Tree=Trees[I];
        if(Tree.Fallen&&Tree.Fallen!=M)continue;
        const auto& Source=Tree.Detailed&&!Species.IsEmpty()?Trees[Species[I%Species.Num()]]:Tree;
        auto MapPoint=[&](FVector P){
            if(Tree.Pole)return P-Pivot;
            FVector V=(P-Source.Foot)*(Tree.Original/Source.Original);
            const double H=V.Z/FMath::Max(1.,Tree.Length);
            // Slender poplars, spreading crowns and shorter round fruit trees.
            switch(I%5){
                case 0:V*=FVector(.48,.48,1.41);break;
                case 1:V*=FVector(1.,1.,.82);break;
                case 2:V*=FVector(.7,.7,.62);break;
                case 3:V*=FVector(.8,.8,1.12);V.X+=30*H*H;break;
            }
            return Tree.Foot-Pivot+V;
        };
        for(const auto& F:Source.Faces){
            auto& S=Groups.FindOrAdd(!Tree.Pole&&I%5==3&&F.Paint==0x4a3b2c?0xb2aba0:F.Paint);
            const int Id=S.V.Num();
            S.I.Append({Id,Id+1,Id+2});
            S.V.Append({MapPoint(F.A),MapPoint(F.B),MapPoint(F.C)});
            const auto N=((F.C-F.A)^(F.B-F.A)).GetSafeNormal();
            S.N.Append({N,N,N});
            S.UV.Emplace(-1,0);S.UV.Emplace(0,1);S.UV.Emplace(1,0);
        }
    }
    int Index=0;
    for(auto& G:Groups){
        auto& S=G.Value;
        M->CreateMeshSection(Index,S.V,S.I,S.N,S.UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        M->SetMaterial(Index++,Paint(G.Key));
    }
}

void ARangeGameMode::FellTrees(FVector Position,FRotator Rotation,float Step,bool Rival)
{
    const FVector Forward=Rotation.Vector();
    TSet<int> Changed;
    for(int X=FMath::FloorToInt((Position.X-400)/4000);X<=FMath::FloorToInt((Position.X+400)/4000);X++)
    for(int Y=FMath::FloorToInt((Position.Y-400)/4000);Y<=FMath::FloorToInt((Position.Y+400)/4000);Y++)
    for(auto It=TreeCells.CreateConstKeyIterator(FIntPoint(X,Y));It;++It){
        int I=It.Value();
        auto& T=Trees[I];
        if(T.Fallen||FVector::DistSquared2D(Position,T.Foot)>160000.)continue;
        const FVector Local=Rotation.UnrotateVector(T.Foot-Position);
        if(FMath::Abs(Local.X)>310||FMath::Abs(Local.Y)>191)continue;
        const auto Push=(Forward*Step+(T.Foot-Position).GetSafeNormal2D()*.48).GetSafeNormal2D();
        T.Axis=FVector::UpVector^Push;
        auto& Speed=Rival?RivalSpeed:DriveSpeed;
        T.Rate=1.4+FMath::Abs(Speed)*.0036;
        if(T.Pole){PoleHits++;Speed*=.68f;}else Speed*=.84f;T.Angle=0;
        T.Fallen=RangeForest::Create(GetWorld(),T.Foot);
        RenderTrees(T.Fallen,I,I+1,T.Foot);
        Changed.Add(I/RangeForest::Size);
        FallenTrees.Add(I);
        Crushed++;
        Cue(T.Pole?5:4,.67f);
        if(!Rival)Status=T.Pole?TEXT("Фонарь сбит"):TEXT("Дерево повалено");
    }
    for(int I:Changed)RenderTrees(ForestGroups[I],I*RangeForest::Size,(I+1)*RangeForest::Size,FVector::ZeroVector);
}

void ARangeGameMode::UpdateTrees(float Dt)
{
    LodTimer-=Dt;
    if(LodTimer<=0&&TreeQueue.IsEmpty()){
        LodTimer=.32f;
        const auto Eye=GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation();
        TSet<int> Changed;
        for(int I=0;I<Trees.Num();I++){
            auto& T=Trees[I];
            if(T.Pole||T.Fallen||T.Faces.Num()>50)continue;
            const bool Near=FVector::DistSquared(Eye,T.Foot)<FMath::Square((Profile==0?6500.:Profile==1?9900.:14500.)+(T.Detailed?2000.:0.));
            if(T.Detailed!=Near){
                int Batch=I/RangeForest::Size;
                Changed.Add(Batch);T.Detailed=Near;
            }
        }
        TreeQueue=Changed.Array();
        TreeQueue.Sort([&](int A,int B){return FVector::DistSquared(Eye,Trees[A*RangeForest::Size].Foot)>FVector::DistSquared(Eye,Trees[B*RangeForest::Size].Foot);});
    }
    if(!TreeQueue.IsEmpty()){
        int G=TreeQueue.Pop(EAllowShrinking::No);
        RenderTrees(ForestGroups[G],G*RangeForest::Size,(G+1)*RangeForest::Size,FVector::ZeroVector);
    }
    for(int I:FallenTrees){
        auto& T=Trees[I];
        const double Limit=T.Pole?1.564:1.523;
        if(T.Angle>=Limit)continue;
        T.Rate+=Dt*2.05*FMath::Sin(T.Angle+.08);
        T.Angle=FMath::Min(Limit,T.Angle+Dt*T.Rate);
        T.Fallen->SetWorldLocation(T.Foot+FVector(0,0,T.Radius*FMath::Sin(T.Angle)));
        T.Fallen->SetWorldRotation(FQuat(T.Axis,T.Angle));
    }
}

void ARangeGameMode::ShotTree(int I,FVector Push)
{
    auto& T=Trees[I];
    if(T.Fallen)return;
    T.Axis=FVector::UpVector^Push.GetSafeNormal2D();
    if(T.Axis.IsNearlyZero())T.Axis=FVector::RightVector;
    T.Rate=T.Pole?2.7:1.95;T.Angle=0;
    T.Fallen=RangeForest::Create(GetWorld(),T.Foot);
    RenderTrees(T.Fallen,I,I+1,T.Foot);
    FallenTrees.Add(I);
    int G=I/RangeForest::Size;
    RenderTrees(ForestGroups[G],G*RangeForest::Size,(G+1)*RangeForest::Size,FVector::ZeroVector);
    Cue(T.Pole?5:4,.8f);
}
void ARangeGameMode::RestoreTrees()
{
    TSet<int> Changed;
    for(int I:FallenTrees){
        auto& T=Trees[I];
        T.Fallen->GetOwner()->Destroy();T.Fallen=nullptr;Changed.Add(I/RangeForest::Size);
    }
    for(int I:Changed)RenderTrees(ForestGroups[I],I*RangeForest::Size,(I+1)*RangeForest::Size,FVector::ZeroVector);
    FallenTrees.Reset();PoleHits=0;Crushed=0;Breaches=0;
}
