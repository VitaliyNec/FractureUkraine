#include "RangeGameMode.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryReader.h"
#include "UnrealClient.h"
#include "Misc/ScopeExit.h"

namespace CityMesh
{
// Subtract one glazing rectangle from a set of convex wall polygons.
using FPatch=TArray<FVector>;
static void CutOpening(TArray<FPatch>& Cells,FVector Along,const FBox2D& Hole)
{
    TArray<FPatch> Next;
    for(auto& Cell:Cells){
        FBox2D Bounds(ForceInit);
        for(auto P:Cell)Bounds+=FVector2D(P|Along,P.Z);
        if(!Bounds.Intersect(Hole)){Next.Add(MoveTemp(Cell));continue;}
        for(int Side=0;Side<4&&Cell.Num()>=3;Side++){
            auto Distance=[&](FVector P){
                if(Side==0)return P.Z-Hole.Min.Y;
                if(Side==1)return Hole.Max.Y-P.Z;
                if(Side==2)return (P|Along)-Hole.Min.X;
                return Hole.Max.X-(P|Along);
            };
            FPatch Inside,Outside;
            auto A=Cell.Last();double DA=Distance(A);
            for(auto B:Cell){
                double DB=Distance(B);
                if((DA<0)!=(DB<0)){
                    FVector X=A+(B-A)*(DA/(DA-DB));
                    Inside.AddUnique(X);Outside.AddUnique(X);
                }
                (DB<0?Outside:Inside).AddUnique(B);A=B;DA=DB;
            }
            if(Outside.Num()>=3)Next.Add(MoveTemp(Outside));
            Cell=MoveTemp(Inside);
        }
    }
    Cells=MoveTemp(Next);
}
constexpr int BatchSize=24;
struct FTriangles
{
    TArray<FVector> Vertices,Normals;
    TArray<int32> Indices;
    void Add(FVector A,FVector B,FVector C)
    {
        const FVector N=((C-A)^(B-A)).GetSafeNormal();
        if(N.IsNearlyZero())return;
        int First=Vertices.Num();
        Vertices.Append({A,B,C});
        Normals.Append({N,N,N});
        Indices.Append({First,First+1,First+2});
    }
    void Draw(UProceduralMeshComponent* M,int S,bool Collision=false)
    {
        M->CreateMeshSection(S,Vertices,Indices,Normals,TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>(),Collision);
    }
};
UProceduralMeshComponent* Make(UWorld* W,bool Physics)
{
    auto* Actor=W->SpawnActor<AActor>();
    auto* M=NewObject<UProceduralMeshComponent>(Actor);
    Actor->SetRootComponent(M);
    M->SetMobility(EComponentMobility::Movable);
    M->bUseComplexAsSimpleCollision=!Physics;
    M->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    if(!Physics)M->RegisterComponent();
    return M;
}
}

void ARangeGameMode::InitCity()
{
    TArray<uint8> Data;
    if(!FFileHelper::LoadFileToArray(Data,*(FPaths::ProjectContentDir()/TEXT("City/Houses25.bin"))))return;
    FMemoryReader Stream(Data);
    auto Number=[&](){float X=0;Stream<<X;return double(X);};
    auto Point=[&](bool Z){double X=Number(),Y=Number();return FVector(X,Y,Z?Number():0.)*100.;};
    while(Stream.TotalSize()-Stream.Tell()>=20){
        FCityHouse H;
        H.Height=Number()*100;H.Wall=uint32(Number());H.Roof=uint32(Number());
        const int Edges=int(Number()),Faces=int(Number());
        if(Edges<1||Edges>10000||Faces<1||Faces>1000000||Stream.TotalSize()-Stream.Tell()<16LL*Edges+44LL*Faces)break;
        H.Walls.Reserve(Edges);H.Faces.Reserve(Faces);
        for(int I=0;I<Edges;I++){
            FVector A=Point(false),B=Point(false);
            H.Walls.Add({A,B});
        }
        for(int I=0;I<Faces;I++){
            FCityFace F;
            F.Paint=uint32(Number());F.Edge=int(Number());
            F.A=Point(true);F.B=Point(true);F.C=Point(true);
            H.Bounds+=F.A;H.Bounds+=F.B;H.Bounds+=F.C;
            // Expand the shallow facade depth range while keeping shared vertices together.
            if(H.Walls.IsValidIndex(F.Edge)&&F.Paint!=H.Wall){
                const auto& Wall=H.Walls[F.Edge];
                const auto Out=(Wall.B-Wall.A).GetSafeNormal2D()^FVector::UpVector;
                for(auto* V:{&F.A,&F.B,&F.C}){
                    const double Z=(*V-Wall.A)|Out;
                    if(Z>0)*V+=Out*FMath::Min(3.,Z*.48);
                }
            }
            H.Faces.Add(F);
        }
        if(H.Height>1050&&H.Bounds.GetCenter().Size2D()<68000){
            const bool Panel=H.Height>1800||H.Wall==0x98958b||H.Wall==0xada494;
            const bool Classic=!Panel&&(H.Wall==0xc3aa88||H.Wall==0xc5bca7||H.Wall==0xd1c8b5);
            const uint32 Rails[]={0x716d64,0x657d82,0x918473,0x956857,0x798d8b};
            for(auto& F:H.Faces)if(H.Walls.IsValidIndex(F.Edge)&&(F.Paint==Rails[0]||F.Paint==Rails[1]||F.Paint==Rails[2]||F.Paint==Rails[3])){
                const auto& W=H.Walls[F.Edge];
                const auto D=(W.B-W.A).GetSafeNormal2D();
                if(((F.A-W.A)|(D^FVector::UpVector))>90)
                    F.Paint=Rails[(Houses.Num()+F.Edge+int((F.A.Z+F.B.Z+F.C.Z)/945.))%5];
            }
            for(int K=0;K<H.Walls.Num();++K){
                const auto& W=H.Walls[K];
                double Len=FVector::Dist2D(W.A,W.B);
                if(Len<520)continue;
                const FVector D=(W.B-W.A).GetSafeNormal2D(),U=FVector::UpVector,N=D^U;
                auto Strip=[&](double X,double Y,double Low,double High,double Depth,uint32 PaintId){
                    FVector A=W.A+D*X+N*Depth+U*Low,B=A+U*(High-Low),C=B+D*(Y-X);
                    H.Faces.Add(FCityFace{PaintId,K,A,B,C});
                    H.Faces.Add(FCityFace{PaintId,K,A,C,A+D*(Y-X)});
                };
                if(Classic){
                    Strip(0,Len,H.Height-63,H.Height-45,9,0x978878);
                    Strip(0,Len,H.Height-45,H.Height-16,14,0xceccc0);
                    Strip(0,Len,300,319,8,0xceccc0);
                    for(double X:{0.,Len-31})Strip(X,X+31,320,H.Height-64,5,0xceccc0);
                }
                if(Panel){
                    int Floors=FMath::Clamp(FMath::RoundToInt32(H.Height/315.),1,16);
                    for(int J=1;J<Floors;J++){
                        double Z=J*H.Height/Floors;
                        Strip(0,Len,Z-3,Z+3,1.9,0x686360);
                    }
                    int Bays=FMath::Max(1,FMath::RoundToInt32(Len/340.));
                    for(int J=1;J<Bays;J++){
                        double X=J*Len/Bays;
                        Strip(X-2,X+2,0,H.Height,1.3,0x686360);
                    }
                }
            }
        }
        Houses.Add(MoveTemp(H));
    }
    // Keep the original building IDs while grouping neighbours for culling.
    for(int I=0;I<Houses.Num();I++)ByLocation.Add(I);
    auto Cell=[&](int I){
        auto P=Houses[I].Bounds.GetCenter();
        int X=FMath::FloorToInt(P.X/5000.)+128,Y=FMath::FloorToInt(P.Y/5000.)+128,K=0;
        for(int Bit=0;Bit<9;Bit++)K|=((X>>Bit&1)+2*(Y>>Bit&1))<<(Bit*2);
        return K;
    };
    ByLocation.Sort([&](int A,int B){return Cell(A)<Cell(B);});
    BlockId.SetNum(Houses.Num());
    for(int I=0;I<Houses.Num();I++)BlockId[ByLocation[I]]=I/CityMesh::BatchSize;
    for(int I=0;I<Houses.Num();I+=CityMesh::BatchSize){
        auto& B=Blocks.AddDefaulted_GetRef();
        B.Display=CityMesh::Make(GetWorld(),false);
        B.Display->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        B.Shell=CityMesh::Make(GetWorld(),false);
        B.Shell->SetVisibility(false);
        B.Shell->SetCastShadow(false);
        Shells.Add(B.Shell,Blocks.Num()-1);
        RenderBatch(Blocks.Num()-1);
    }
    UE_LOG(LogTemp,Display,TEXT("City loaded %d buildings"),Houses.Num());
}

void ARangeGameMode::RenderBatch(int Batch,bool RefreshCollision)
{
    auto& B=Blocks[Batch];
    B.Display->ClearAllMeshSections();
    if(RefreshCollision)B.Shell->ClearAllMeshSections();
    TMap<uint32,CityMesh::FTriangles> Surfaces;
    CityMesh::FTriangles Shell;
    int First=Batch*CityMesh::BatchSize;
    for(int I=First;I<FMath::Min(First+CityMesh::BatchSize,Houses.Num());++I){
        const auto& H=Houses[ByLocation[I]];
        if(H.Active)continue;
        for(const auto& F:H.Faces){
            Surfaces.FindOrAdd(F.Paint).Add(F.A,F.B,F.C);
            if(RefreshCollision&&(F.Edge<0||F.Paint==H.Wall))Shell.Add(F.A,F.B,F.C);
        }
    }
    int S=0;
    for(auto& Item:Surfaces){
        Item.Value.Draw(B.Display,S);
        B.Display->SetMaterial(S++,Paint(Item.Key));
    }
    if(Shell.Vertices.Num())Shell.Draw(B.Shell,0,true);
}

int ARangeGameMode::FindHouse(UPrimitiveComponent* Hit,FVector Point) const
{
    if(const int* OwnerId=HouseBodies.Find(Hit))return *OwnerId;
    const int* Batch=Shells.Find(Hit);
    if(!Batch)return -1;
    const int First=*Batch*CityMesh::BatchSize;
    int Id=-1;
    double Best=1.e10;
    for(int I=First;I<FMath::Min(First+CityMesh::BatchSize,Houses.Num());I++){
        const auto& H=Houses[ByLocation[I]];
        if(H.Active||!H.Bounds.ExpandBy(5).IsInsideOrOn(Point))continue;
        for(const auto& F:H.Faces){
            if(F.Edge>=0&&F.Paint!=H.Wall)continue;
            double D=FVector::DistSquared(Point,FMath::ClosestPointOnTriangleToPoint(Point,F.A,F.B,F.C));
            if(D<Best){Best=D;Id=ByLocation[I];}
        }
    }
    return Id;
}

void ARangeGameMode::PreparePanels31()
{
    // Empty, unregistered roots only. No physics, geometry or visibility until a hit.
    if(SparePanels31.Num()>=1100)return;
    const double End=FPlatformTime::Seconds()+.00042;
    for(int I=0;I<12&&SparePanels31.Num()<1100;++I){
        SparePanels31.Add(CityMesh::Make(GetWorld(),true));
        if(FPlatformTime::Seconds()>=End)break;
    }
}

void ARangeGameMode::StartPhysics(int Id)
{
    auto& H=Houses[Id];
    if(H.Active)return;
    if(PlanId32!=Id){Cancel32();Plan32(Id);}
    if(CityClock>=0)UE_LOG(LogTemp,Display,TEXT("Ready32 id=%d prepared=%d total=%d"),Id,Done32,Tasks32.Num());
    // A sudden shot never waits for another frame.
    while(Done32<Tasks32.Num()){Tasks32[Done32]();++Done32;}
    H.Active=true;ActiveHouses.Add(Id);
    RenderBatch(BlockId[Id]);
    H.Parts=MoveTemp(Pending32);
    for(int I=0;I<H.Parts.Num();++I){
        auto* Body=H.Parts[I].Body;
        Body->RegisterComponent();
        Body->SetMassOverrideInKg(NAME_None,Mass32[I],true);
        Body->SetAngularDamping(.48f);
        HouseBodies.Add(Body,Id);
    }
    Tasks32.Reset();Mass32.Reset();Done32=0;PlanId32=-1;
    BindScars(Id);
}

void ARangeGameMode::Cancel32()
{
    for(int I=0;I<Done32;++I)Discard32.Add(Pending32[I].Body);
    Pending32.Reset();Mass32.Reset();Tasks32.Reset();Done32=0;PlanId32=-1;
}

void ARangeGameMode::Warm32()
{
    const double End=FPlatformTime::Seconds()+.002;
    while(!Discard32.IsEmpty()){
        auto* M=Discard32.Pop(EAllowShrinking::No).Get();
        if(IsValid(M))M->GetOwner()->Destroy();
        if(FPlatformTime::Seconds()>=End)return;
    }
    if(!Barrel||OnFoot||Driver25>=0||StructureClock>=0||(!Following&&CityClock<0))return;
    const FVector Origin=Flying?Travel:Muzzle;
    const FVector Ray=Flying?Velocity.GetSafeNormal():Barrel->GetForwardVector();
    FHitResult Hit;
    int Id=-1;
    if(GetWorld()->LineTraceSingleByChannel(Hit,Origin,Origin+Ray*100000.,ECC_Visibility)&&Shells.Contains(Hit.GetComponent()))
        Id=FindHouse(Hit.GetComponent(),Hit.ImpactPoint);
    if(Id!=Candidate32){Candidate32=Id;Stable32=0;}
    if(Id<0||Houses[Id].Active||(!Flying&&++Stable32<5))return;
    if(PlanId32!=Id){
        if(!Discard32.IsEmpty())return;
        Cancel32();Plan32(Id);return;
    }
    while(Done32<Tasks32.Num()&&FPlatformTime::Seconds()<End){
        Tasks32[Done32]();Tasks32[Done32]=nullptr;++Done32;
    }
}

void ARangeGameMode::Plan32(int Id)
{
    PlanId32=Id;
    auto& H=Houses[Id];
    const double Width=H.Bounds.GetSize().Size2D();
    const int Levels=FMath::Clamp(FMath::RoundToInt(H.Height/315.),1,16);
    H.Levels=Levels;
    const double Step=H.Height/Levels;
    const double Bay=FMath::Max(326.,Width*Levels/120.);
    const double Tile=FMath::Max(480.,Width*FMath::Sqrt(double(Levels)/100.));
    FRandomStream Rand(Id+791);
    // Convex prisms use a small clearance so that adjacent panels start at rest.
    auto Prism=[&](const TArray<FVector>& P,FVector E,int L,int Col,uint32 Color,double Span,const TArray<FCityFace>& Trim,const TArray<FBox2D>* Apertures=nullptr,FVector Base=FVector::ZeroVector){
        const int Index=Pending32.AddDefaulted();
        Mass32.Add(0);
        Tasks32.Add([this,Index,P,E,L,Col,Color,Span,Trim,Base,Open=Apertures?*Apertures:TArray<FBox2D>{},HasOpen=Apertures!=nullptr](){
        const auto* Apertures32=HasOpen?&Open:nullptr;
        FVector Center=FVector::ZeroVector;
        for(auto V:P)Center+=V;
        Center/=P.Num();
        auto* Body=SparePanels31.IsEmpty()?CityMesh::Make(GetWorld(),true):SparePanels31.Pop(EAllowShrinking::No).Get();
        Body->SetWorldLocation(Center);
        TArray<TArray<FVector>> Solids;
        auto& Outer=Solids.AddDefaulted_GetRef();
        for(auto X:P)Outer.Add(X-Center);
        if(Apertures32){
            const FVector Along=FVector::UpVector^E.GetSafeNormal();
            const FVector2D Offset((Center-Base)|Along,Center.Z);
            FBox2D Limits(ForceInit);
            for(const auto& V:Outer)Limits+=FVector2D(V|Along,V.Z);
            Limits=Limits.ExpandBy(.001);
            for(const auto& Window:*Apertures32){
                FBox2D Local(Window.Min-Offset,Window.Max-Offset);
                if(Limits.Intersect(Local))CityMesh::CutOpening(Solids,Along,Local);
            }
        }
        TArray<TArray<FVector>> Hulls;
        TMap<uint32,CityMesh::FTriangles> Sections;
        auto& Main=Sections.FindOrAdd(Color);
        double Area=0;
        for(const auto& Poly:Solids){
            FVector Mid=FVector::ZeroVector;
            for(auto X:Poly)Mid+=X;
            Mid/=Poly.Num();
            TArray<FVector> Hull;
            double PatchArea=0;
            for(int J=0;J<Poly.Num();J++){
                FVector A=Poly[J],B=Poly[(J+1)%Poly.Num()];
                Hull.Add(Mid+(A-Mid+E)*.975);Hull.Add(Mid+(A-Mid-E)*.975);
                Main.Add(A-E,A+E,B+E);Main.Add(A-E,B+E,B-E);
                Main.Add(Mid+E,B+E,A+E);Main.Add(Mid-E,A-E,B-E);
                PatchArea+=((A-Mid)^(B-Mid)).Size()*.5;
            }
            if(PatchArea>2)Hulls.Add(MoveTemp(Hull));
            Area+=PatchArea;
        }
        if(StructureClock>=0&&Apertures32){
            double Whole=0;
            for(int J=0;J<P.Num();J++)Whole+=((P[J]-Center)^(P[(J+1)%P.Num()]-Center)).Size()*.5;
            OpenArea+=Whole-Area;
        }
        for(const auto& F:Trim){
            auto& Surface=Sections.FindOrAdd(F.Paint);
            Surface.Add(F.A-Center,F.B-Center,F.C-Center);
            // The opposite facade is visible from inside a breach.
            switch(F.Paint){
                case 0x35444a:case 0x677679:case 0x15191c:case 0x111619:
                case 0x806e58:case 0xb2b2a9:case 0x999890:case 0xbbb8a8:case 0xa69e89:{
                    auto Inside=[&](FVector V){auto R=V-Center;return R-2*((R|E)/E.SizeSquared())*E;};
                    Surface.Add(Inside(F.A),Inside(F.C),Inside(F.B));break;
                }
                default:break;
            }
        }
        int S=0;
         // For unregistered render-only sections avoid cooking an empty collision body per material.
        // The final Draw recomputes bounds on all sections. Convex hulls are installed below.
        const int Last31=Sections.Num()-1;
        if(Last31>=2)Body->SetProcMeshSection(Last31,FProcMeshSection{});
        for(auto& Pair:Sections){
            auto& Data=Pair.Value;
            if(Last31<2||S==Last31)Data.Draw(Body,S);
            else{
                auto& Section=*Body->GetProcMeshSection(S);
                Section.ProcVertexBuffer.SetNum(Data.Vertices.Num());
                Section.ProcIndexBuffer.Reserve(Data.Indices.Num());
                for(int I=0;I<Data.Vertices.Num();++I){
                    auto& V=Section.ProcVertexBuffer[I];
                    V.Position=Data.Vertices[I];V.Normal=Data.Normals[I];V.Color=FColor::White;
                    Section.SectionLocalBox+=V.Position;
                }
                for(int Vertex32:Data.Indices)Section.ProcIndexBuffer.Add(Vertex32);
            }
            Body->SetMaterial(S++,Paint(Pair.Key));
        }
        Body->SetCollisionConvexMeshes(Hulls);
        Mass32[Index]=FMath::Clamp(Area*E.Size()*.0046,18.,45000.);
        auto& Part=Pending32[Index];
        Part.Body=Body;Part.Center=Center;Part.Level=L;Part.Column=Col;Part.Span=Span;
        if(!Open.IsEmpty())Part.Solids=MoveTemp(Solids);
        Part.Extrusion=E;Part.Tint=Color;
        for(auto V:P)Part.Outline.Add(V-Center);
        });
    };
    const bool Masonry=H.Wall==0xb58b72||H.Wall==0x865549||H.Wall==0x77645a;
    int Column=0;
    for(int K=0;K<H.Walls.Num();K++){
        const auto& W=H.Walls[K];
        const FVector D=(W.B-W.A).GetSafeNormal(),Out(D.Y,-D.X,0);
        const double Len=(W.B-W.A).Size();
        if(Len<3)continue;
        const int Bays=FMath::Max(1,FMath::RoundToInt(Len/Bay));
        const double Span=Len/Bays;
        TArray<double> Cuts;
        for(int J=0;J<=Bays;J++)for(int L=0;L<=Levels;L++){
            Cuts.Add(Span*(J+((J==0||J==Bays)?0.:Rand.FRandRange(-.29,.29))));
        }
        TArray<FBox2D> Windows;
        // Frame backplates authored by city09. Detect the first triangle of each pair.
        for(const auto& F:H.Faces)if(F.Edge==K){
            if(F.Paint!=0x806e58&&F.Paint!=0xb2b2a9&&F.Paint!=0x999890&&F.Paint!=0xbbb8a8&&F.Paint!=0xa69e89)continue;
            if(FMath::Abs(F.B.Z-F.A.Z-175)>.5||FMath::Abs(((F.C-F.B)|D)-161.5)>.5)continue;
            double X=(F.A-W.A)|D;
            Windows.Emplace(FVector2D(X+9.5,F.A.Z+10),FVector2D(X+151.5,F.A.Z+166));
        }
        // Distant houses have glass without a separate frame.
        if(Windows.IsEmpty())for(const auto& F:H.Faces)if(F.Edge==K&&
            (F.Paint==0x35444a||F.Paint==0x677679||F.Paint==0x10161b)&&
            FMath::Abs(F.B.Z-F.A.Z-156)<.5&&FMath::Abs(((F.C-F.B)|D)-142)<.5){
            double X=(F.A-W.A)|D;
            Windows.Emplace(FVector2D(X,F.A.Z),FVector2D(X+142,F.A.Z+156));
        }
        if(StructureClock>=0)WindowCount+=Windows.Num();
        TArray<TArray<FCityFace>> Details;
        Details.SetNum(Bays*Levels);
        // Clip glass, frames, balconies and belt courses against the actual sloping cuts.
        using FPoly12=TArray<FVector,TInlineAllocator<10>>;
        auto Clip=[](FPoly12& Poly,auto Distance){
            if(Poly.IsEmpty())return;
            FPoly12 Result;
            FVector A=Poly.Last();double DA=Distance(A);
            for(const auto& B:Poly){
                double DB=Distance(B);
                if((DA>=0)!=(DB>=0))Result.Add(A+(B-A)*(DA/(DA-DB)));
                if(DB>=0)Result.Add(B);
                A=B;DA=DB;
            }
            Poly=MoveTemp(Result);
        };
        // The city exporter draws a solid rectangle under each frame and reveal.
        // Replace those paired triangles with four strips before clipping to panels.
        TArray<FCityFace> TrimFaces;
        for(int I=0;I<H.Faces.Num();++I){
            const auto& Face=H.Faces[I];
            if(Face.Edge!=K||Face.Paint==H.Wall||Face.Paint==0x10161b)continue;
            const bool Reveal=Face.Paint==0x555149;
            const double Height=Reveal?186.5:175., FrameWidth=Reveal?171.5:161.5;
            if(I+1<H.Faces.Num()&&H.Faces[I+1].Paint==Face.Paint&&
                FMath::Abs(Face.B.Z-Face.A.Z-Height)<.5&&
                FMath::Abs(((Face.C-Face.B)|D)-FrameWidth)<.5&&
                Face.A.Equals(H.Faces[I+1].A,.1)&&Face.C.Equals(H.Faces[I+1].B,.1)){
                const double X=Reveal?14.5:9.5,Z=Reveal?14.5:10.;
                auto Strip=[&](double L,double R,double Bottom,double Top){
                    auto A=Face.A+D*L+FVector(0,0,Bottom),B=A+FVector(0,0,Top-Bottom);
                    auto C=B+D*(R-L),End=A+D*(R-L);
                    TrimFaces.Add({Face.Paint,K,A,B,C});
                    TrimFaces.Add({Face.Paint,K,A,C,End});
                };
                Strip(0,X,0,Height);Strip(X+142,FrameWidth,0,Height);
                Strip(X,X+142,0,Z);Strip(X,X+142,Z+156,Height);
                ++I;
            }else TrimFaces.Add(Face);
        }
        for(const auto& F:TrimFaces){
            if(StructureClock>=0)SourceTrim+=((F.B-F.A)^(F.C-F.A)).Size();
            auto Along=[&](FVector A){return (A-W.A)|D;};
            auto Floor=[&](double Z){return FMath::Clamp(FMath::FloorToInt(Z/Step),0,Levels-1);};
            auto BayId=[&](double X){return FMath::Clamp(FMath::FloorToInt(X/Span),0,Bays-1);};
            int First=BayId(FMath::Min3(Along(F.A),Along(F.B),Along(F.C))-Span*.42);
            int Last=BayId(FMath::Max3(Along(F.A),Along(F.B),Along(F.C))+Span*.42);
            for(int L=Floor(FMath::Min3(F.A.Z,F.B.Z,F.C.Z));L<=Floor(FMath::Max3(F.A.Z,F.B.Z,F.C.Z));L++){
                FPoly12 Row={F.A,F.B,F.C};
                if(L>0)Clip(Row,[&](FVector A){return A.Z-L*Step;});
                if(L+1<Levels)Clip(Row,[&](FVector A){return (L+1)*Step-A.Z;});
                for(int J=First;J<=Last;J++){
                    auto Boundary=[&](FVector A,int Index){
                        int N=Index*(Levels+1)+L;
                        return Along(A)-FMath::Lerp(Cuts[N],Cuts[N+1],FMath::Clamp((A.Z-(L?L*Step:-39.))/((L+1)*Step-21.-(L?L*Step:-39.)),0.,1.));
                    };
                    FPoly12 Part=Row;
                    if(J>0)Clip(Part,[&](FVector A){return Boundary(A,J);});
                    if(J+1<Bays)Clip(Part,[&](FVector A){return -Boundary(A,J+1);});
                    for(int N=2;N<Part.Num();N++)Details[J*Levels+L].Add(FCityFace{F.Paint,K,Part[0],Part[N-1],Part[N]});
                }
            }
        }
        if(StructureClock>=0)for(const auto& List:Details)for(const auto& F:List)
            ClippedTrim+=((F.B-F.A)^(F.C-F.A)).Size();
        for(int J=0;J<Bays;J++,Column++){
            for(int L=0;L<Levels;L++){
                auto Corner=[&](int X,int Y,double Z){return W.A+D*Cuts[X*(Levels+1)+Y]-Out*11+FVector(0,0,Z);};
                double Bot=L?Step*L:-39.,Top=(L+1)*Step-21.;
                Prism({Corner(J,L,Bot),Corner(J+1,L,Bot),Corner(J+1,L+1,Top),Corner(J,L+1,Top)},Out*11,L,Column,H.Wall,Span,Details[J*Levels+L],&Windows,W.A); Pending32.Last().Edge=K;
                Pending32.Last().Kind=Masonry?EWallKind::Brick:EWallKind::Panel;
            }
        }
        // Separate concrete frame on the inside of the facade, continuous between storeys.
        if(Len>=200)for(int J=0;J<Bays;J+=2,Column++){
            const FVector O=W.A+D*(J*Span+55)-Out*47;
            for(int L=0;L<Levels;L++){
                FVector A=O-D*21+FVector(0,0,L?L*Step:-39.);
                FVector B=A+D*42,C=O+D*21+FVector(0,0,(L+1)*Step-21.);
                Prism({A,B,C,C-D*42},Out*21,L,Column,0x797b79,42,{});
                Pending32.Last().Kind=EWallKind::Post;
                Pending32.Last().Edge=K;
            }
        }
    }
    // Split each roof triangle along its longest edge. Reuse the footprint on every floor.
    TFunction<void(FVector,FVector,FVector,int)> Split;
    Split=[&](FVector A,FVector B,FVector C,int Depth){
        if((B-C).SizeSquared()>(A-B).SizeSquared())Swap(A,C);
        if((C-A).SizeSquared()>(A-B).SizeSquared())Swap(B,C);
        if(Depth<10&&(B-A).Size()>Tile&&((B-A)^(C-A)).Size()>1200){
            const double Fraction=FMath::Clamp(((C-A)|(B-A))/(B-A).SizeSquared(),.415,.585);
            FVector Mid=A+(B-A)*(Fraction+Rand.FRandRange(-.04,.04));
            Split(A,Mid,C,Depth+1);Split(Mid,B,C,Depth+1);return;
        }
        if(((B-A)^(C-A)).Size()<350)return;
        if(((B-A)^(C-A)).Z<0)Swap(A,B);
        for(int L=0;L<Levels;L++){
            A.Z=B.Z=C.Z=Step*(L+1)-10;
            Prism({A,B,C},FVector(0,0,10),L,-1,L==Levels-1?H.Roof:0x978878,(B-A).Size(),{});
        }
    };
    for(const auto& F:H.Faces)if(F.Edge<0)Split(F.A,F.B,F.C,0);
}

bool ARangeGameMode::DamageHouse(UPrimitiveComponent* Hit,FVector Point,FVector Direction)
{
    const int Id=FindHouse(Hit,Point);
    if(Id<0)return false;
    auto& H=Houses[Id];
    const double T31=FPlatformTime::Seconds();
    ON_SCOPE_EXIT { if(CityClock>=0)UE_LOG(LogTemp,Display,TEXT("Impact31 %d %.2f ms"),Id,1000*(FPlatformTime::Seconds()-T31)); };
    StartPhysics(Id);
    int Nearest=-1;
    double Best=1.e30;
    for(int I=0;I<H.Parts.Num();I++){
        auto& P=H.Parts[I];
        if(!P.Body)continue;
        if(P.Body==Hit){Nearest=I;break;}
        const double D=P.Body->Bounds.GetBox().ComputeSquaredDistanceToPoint(Point)+.015*FVector::DistSquared(Point,P.Center);
        if(D<Best&&!P.Loose){Best=D;Nearest=I;}
    }
    if(Nearest<0)return false;
    CityHits++;
    Cue(Ram?5:3,Ram?.63f:.56f);
    int Dropped=0;
    FRandomStream Rand(Id+CityHits*53);
    int SplitBudget=CityChips.Num()<400?3:1;
    auto ReleaseBlock=[&](FCityPart& P,bool Direct){
        if(!P.Body)return;
        if(!P.Loose&&SplitBudget>0&&Direct){
            SplitBudget--;
            FracturePart(P,Point,Direct?Direction*135.:FVector(0,0,-66),Rand,Direct?Rand.RandRange(9,16):Rand.RandRange(4,8));
            Dropped++;
            return;
        }
        if(!P.Loose){
            P.Loose=true;Dropped++;
            P.Body->SetCollisionResponseToChannel(ECC_Vehicle,ECR_Ignore);
            P.Body->ComponentTags.Add(TEXT("Rubble"));
            P.Body->SetSimulatePhysics(true);
            P.Body->SetEnableGravity(true);
        }
        const FVector Pos=P.Body->GetComponentLocation();
        FVector Kick=(Pos-Point).GetSafeNormal()*Rand.FRandRange(85,180)+Direction*265;
        if(!Direct)Kick=FVector(Rand.FRandRange(-27,27),Rand.FRandRange(-27,27),-48);
        P.Body->AddImpulse(Kick,NAME_None,true);
        P.Body->SetPhysicsAngularVelocityInDegrees(Rand.VRand()*(Direct?100.:19.));
    };
    auto& Target=H.Parts[Nearest];
    auto Damage=[&](FCityPart& Part,float Load){
        Part.Integrity-=Load/Part.Strength();
        if(Part.Integrity<=0||Part.Loose)return true;
        if(Part.Integrity<.75f)Part.Body->SetMaterial(0,Paint(Part.Brick()?0x865549:0x8a8982));
        return false;
    };
    const TCHAR* Material=Target.Post()?TEXT("Стойка ЖБ"):Target.Brick()?TEXT("Кирпич"):Target.Column<0?TEXT("Плита ЖБ"):TEXT("Бетонная панель");
    if(!Damage(Target,Ram?1.3f:1.08f)){
        DustAt(Point,Target.Brick(),.58f);
        Status=FString::Printf(TEXT("%s   ·   Прочность %.0f%%"),Material,Target.Integrity*100);
        return true;
    }
    DustAt(Point,Target.Brick(),1.25f);
    FracturePart(Target,Point,Direction*(Ram?325.:255.),Rand,Target.Brick()?Rand.RandRange(26,36):Rand.RandRange(20,27));
    Dropped++;
    for(auto& P:H.Parts){
        if(P.Loose||!P.Body)continue;
        const double D=P.Body->Bounds.GetBox().ComputeSquaredDistanceToPoint(Point);
        if(P.Post()){
            if(D<FMath::Square(Ram?212.:165.)&&Damage(P,Ram?1.36f:.64f))ReleaseBlock(P,true);
            continue;
        }
        if(P.Column>=0&&D<FMath::Square(Ram?224.:113.)&&Damage(P,Ram?1.18f:1.f)){
            ReleaseBlock(P,true);
        }else if(FVector::DistSquared(P.Center,Point)<FMath::Square(Ram?385.:335.)&&Damage(P,Ram?1.09f:.78f))ReleaseBlock(P,true);
    }
    // Propagate losses up through each vertical wall stack, then check slab spans.
    TSet<int> Broken;
    for(int L=0;L<H.Levels;L++){
        int All=0,Standing=0;
        for(auto& P:H.Parts)if(P.Level==L&&P.Column>=0){
            const int Weight=P.Post()?6:P.Brick()?1:2;
            All+=Weight;
            if(!P.Loose&&Broken.Contains(P.Column))ReleaseBlock(P,false);
            if(P.Loose)Broken.Add(P.Column);else Standing+=Weight;
        }
        const bool Unstable=Standing*100<All*42;
        for(auto& P:H.Parts)if(P.Level==L&&!P.Loose){
            if(Unstable){ReleaseBlock(P,false);if(P.Column>=0)Broken.Add(P.Column);continue;}
            if(P.Column>=0)continue;
            double Before=1.e30,After=1.e30;
            for(const auto& W:H.Parts)if(W.Level==L&&W.Column>=0){
                const double D=FVector::Dist2D(W.Center,P.Center)+(W.Post()?0.:W.Brick()?260.:145.);
                Before=FMath::Min(D,Before);
                if(!W.Loose)After=FMath::Min(D,After);
            }
            if(After>Before+155.||After>Before*1.32+72.)ReleaseBlock(P,false);
        }
    }
    if(Ram&&Dropped>4)Cue(3,.37f);
    for(auto& G:Guards)if(G.House==Id){
        bool Supported=WindowSupport(Id,G.Home,G.Out)!=nullptr;
        if(!Supported||FVector::DistSquared(G.Home,Point)<FMath::Square(240.)){
            WindowFall();
        }
    }
    GuardTimer=0;
    Status=FString::Printf(TEXT("%s   ·   Дом %d   ·   Отделилось секций %d"),Material,Id+1,Dropped);
    UE_LOG(LogTemp,Display,TEXT("City impact id=%d levels=%d parts=%d released=%d shards=%d"),Id,H.Levels,H.Parts.Num(),Dropped,CityChips.Num());
    return true;
}

void ARangeGameMode::ResetCity()
{
    Cancel32();Candidate32=-1;Stable32=0;
    if(FallenGuard.Model)FallenGuard.Model->GetOwner()->SetActorHiddenInGame(true);
    FallTime=-1;
    for(auto* A:Stains)A->Destroy();
    Stains.Reset();DustSamples.Reset();
    RestoreTraffic();
    Fall25=-1;HideGuard(Runner);Running=NoRunner=NoGuard=false;Defeated=0;
    for(int& Condition:PartHP)Condition=100;
    Tube=false;Rockets=4;TubeDelay=Incoming=0;EnemyDelay=5;
    if(Missile)Missile->SetActorHiddenInGame(true);
    Ammo=30;Reserve=120;Health=100;MagazineTime=0;RifleDelay=0;
    if(Opponent)ResetRival();
    if(BTRRoot)ResetBTR();
    for(auto& G:Guards)HideGuard(G);
    GuardTimer=0;ArmorHits=0;HitGlow=0;DisabledGuards=0;
    RestoreTrees();
    HasSight=false;CloudCursor=0;
    for(auto& C:Powder){C.Plane->SetActorHiddenInGame(true);C.Life=0;}
    for(auto* Bar:Bars)if(IsValid(Bar))Bar->Destroy();
    Bars.Reset();BlastAge=10;
    if(Toppled||BentCount||Steel.ContainsByPredicate([](const auto& B){return B.Free;}))BuildSteel();
    TSet<int> Changed;ClearStrikes(Changed);
    for(int Id:ActiveHouses){
        auto& H=Houses[Id];
        for(auto& P:H.Parts)if(IsValid(P.Body))P.Body->GetOwner()->Destroy();
        H.Parts.Reset();H.Active=false;
        Changed.Add(BlockId[Id]);
    }
    for(auto* Actor:CityChips)if(IsValid(Actor))Actor->Destroy();
    CityChips.Reset();ActiveHouses.Reset();Fallen30.Reset();HouseBodies.Reset();
    for(int I:Changed)RenderBatch(I);
    CityHits=0;
}

#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

void ARangeGameMode::CityTest(float Dt)
{
    Dt=FMath::Min(.05f,Dt);
    // Sample before secondary impacts can replace a fallen panel with smaller chips.
    for(int Id:ActiveHouses)for(const auto& Part:Houses[Id].Parts)
        if(Part.Loose&&Part.Body&&Part.Body->GetComponentLocation().Z<Part.Center.Z-95)
            Fallen30.Add(Part.Body->GetUniqueID());
    const float Prev=CityClock;
    CityClock+=FMath::Min(.05f,Dt);
    auto At=[&](float Time){return Prev<Time&&CityClock>=Time;};
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(Prev==0){
        SurfaceReady=false;HullRoot->SetWorldLocationAndRotation({-1700,-3900,-39},FRotator(0,-90,0));
        Turret->SetWorldLocation({-1700,-3900,145});Barrel->SetWorldLocation({-1700,-3900,145});
    }
    if(CityClock<2.6f)AimAt({-1700,-9100,143});
    if(CityClock<1.5f)Drive(Dt,1,0);
    else Drive(Dt,0,0);
    if(CityClock<2.1f)ChaseCamera();
    else{
        PC->GetPawn()->SetActorLocation({-1070,-5670,800});
        PC->SetControlRotation(FRotator(-4,-117,0));
    }
    if(!CityShow&&At(1.4f))FScreenshotRequest::RequestScreenshot(TEXT("Driving.png"),true,false);
    if(!CityShow&&At(2.6f))FScreenshotRequest::RequestScreenshot(TEXT("HouseReady.png"),true,false);
    for(int K=0;K<6;K++)if(At(3.f+K*1.1f))Fire({-1700.-530*K,-9100,143});
    if(!CityShow&&At(4.f))FScreenshotRequest::RequestScreenshot(TEXT("HouseHit.png"),true,false);
    if(!CityShow&&At(11.3f))FScreenshotRequest::RequestScreenshot(TEXT("HouseCollapse.png"),true,false);
    if(CityClock>=12){
        if(CityShow){CityClock=-1;CityShow=false;Following=true;return;}
        int Extra=0;
        for(int Id=0;Id<Houses.Num()&&Extra<3;Id++){
            auto& H=Houses[Id];
            if(H.Active||H.Height<300||H.Height>2100||H.Bounds.GetSize().Size2D()<1100||H.Bounds.GetSize().Size2D()>3700)continue;
            if(H.Bounds.GetCenter().Size2D()<(Extra==0?200000.:40000.))continue;
            if(Extra==1&&H.Height<850)continue;
            for(const auto& F:H.Faces)if(F.Edge==-1){
                FVector P=(F.A+F.B+F.C)/3.;
                FHitResult Hit;
                if(GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,5000),P-FVector(0,0,20),ECC_Visibility)&&
                    FindHouse(Hit.GetComponent(),Hit.ImpactPoint)==Id&&DamageHouse(Hit.GetComponent(),Hit.ImpactPoint,FVector(0,0,-1)))Extra++;
                break;
            }
        }
        const int Fallen=Fallen30.Num();
        bool Pass=Extra==3&&CityHits>=5&&Fallen>0&&HullRoot->GetComponentLocation().Y< -4250;
        UE_LOG(LogTemp,Display,TEXT("CityTest hits=%d houses=%d fallen=%d Y=%f"),CityHits,ActiveHouses.Num(),Fallen,HullRoot->GetComponentLocation().Y);
        ResetCity();
        Pass&=ActiveHouses.IsEmpty()&&HouseBodies.IsEmpty();
        UE_LOG(LogTemp,Display,TEXT("CityTest %s"),Pass?TEXT("PASS"):TEXT("FAIL"));
        CityClock=-1;
        FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
    }
}

