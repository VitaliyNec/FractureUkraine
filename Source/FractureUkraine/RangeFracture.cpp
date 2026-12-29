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
    P.Mesh->ComponentTags.Add(TEXT("Rubble"));P.Mesh->SetSimulatePhysics(true);
    P.Mesh->WakeAllRigidBodies();
}

void ARangeGameMode::Chip(const FTransform& Pose,FVector Kick)
{
    auto* D=Box(Pose.GetLocation(),Pose.GetScale3D()*100);
    D->SetActorRotation(Pose.GetRotation());
    auto* M=D->GetStaticMeshComponent();
    M->SetMaterial(0,Paint(0x978878));
    M->ComponentTags.Add(TEXT("Rubble"));M->SetSimulatePhysics(true);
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
    if(HitCar(Hit,Direction)||StrikeSteel(Hit,Point,Direction)||DamageHouse(Hit,Point,Direction))return;
    const int I=Pieces.IndexOfByPredicate([Hit](const FRangePiece& P){return P.Mesh==Hit;});
    if(I==INDEX_NONE){Status=TEXT("Попадание вне каркаса");return;}
    Cue(3,.5f);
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

void ARangeGameMode::BreakFallingSlabs()
{
    const bool CanSplit=CityChips.Num()<=BudgetChips()*.78;
    int Budget=3;
    for(int I=DustSamples.Num()-1;I>=0;I--){
        auto& Item=DustSamples[I];
        auto* Mesh=Item.Piece.Get();
        if(!Mesh||!Mesh->IsAnyRigidBodyAwake()){DustSamples.RemoveAtSwap(I);continue;}
        double Down=-Mesh->GetPhysicsLinearVelocity().Z;
        if(Item.Previous>430&&Item.Previous-Down>305){
            if(Budget>0){
                DustAt(Mesh->GetComponentLocation(),Item.Brick,FMath::Clamp(float(Item.Previous*.001),.86f,1.32f));
                Budget--;
            }
            DustSamples.RemoveAtSwap(I);
        }else Item.Previous=Down;
    }
    for(int Id:ActiveHouses)for(auto& Part:Houses[Id].Parts){
        if(!Part.Loose||!Part.Body||Part.LastFall<0)continue;
        const FVector Speed=Part.Body->GetPhysicsLinearVelocity();
        const double Fall=FMath::Max(0.,-Speed.Z);
        if(Part.LastFall>370&&Part.LastFall-Fall>275&&Budget>0){
            const FVector ImpactPoint=Part.Body->GetComponentLocation()-FVector(0,0,Part.Body->Bounds.BoxExtent.Z);
            DustAt(ImpactPoint,Part.Brick(),FMath::Clamp(float(Part.LastFall/650.),1.35f,2.15f));
            if(!CanSplit){Part.LastFall=Fall;--Budget;continue;}
            FRandomStream R(Id+CityChips.Num()*19);
            FracturePart(Part,ImpactPoint,FVector(0,0,24),R,R.RandRange(7,14));
            --Budget;
        }else Part.LastFall=Fall;
    }
}

void ARangeGameMode::FracturePart(FCityPart& P,FVector Point,FVector Kick,FRandomStream& Random,int Count)
{
    if(!P.Body||P.Outline.Num()<3)return;
    if(Profile==0)Count=FMath::Max(4,Count*2/3);
    const auto Pose=P.Body->GetComponentTransform();
    const FVector N=P.Extrusion.GetSafeNormal();
    const FVector U=(P.Outline[1]-P.Outline[0]).GetSafeNormal();
    const FVector V=N^U;
    auto Project=[&](FVector X){return FVector2D(X|U,X|V);};
    auto Lift=[&](FVector2D Q){return Pose.TransformPosition(U*Q.X+V*Q.Y);};
    const FVector E=Pose.TransformVectorNoScale(P.Extrusion);
    FOutline Border,Sites;
    FBox2D Bounds(ForceInit);
    for(auto X:P.Outline){const auto Q=Project(X);Border.Add(Q);Bounds+=Q;}
    const FVector2D Focus=Project(Pose.InverseTransformPosition(Point));
    for(int K=0;K<Count*24&&Sites.Num()<Count;K++){
        FVector2D Q(Random.FRandRange(Bounds.Min.X,Bounds.Max.X),Random.FRandRange(Bounds.Min.Y,Bounds.Max.Y));
        if(K%3==1)Q=Q*.34+Focus*.66;
        if(Count>24&&K%3==2)Q=Focus+FVector2D(Random.FRandRange(-43,43),Random.FRandRange(-43,43));
        if(!Contains(Border,Q))continue;
        bool Close=false;
        for(auto A:Sites)if((Q-A).SizeSquared()<64)Close=true;
        if(!Close)Sites.Add(Q);
    }
    if(!Sites.Num())Sites.Add(FVector2D::ZeroVector);
    const auto Inherited=P.Body->GetPhysicsLinearVelocity();
    HouseBodies.Remove(P.Body);
    P.Body->GetOwner()->Destroy();P.Body=nullptr;P.Loose=true;
    for(int I=0;I<Sites.Num();I++){
        for(int Patch=0;Patch<FMath::Max(1,P.Solids.Num());Patch++){
        FOutline Cell;
        if(P.Solids.IsEmpty())Cell=Border;
        else for(auto X:P.Solids[Patch])Cell.Add(Project(X));
        for(int J=0;J<Sites.Num()&&Cell.Num()>=3;J++)
            if(I!=J)Cell=Bisect(Cell,Sites[I],Sites[J]);
        if(Cell.Num()<3)continue;
        FVector2D Mid=FVector2D::ZeroVector;
        for(auto Q:Cell)Mid+=Q;
        Mid/=Cell.Num();
        const auto Center=Lift(Mid);
        TArray<FVector> Points,Normals,Hull;
        TArray<int32> Indices;
        auto Face=[&](FVector A,FVector B,FVector C){
            const int Base=Points.Num();
            const FVector Normal=((C-A)^(B-A)).GetSafeNormal();
            Points.Append({A,B,C});Normals.Append({Normal,Normal,Normal});Indices.Append({Base,Base+1,Base+2});
        };
        double Area=0;
        TArray<FVector> Ridge;
        for(auto Q:Cell){
            const FVector Local=Lift(Q)-Center;
            Ridge.Add(Local*Random.FRandRange(.79f,.985f)+E*Random.FRandRange(-.52f,.52f));
        }
        for(int K=0;K<Cell.Num();K++){
            const FVector A=(Lift(Cell[K])-Center)*.988,B=(Lift(Cell[(K+1)%Cell.Num()])-Center)*.988;
            Area+=(A^B).Size()*.5;
            Hull.Add(A+E);Hull.Add(A-E);
            Face(E,B+E,A+E);Face(-E,A-E,B-E);
        }
        if(Area<24)continue;
        const int Skin=Points.Num();
        for(int K=0;K<Cell.Num();K++){
            int J=(K+1)%Cell.Num();
            FVector A=Hull[K*2],B=Hull[J*2],C=Hull[J*2+1],D=Hull[K*2+1];
            Face(D,Ridge[K],Ridge[J]);Face(D,Ridge[J],C);
            Face(Ridge[K],A,B);Face(Ridge[K],B,Ridge[J]);
        }
        auto* OwnerActor=GetWorld()->SpawnActor<AActor>();
        auto* M=NewObject<UProceduralMeshComponent>(OwnerActor);
        OwnerActor->SetRootComponent(M);
        M->SetMobility(EComponentMobility::Movable);
        M->bUseComplexAsSimpleCollision=false;
        M->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        M->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
        M->SetCollisionResponseToChannel(ECC_Vehicle,ECR_Ignore);
        M->SetWorldLocation(Center);
        auto Section=[&](int Slot,int Begin,int End,uint32 Color){
            TArray<FVector> Vtx,Nrm;TArray<int> Idx;
            Vtx.Append(Points.GetData()+Begin,End-Begin);Nrm.Append(Normals.GetData()+Begin,End-Begin);
            for(int J=Begin;J<End;J++)Idx.Add(J-Begin);
            M->CreateMeshSection(Slot,Vtx,Idx,Nrm,{},{},{},false);M->SetMaterial(Slot,Paint(Color));
        };
        Section(0,0,Skin,P.Tint);
        Section(1,Skin,Points.Num(),P.Brick()?0x865549:P.Post()?0x8a8982:0x978878);
        M->AddCollisionConvexMesh(Hull);
        M->RegisterComponent();
        M->SetMassOverrideInKg(NAME_None,FMath::Clamp(Area*E.Size()*.0046,4.,25000.),true);
        M->ComponentTags.Add(TEXT("Rubble"));M->SetSimulatePhysics(true);
        const double Scatter=FMath::Clamp(43./FMath::Sqrt(Area),.41,1.8);
        M->SetAngularDamping(.58f);
        M->SetPhysicsLinearVelocity(Inherited+Kick*.78+((Center-Point).GetSafeNormal()*Random.FRandRange(65,168)+Random.VRand()*48)*Scatter);
        M->SetPhysicsAngularVelocityInDegrees(Random.VRand()*Random.FRandRange(50,206)*Scatter);
        if(!P.Brick()&&Area>(P.Post()?510:2100)&&I%3==0&&Bars.Num()<BudgetChips()/2){
            // Bent, exposed reinforcement follows the shard in its local space.
            FVector End=(Hull[0]+Hull[1])*.5;
            FVector Tangent=End.GetSafeNormal();
            FVector Tip=End+Tangent*Random.FRandRange(18,46);
            auto Rod=[&](FVector A,FVector B){
                auto* Bar=Detail(M,(A+B)*.5,{2.3,2.3,(B-A).Size()},0x614534,true);
                Bar->SetActorRelativeRotation(FRotationMatrix::MakeFromZ(B-A).Rotator());
                Bars.Add(Bar);
            };
            Rod(End-Tangent*6,Tip);
            Rod(Tip,Tip+Tangent*13+E.GetSafeNormal()*Random.FRandRange(-17,17));
        }
        if(I%8==0&&DustSamples.Num()<64)DustSamples.Add(FDebrisSample{M,0,P.Brick()});
        CityChips.Add(OwnerActor);
        }
    }
}
