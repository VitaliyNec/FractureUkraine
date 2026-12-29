#include "RangeGameMode.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "UnrealClient.h"

namespace Strike21
{
constexpr uint32 Glass[]={0x35444a,0x677679,0x485963,0x829699,0x46575a,0x809598};
bool Glazed(uint32 Color){for(auto G:Glass)if(G==Color)return true;return false;}
bool Curtain(uint32 C){return C==0x777975||C==0x636266||C==0x555b58||C==0x706958||C==0x4b4b4a;}
bool Brick(uint32 Color){return Color==0xb58b72||Color==0x865549||Color==0x77645a;}
float Volume(double Distance){return float(1.18/(1.+FMath::Square(Distance/1980.)));}
bool Triangle(FVector Eye,FVector Ray,FVector A,FVector B,FVector C,double& Limit,FVector& N)
{
    const auto U=B-A,V=C-A,H=Ray^V;
    double Det=U|H;
    if(FMath::Abs(Det)<1.e-7)return false;
    auto S=Eye-A;
    double X=(S|H)/Det;
    if(X<0||X>1)return false;
    const auto K=S^U;
    double Y=(Ray|K)/Det;
    if(Y<0||X+Y>1)return false;
    double T=(V|K)/Det;
    if(T<.05||T>=Limit)return false;
    N=(U^V).GetSafeNormal();if((N|Ray)>0)N=-N;
    Limit=T;return true;
}
}

ARangeGameMode::FStrike21 ARangeGameMode::RifleTrace21(FVector Eye,FVector Ray)
{
    FStrike21 Result;
    FCollisionQueryParams Q;Q.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
    // A car's broad collision box includes empty space above the bonnet.
    TArray<int,TInlineAllocator<12>> Nearby;
    for(int I=0;I<Cars.Num();I++){
        auto& C=Cars[I];
        if(!C.Shell||C.Root->GetOwner()->IsHidden())continue;
        if(!FMath::LineBoxIntersection(C.Shell->Bounds.GetBox().ExpandBy(60),Eye,Eye+Ray*20000,Ray*20000))continue;
        Nearby.Add(I);Q.AddIgnoredActor(C.Root->GetOwner());
    }
    FHitResult Wall;
    if(GetWorld()->LineTraceSingleByChannel(Wall,Eye,Eye+Ray*Result.Dist,ECC_Visibility,Q)){
        Result.Dist=Wall.Distance;
        int Id=FindHouse(Wall.GetComponent(),Wall.ImpactPoint);
        if(Id>=0){
            const auto& H=Houses[Id];
            Result.Surface=Wall.GetComponent();Result.House=Id;Result.Normal=Wall.ImpactNormal;
            Result.Brick=Strike21::Brick(H.Wall);
            if(!H.Active){
                Result.Surface=Blocks[BlockId[Id]].Display;
                for(int I=0;I<H.Faces.Num();I++){
                    auto& F=H.Faces[I];
                    if(Strike21::Curtain(F.Paint))continue;
                    if(!Strike21::Triangle(Eye,Ray,F.A,F.B,F.C,Result.Dist,Result.Normal))continue;
                    Result.Surface=(F.Paint==0x10161b||F.Paint==0x111619||F.Paint==0x15191c)?nullptr:Blocks[BlockId[Id]].Display;
                    Result.Face=I;Result.Glass=Strike21::Glazed(F.Paint);
                }
            }
        }
    }
    auto MeshHit=[&](UProceduralMeshComponent* M,int Car,int Id){
        if(!M||!FMath::LineBoxIntersection(M->Bounds.GetBox().ExpandBy(1),Eye,Eye+Ray*Result.Dist,Ray*Result.Dist))return;
        const auto T=M->GetComponentTransform();
        const auto O=T.InverseTransformPosition(Eye),D=T.InverseTransformVector(Ray);
        for(int J=0;J<M->GetNumSections();J++){
            auto* S=M->GetProcMeshSection(J);
            if(!S||!S->bSectionVisible)continue;
            if(Id>=0){
                bool Fabric=false;
                for(uint32 C:{0x777975,0x636266,0x555b58,0x706958,0x4b4b4a,0x111619,0x15191c})
                    if(M->GetMaterial(J)==Paint(C)){Fabric=true;break;}
                if(Fabric)continue;
            }
            auto V=[&](int K){return S->ProcVertexBuffer[S->ProcIndexBuffer[K]].Position;};
            for(int K=0;K+2<S->ProcIndexBuffer.Num();K+=3){
                FVector N;
                if(!Strike21::Triangle(O,D,V(K),V(K+1),V(K+2),Result.Dist,N))continue;
                Result.Surface=M;Result.Normal=T.TransformVectorNoScale(N);
                Result.Car=Car;Result.House=Id;Result.Section=J;Result.Face=-1;
                Result.Brick=Id>=0&&Strike21::Brick(Houses[Id].Wall);
                if(Car>=0)Result.Glass=Cars[Car].Finish.IsValidIndex(J)&&Cars[Car].Finish[J]==Paint(0x1d303b);
                else{
                    Result.Glass=false;
                    for(auto G:Strike21::Glass)if(M->GetMaterial(J)==Paint(G)){Result.Glass=true;break;}
                }
            }
        }
    };
    for(int I:Nearby)MeshHit(Cars[I].Shell,I,-1);
    // Activated walls have real openings, so the glass may be in front of the first solid hit.
    for(int Id:ActiveHouses){
        const auto& H=Houses[Id];
        if(!FMath::LineBoxIntersection(H.Bounds.ExpandBy(200),Eye,Eye+Ray*Result.Dist,Ray*Result.Dist))continue;
        for(auto& P:H.Parts)if(!P.Loose&&IsValid(P.Body))MeshHit(Cast<UProceduralMeshComponent>(P.Body),-1,Id);
    }
    Result.Point=Eye+Ray*Result.Dist;
    return Result;
}

void ARangeGameMode::RestoreGlazing(FStreetCar& C)
{
    if(auto* Src=CarPanes.Find(C.Shell)){
        for(int J=0;J<C.Finish.Num();J++)if(C.Finish[J]==Paint(0x1d303b)){
            if(auto* Section=C.Shell->GetProcMeshSection(J)){
                auto Copy=*Section;Copy.ProcIndexBuffer=*Src;C.Shell->SetProcMeshSection(J,Copy);
            }
        }
        CarPanes.Remove(C.Shell);
    }
}

void ARangeGameMode::CarAudioGlass(FVector P)
{
    APlayerCameraManager* Camera=GetWorld()->GetFirstPlayerController()->PlayerCameraManager;
    GlassLevel=Strike21::Volume(FVector::Distance(Camera->GetCameraLocation(),P));
    if(Effects.IsValidIndex(9)&&Effects[9])
        UGameplayStatics::PlaySoundAtLocation(this,Effects[9],P,.79f*GlassLevel,FMath::FRandRange(.97f,1.035f));
}

void ARangeGameMode::RifleImpact(const FStrike21& Hit,FVector Eye)
{
    const FVector P=Hit.Point,N=Hit.Normal;
    const bool Metal=Hit.Car>=0;
    if(Hit.Glass){
        if(Hit.Face>=0){
            auto& H=Houses[Hit.House];
            const auto& Face=H.Faces[Hit.Face];
            const auto Along=(H.Walls[Face.Edge].B-H.Walls[Face.Edge].A).GetSafeNormal2D();
            // Find the complete opening under the upper reflection strip.
            FVector Mid=(Face.A+Face.B+Face.C)/3.;
            for(const auto& F:H.Faces)if(F.Edge==Face.Edge&&(F.Paint==0x35444a||F.Paint==0x677679)&&
                FMath::Abs(F.B.Z-F.A.Z-156)<1&&FMath::Abs(((F.C-F.B)|Along)-142)<1){
                const FVector C=(F.A+F.C)*.5;
                if(FMath::Abs((P-C)|Along)<=72&&FMath::Abs(P.Z-C.Z)<=79&&FMath::Abs((P-C)|N)<8){Mid=C;break;}
            }
            auto& Old=PanePaint.FindOrAdd(Hit.House);
            for(int I=0;I<H.Faces.Num();I++){
                auto& F=H.Faces[I];
                if(F.Edge!=Face.Edge||!Strike21::Glazed(F.Paint))continue;
                auto Delta=(F.A+F.B+F.C)/3.-Mid;
                if(FMath::Abs(Delta|Along)>105||FMath::Abs(Delta.Z)>105||FMath::Abs(Delta|N)>9)continue;
                Old.Add(I,F.Paint);F.Paint=0x10161b;
            }
            if(PlanId32==Hit.House)Cancel32();
            RenderBatch(BlockId[Hit.House],false);
        }else{
            // Locate the original pane so a corner hit also removes distant clipped
            // fragments and the mirrored interior face without touching neighbours.
            FVector Center=P;
            bool Standard=false;
            if(!Metal){
                const auto& H=Houses[Hit.House];
                for(const auto& F:H.Faces){
                    if((F.Paint!=0x35444a&&F.Paint!=0x677679)||FMath::Abs(F.B.Z-F.A.Z-156)>.5)continue;
                    auto Mid=(F.A+F.C)*.5;
                    if(FMath::Abs((P-Mid)|N)<53&&FMath::Abs(P.Z-Mid.Z)<79&&
                       FMath::Abs((P-Mid)|(N^FVector::UpVector))<72){Center=Mid;Standard=true;break;}
                }
            }
            auto Cut=[&](UProceduralMeshComponent* M,int J){
                auto* Source=M->GetProcMeshSection(J);
                if(!Source)return;
                auto Copy=*Source;
                auto& Index=Copy.ProcIndexBuffer;
                auto T=M->GetComponentTransform();
                auto Local=T.InverseTransformPosition(P),Axis=T.InverseTransformVectorNoScale(N);
                auto V=[&](int K){return Copy.ProcVertexBuffer[Index[K]].Position;};
                for(int K=Index.Num()-3;K>=0;K-=3){
                    auto A=V(K),B=V(K+1),C=V(K+2);
                    auto Mid=(A+B+C)/3.;
                    if(FMath::Abs(((B-A)^(C-A)).GetSafeNormal()|Axis)<.79)continue;
                    if(Standard){
                        auto Delta=T.TransformPosition(Mid)-Center;
                        if(FMath::Abs(Delta|N)>52||FMath::Abs(Delta.Z)>79||FMath::Abs(Delta|(N^FVector::UpVector))>72)continue;
                    }else if(FMath::Abs((Mid-Local)|Axis)>25||(!Metal&&FVector::Distance(Local,Mid)>118))continue;
                    Index.RemoveAt(K,3,EAllowShrinking::No);
                }
                if(Index.Num()==Source->ProcIndexBuffer.Num())return;
                if(Metal&&!Cars[Hit.Car].Broken&&!CarPanes.Contains(M))CarPanes.Add(M,Source->ProcIndexBuffer);
                M->SetProcMeshSection(J,Copy);
            };
            if(Metal){
                auto& C=Cars[Hit.Car];
                if(C.Broken){C.Glass=true;C.Shell->ClearMeshSection(Hit.Section);}
                else Cut(C.Shell,Hit.Section);
            }else for(auto& Part:Houses[Hit.House].Parts){
                auto* M=Cast<UProceduralMeshComponent>(Part.Body);
                if(!M||Part.Loose||M->Bounds.GetBox().ComputeSquaredDistanceToPoint(Center)>160*160)continue;
                for(int J=0;J<M->GetNumSections();J++)for(auto G:Strike21::Glass)
                    if(M->GetMaterial(J)==Paint(G)){Cut(M,J);break;}
            }
        }
        CarAudioGlass(P);
    }else{
        // Recess and torn edge are built in the local plane of the rendered surface.
        if(Scars.Num()>=384){
            if(auto* Old=Scars[0].Mark.Get())Old->Destroy();
            Scars.RemoveAt(0);
        }
        auto* A=GetWorld()->SpawnActor<AActor>();
        auto* M=NewObject<UProceduralMeshComponent>(A);A->SetRootComponent(M);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);M->SetCastShadow(false);M->RegisterComponent();
        for(int J=0;J<2;J++){
            TArray<FVector> V,Normals;TArray<int32> Idx;
            V.Add({0,0,J*.18});
            for(int K=0;K<13;K++){
                double R=(Metal?2.7:4.6)*(J?.55:1.)*FMath::FRandRange(.72,1.23);
                double Angle=2*PI*K/13;
                V.Add({R*FMath::Cos(Angle),R*FMath::Sin(Angle),J*.18});
                Idx.Append({0,(K+1)%13+1,K+1});
            }
            Normals.Init(FVector::UpVector,V.Num());
            M->CreateMeshSection(J,V,Idx,Normals,{},TArray<FColor>(),{},false);
            M->SetMaterial(J,Paint(J?0x100e0c:Metal?0x97928b:Hit.Brick?0x86482e:0x6c6761));
        }
        A->SetActorLocationAndRotation(P+N*.53,FRotationMatrix::MakeFromZ(N).Rotator());
        A->AttachToComponent(Hit.Surface,FAttachmentTransformRules::KeepWorldTransform);
        Scars.Add({A,Hit.House});
    }
    int Count=Hit.Glass?52:Metal?3:11;
    for(int I=0;I<Count&&Splinters.Num()<192;I++){
        auto& Chip=Splinters.AddDefaulted_GetRef();
        Chip.Dust=!Metal&&!Hit.Glass&&I<3;
        const double R=FMath::FRandRange(.55,1.55);
        const uint32 Tint=Hit.Glass?(I%2?0xa3c6d9:0xe5f5ff):Metal?0xbab0a0:Hit.Brick?(I%2?0x995039:0xc58158):0xa59d92;
        if(Hit.Glass){
            auto* Shard=GetWorld()->SpawnActor<AActor>();
            auto* Mesh=NewObject<UProceduralMeshComponent>(Shard);
            Shard->SetRootComponent(Mesh);Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetCastShadow(false);Mesh->RegisterComponent();
            const double W=R*FMath::FRandRange(1.2,5.2),L=R*FMath::FRandRange(3.,10.);
            TArray<FVector> V={{-W,-L*.42,0},{W,-L*.31,0},{W*FMath::FRandRange(-1.,1.),L,0}};
            V.Append(TArray<FVector>{V[0],V[1],V[2]});
            TArray<FVector> Normals;Normals.Init(FVector::UpVector,6);
            for(int J=3;J<6;J++)Normals[J]=-FVector::UpVector;
            Mesh->CreateMeshSection(0,V,{0,2,1,3,4,5},Normals,{},TArray<FColor>(),{},false);
            Mesh->SetMaterial(0,Paint(Tint));
            Shard->SetActorLocationAndRotation(P+N*3.,FRotationMatrix::MakeFromZ(N).Rotator());
            Chip.Actor=Shard;Chip.Spin=FMath::VRand()*850.;
            Chip.V=N*FMath::FRandRange(95.,340.)+(N^FVector::UpVector)*FMath::FRandRange(-290.,290.)+FVector(0,0,FMath::FRandRange(-95.,295.));
            continue;
        }
        auto* A=Detail(nullptr,P+N*2.,FVector(R*2,R*1.4,R*3.5),Tint);
        Chip.Actor=A;
        auto* M=A->GetStaticMeshComponent();M->SetCastShadow(false);
        Chip.Spin=FMath::VRand()*750.;
        Chip.V=N*FMath::FRandRange(85.,240.)+FMath::VRand()*175+FVector(0,0,90);
        if(Chip.Dust){
            M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
            auto* Mat=M->CreateDynamicMaterialInstance(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_Plume.M_Plume")));
            if(Mat)Mat->SetScalarParameterValue(TEXT("Fade"),.52f);
            Chip.V=N*55+FMath::VRand()*42+FVector(0,0,26);
        }
    }
}

void ARangeGameMode::StepFragments(float Dt)
{
    for(int I=Splinters.Num()-1;I>=0;I--){
        auto& C=Splinters[I];C.Age+=Dt;
        auto* A=C.Actor;
        if(C.Age>.85f){A->Destroy();Splinters.RemoveAtSwap(I);continue;}
        const auto P=A->GetActorLocation();
        if(C.Dust){
            const auto Eye=GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation();
            A->SetActorRotation(FRotationMatrix::MakeFromZ(Eye-P).Rotator());
            A->SetActorScale3D(FVector(.18+1.12*FMath::Sqrt(C.Age)));
            auto* M=Cast<AStaticMeshActor>(A)->GetStaticMeshComponent();
            if(auto* Mat=Cast<UMaterialInstanceDynamic>(M->GetMaterial(0))){
                Mat->SetVectorParameterValue(TEXT("State"),FLinearColor(C.Age,0,C.Spin.X*.001));
                Mat->SetScalarParameterValue(TEXT("Fade"),.54f*(1-C.Age/.85f));
            }
        }else{
            C.V.Z-=980*Dt;
            A->AddActorLocalRotation(FRotator(C.Spin.X*Dt,C.Spin.Y*Dt,C.Spin.Z*Dt));
        }
        A->SetActorLocation(P+C.V*Dt);
    }
}

void ARangeGameMode::BindScars(int House)
{
    for(auto& S:Scars)if(S.House==House)if(auto* A=S.Mark.Get()){
        UPrimitiveComponent* Best=nullptr;double Score=1.e8;
        for(auto& Part:Houses[House].Parts)if(Part.Body){
            double D=Part.Body->Bounds.GetBox().ComputeSquaredDistanceToPoint(A->GetActorLocation());
            if(D<Score){Best=Part.Body;Score=D;}
        }
        if(Best&&Score<2500)A->AttachToComponent(Best,FAttachmentTransformRules::KeepWorldTransform);
        else A->Destroy();
    }
}
void ARangeGameMode::ClearStrikes(TSet<int>& Changed)
{
    for(auto& S:Scars)if(auto* A=S.Mark.Get())A->Destroy();
    Scars.Reset();
    for(auto& Chip:Splinters)Chip.Actor->Destroy();
    Splinters.Reset();
    for(auto& Entry:PanePaint){
        for(auto& F:Entry.Value)Houses[Entry.Key].Faces[F.Key].Paint=F.Value;
        Changed.Add(BlockId[Entry.Key]);
    }
    PanePaint.Reset();
    for(auto& C:Cars)RestoreGlazing(C);
}

void ARangeGameMode::TestStrikes()
{
    int F=++StrikeFrame;
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto Look=[&](FVector Eye,FVector End){
        PC->GetPawn()->SetActorLocation(Eye);
        PC->SetControlRotation((End-Eye).Rotation());
    };
    auto Check=[&](bool Pass,const TCHAR* Label){
        StrikeOK&=Pass;
        UE_LOG(LogTemp,Display,TEXT("Strike check %s %d"),Label,Pass);
    };
    const auto Pivot=Turret->GetComponentLocation();
    if(F==1){
        Check(TraverseLoop&&ElevationLoop&&Effects.Num()==12&&Effects[10]&&Effects[11],TEXT("audio"));
        AimAt(Pivot+FVector(0,0,-200));Check(AimLimit&&BarrelPitch>=-4&&Muzzle.Z>50,TEXT("nadir"));
        AimAt(Pivot+FVector(0,-500,5000));Check(AimLimit&&BarrelPitch<=28,TEXT("zenith"));
        AimAt(Pivot+FVector(2300,-2000,180));
        Check(!AimLimit,TEXT("normal"));
        const auto Before=Barrel->GetForwardVector();
        SightLine(Pivot+FVector(0,970,300),FVector(0,-810,-450).GetSafeNormal(),true);
        Check(AimLimit&&!Flying&&Before.Equals(Barrel->GetForwardVector(),.001),TEXT("near"));
        ChaseCamera();
    }
    if(F==2)Check(YawSound>0&&PitchSound>0,TEXT("servos"));
    if(F==42){
        Check(YawSound<.01&&PitchSound<.01,TEXT("stop"));
        const FVector Eye=Pivot+FVector(298,0,0);
        auto Base=RifleTrace21(Eye,{0,-1,0});
        int Id=Base.House;
        if(Id<0)for(int J=-8;J<=8&&Id<0;J++)Id=RifleTrace21(Eye,FVector(J*.07,-1,.1).GetSafeNormal()).House;
        Check(Id>=0,TEXT("building"));
        if(Id<0){FPlatformMisc::RequestExitWithStatus(false,1);return;}
        TestHome=Id;
        double Best=1.e12;
        for(auto& Face:Houses[Id].Faces){
            if(!Strike21::Glazed(Face.Paint)||FMath::Abs(Face.B.Z-Face.A.Z-156)>.5)continue;
            auto Mid=(Face.A+Face.C)*.5;
            auto N=((Face.C-Face.A)^(Face.B-Face.A)).GetSafeNormal();
            if((N|(Eye-Mid))<0)N=-N;
            auto P=Mid+(Face.C-Face.B).GetSafeNormal()*24;
            double Score=FVector::DistSquared(P,Eye);
            if(Score>=Best)continue;
            auto Hit=RifleTrace21(P+N*480,-N);
            if(Hit.House==Id&&Hit.Glass){TestOut=N;TestPane=P;Best=Score;}
        }
        Check(Best<1.e12,TEXT("glass"));
        if(Best>=1.e12){FPlatformMisc::RequestExitWithStatus(false,1);return;}
        Look(TestPane+TestOut*480,TestPane);
    }
    if(F==49){
        auto Eye=TestPane+TestOut*480;
        auto Hit=RifleTrace21(Eye,-TestOut);
        RifleImpact(Hit,Eye);
        Check(PanePaint.Num()>0&&!RifleTrace21(Eye,-TestOut).Glass&&GlassLevel>Strike21::Volume(9000)*10,TEXT("shatter"));
    }
    if(F==53)FScreenshotRequest::RequestScreenshot(TEXT("Window21.png"),true,false);
    if(F==55){
        auto Eye=TestPane+TestOut*480;
        Check(!RifleTrace21(Eye,-TestOut).Surface,TEXT("no marks on broken glass"));
        StartPhysics(TestHome);
        auto CheckOpen=[&](FVector Pt){
            auto H=RifleTrace21(Pt+TestOut*420,-TestOut);
            return H.Dist>444||!H.Surface;
        };
        Check(CheckOpen(TestPane),TEXT("opening after physics"));
        bool TestBroken22=false;
        for(const auto& Face:Houses[TestHome].Faces){
            if(!Strike21::Glazed(Face.Paint)||FMath::Abs(Face.B.Z-Face.A.Z-156)>.5)continue;
            auto Mid=(Face.A+Face.C)*.5;
            if(FMath::Abs((Mid-TestPane)|TestOut)>3)continue;
            auto Across=(Face.C-Face.B).GetSafeNormal();
            auto Target=Mid+Across*40-FVector(0,0,29);
            auto Start=Target+TestOut*420;
            auto H=RifleTrace21(Start,-TestOut);
            if(!H.Glass||H.House!=TestHome||FMath::Abs(H.Dist-420)>4)continue;
            RifleImpact(H,Start);
            Check(CheckOpen(Target)&&CheckOpen(Mid-Across*38+FVector(0,0,61)),TEXT("both sides clear"));
            Look(Start,Target);
            TestBroken22=true;break;
        }
        Check(TestBroken22,TEXT("active window"));
    }
    if(F==66)FScreenshotRequest::RequestScreenshot(TEXT("Broken22.png"),true,false);
    if(F==70){
        const auto Across=TestOut^FVector::UpVector;
        for(int J=0;J<5;J++){
            FVector P=TestPane+FVector(0,0,122.+(J%2)*12)+Across*(J*15.-30);
            auto Eye=P+TestOut*325;
            auto Hit=RifleTrace21(Eye,-TestOut);
            if(Hit.Surface&&!Hit.Glass&&Hit.House==TestHome)RifleImpact(Hit,Eye);
        }
        Check(Scars.Num()>=3&&Splinters.ContainsByPredicate([](const auto& C){return C.Dust;}),TEXT("wall"));
        TestBrick=TestPane+FVector(0,0,122);Look(TestBrick+TestOut*325,TestBrick);
    }
    if(F==75)FScreenshotRequest::RequestScreenshot(TEXT("Brick21.png"),true,false);
    if(F==97){
        auto& C=Cars[0];C.Root->GetOwner()->SetActorHiddenInGame(false);
        const FVector Pos=Pivot+FVector(0,-1100,0);
        C.Root->SetWorldLocationAndRotation(Pos,FRotator::ZeroRotator);
        const FVector Eye=Pos+FVector(0,535,15);
        Look(Eye,Pos);
        bool Window=false,Door=false;
        for(int Z=-34;Z<72;Z+=5){
            for(int X=-74;X<=74;X+=12){
                const auto H=RifleTrace21(Eye,(Pos+FVector(X,85,Z)-Eye).GetSafeNormal());
                if(H.Car!=0)continue;
                if(H.Glass&&!Window){Window=true;RifleImpact(H,Eye);}
                else if(!Door&&!H.Glass&&Z<0){Door=true;RifleImpact(H,Eye);}
            }
            if(Door&&Window)break;
        }
        Check(Door&&Window&&CarPanes.Contains(C.Shell),TEXT("car"));
        if(Door){
            auto* A=Scars.Last().Mark.Get();const auto Old=A->GetActorLocation();
            C.Root->AddWorldOffset({35,0,0});
            Check(A->GetActorLocation().Equals(Old+FVector(35,0,0),.1),TEXT("moving"));
        }
    }
    if(F==102)FScreenshotRequest::RequestScreenshot(TEXT("Car21.png"),true,false);
    if(F==117){
        ResetCity();
        Check(Scars.IsEmpty()&&CarPanes.IsEmpty()&&PanePaint.IsEmpty(),TEXT("reset"));
        UE_LOG(LogTemp,Display,TEXT("StrikeTest %s"),StrikeOK?TEXT("PASS"):TEXT("FAIL"));
        FPlatformMisc::RequestExitWithStatus(false,StrikeOK?0:1);
    }
}
