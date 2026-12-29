#include "RangeGameMode.h"
#include "ProceduralMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

AStaticMeshActor* ARangeGameMode::Detail(USceneComponent* Base,FVector Offset,FVector Size,uint32 Color,bool Round)
{
    auto* A=Box(Offset,Size);
    auto* M=A->GetStaticMeshComponent();
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if(Round)M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
    M->SetMaterial(0,Paint(Color));
    if(Base){
        A->AttachToComponent(Base,FAttachmentTransformRules::KeepWorldTransform);
        A->SetActorRelativeLocation(Offset);
        A->SetActorRelativeRotation(FRotator::ZeroRotator);
    }
    return A;
}

void ARangeGameMode::BuildTank()
{
    const FVector Base(-1260,620,-4);
    const FRotator Heading(0,-25,0);
    for(int I=0;I<3;I++){
        auto* Pivot=GetWorld()->SpawnActor<AActor>();
        auto* Root=NewObject<USceneComponent>(Pivot);
        Pivot->SetRootComponent(Root);
        Root->RegisterComponent();
        if(I==0){
            HullRoot=Root;
            Root->SetWorldLocationAndRotation(Base,Heading);
            LoadSceneMesh(TEXT("Chassis23"),Root);LoadSceneMesh(TEXT("Hull26"),Root);
        }else{
            if(I==1)Turret=Root;else Barrel=Root;
            Root->SetWorldLocation(Base+FVector(0,0,184));
            LoadSceneMesh(I==1?TEXT("Turret23"):TEXT("Gun23"),Root);
            LoadSceneMesh(I==1?TEXT("Tower26"):TEXT("Sleeve26"),Root);
        }
    }
    BuildTracks();
    Detail(Turret,{-140,-83,86},{3,3,145},0x34352f,true);
    Detail(Turret,{-140,-83,159},{5,5,4},0x928053,true);
    Banner=NewObject<UProceduralMeshComponent>(Turret->GetOwner());
    Banner->SetupAttachment(Turret);
    Banner->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Banner->RegisterComponent();
    WaveBanner(0);
    Tracer=Detail(nullptr,FVector::ZeroVector,{85,12,12},0xffbc3c);
    Tracer->SetActorHiddenInGame(true);
    Flash=NewObject<UPointLightComponent>(Tracer);
    Flash->SetMobility(EComponentMobility::Movable);
    Flash->SetLightColor(FLinearColor(1,.42f,.09f));
    Flash->SetAttenuationRadius(650);
    Flash->SetIntensity(0);Flash->RegisterComponent();
    auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Mist=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_Plume.M_Plume"));
    for(int I=0;I<42;I++){
        auto* A=Detail(nullptr,FVector::ZeroVector,{8,3,3},I%4==0?0xffc456:I%3?0x654933:0x515256);
        A->SetActorHiddenInGame(true);Spray.Add(A);
    }
    for(int I=0;I<18;I++){
        auto* A=Detail(nullptr,FVector::ZeroVector,{10,10,10},I%2?0x9a9182:0xb4a998);
        A->GetStaticMeshComponent()->SetStaticMesh(Plane);
        A->GetStaticMeshComponent()->CreateDynamicMaterialInstance(0,Mist);
        A->GetStaticMeshComponent()->SetCastShadow(false);
        A->SetActorHiddenInGame(true);
        Dust.Add(A);
    }
    AimAt({-420,0,315});
}

void ARangeGameMode::WaveBanner(float Dt)
{
    const double Speed=FMath::Min(1.,FMath::Abs(double(DriveSpeed))/1100.);
    BannerTime+=Dt*(5.5+Speed*6.);
    FabricFlag(Banner,false);
    if(RivalBanner&&RivalHP>0&&TargetVisible)FabricFlag(RivalBanner,true);
}
void ARangeGameMode::FabricFlag(UProceduralMeshComponent* Cloth,bool Russian)
{
    const double Speed=Russian?0.:FMath::Min(1.,FMath::Abs(double(DriveSpeed))/1100.);
    int Stripes=Russian?3:2;
    for(int Band=0;Band<Stripes;Band++){
        TArray<FVector> V,N;
        TArray<int32> I;
        const auto Drape=[&](double U,double W){
            const double Wave=U*8-BannerTime+W*.78;
            const double Ripple=U*(FMath::Sin(Wave)*8+FMath::Sin(1.8*Wave)*2.3);
            return FVector(-140-(48+36*Speed)*U+Ripple*.7,-83-(71-35*Speed)*U-Ripple*.65,
                155-58*W-U*(10-7*Speed)+U*4*FMath::Cos(Wave));
        };
        constexpr int Cols=20,Rows=4;
        for(int R=0;R<=Rows;R++)for(int C=0;C<=Cols;C++){
            double U=double(C)/Cols,W=(Band+double(R)/Rows)/Stripes;
            const int K=V.Add(Drape(U,W));
            N.Add(((Drape(U,W+.01)-V[K])^(Drape(U+.01,W)-V[K])).GetSafeNormal());
            if(C&&R){
                int A=K-Cols-2,B=K-Cols-1;
                I.Append({A,B,K,A,K,K-1});
            }
        }
        int Num=V.Num(),Count=I.Num();
        for(int J=0;J<Num;J++){FVector P=V[J],Normal=N[J];V.Add(P);N.Add(-Normal);}
        for(int J=Count-1;J>=0;J--){int Index=I[J]+Num;I.Add(Index);}
        if(!Cloth->GetProcMeshSection(Band)){
            Cloth->CreateMeshSection(Band,V,I,N,{},TArray<FColor>(),{},false);
            Cloth->SetMaterial(Band,Paint(Russian?(Band==0?0xffffff:Band==1?0x0039a6:0xd52b1e):(Band?0xffd700:0x0057b7)));
        }else Cloth->UpdateMeshSection(Band,V,N,{},TArray<FColor>(),{});
    }
}

void ARangeGameMode::AimAt(FVector Target)
{
    if(PartHP[3]<=0)return;
    LastAim=Target;
    const FVector D=Target-Turret->GetComponentLocation();
    const auto Local=HullRoot->GetComponentQuat().UnrotateVector(D);
    const auto Wanted=Local.Rotation();
    const bool Close=Local.Size2D()<590.;
    const auto Facing=HullRoot->GetComponentQuat().UnrotateVector(Turret->GetForwardVector());
    PoseGun(Close?Facing.Rotation().Yaw:Wanted.Yaw,Wanted.Pitch);
    AimLimit=Close||FMath::Abs(BarrelPitch-Wanted.Pitch)>.02;
}

void ARangeGameMode::PoseGun(float Yaw,float Pitch)
{
    const auto Hull=HullRoot->GetComponentQuat();
    const FVector Pivot=Turret->GetComponentLocation();
    const auto Base=Hull*FRotator(0,Yaw,0).Quaternion();
    Turret->SetWorldRotation(Base);
    float Low=FMath::Abs(Yaw)>115?-2.f:-4.f;
    FCollisionQueryParams Q;
    // Maintain clearance over the road while the suspension pitches the hull.
    for(double X:{215.,375.,568.}){
        const auto P=Pivot+Base.GetForwardVector()*X;
        const double FloorZ=RoadHeight(P-FVector(0,0,160),Q);
        Low=FMath::Max(Low,float(FMath::RadiansToDegrees(FMath::Atan2(FloorZ+26-P.Z,X))));
    }
    BarrelPitch=FMath::Clamp(Pitch,FMath::Min(Low,28.f),28.f);
    const auto Gun=Hull*FRotator(BarrelPitch,Yaw,0).Quaternion();
    Barrel->SetWorldLocationAndRotation(Pivot-Gun.GetForwardVector()*RecoilTime*100,Gun);
    Muzzle=Barrel->GetComponentLocation()+Gun.GetForwardVector()*568;
}

void ARangeGameMode::Fire(FVector Target)
{
    if(!PartHP[3]){Status=TEXT("Башня заклинена  ·  E  Покинуть танк");return;}
    if(Flying||Cooldown>0||HullHP<=0||LockTime>0)return;
    AimAt(Target);
    // Suppression starts at impact, after the projectile reaches the opening.
    FootRocket=false;Travel=Muzzle;
    FHitResult Near;
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
    if(GetWorld()->LineTraceSingleByChannel(Near,Turret->GetComponentLocation(),Muzzle,ECC_Visibility,Q))
        Travel=Turret->GetComponentLocation();
    const double Distance=FVector::Distance(Target,Muzzle);
    Velocity=Barrel->GetForwardVector()*FMath::Clamp(Distance*1.7,3100.,340000.);
    Cue(2,.82f);
    Flying=true; FlightAge=0; RecoilTime=.23f;Cooldown=.88f+.011f*(100-PartHP[3]);Shots++;
    Tracer->SetActorLocationAndRotation(Travel,Velocity.Rotation());
    Tracer->SetActorHiddenInGame(false);
    Status=FString::Printf(TEXT("Выстрел %d"),Shots);
}

int ARangeGameMode::SoftTarget(FVector From,FVector To,FVector& Point) const
{
    int Best=-1;
    double Limit=FVector::Distance(From,To);
    const auto Ray=(To-From).GetSafeNormal();
    auto Check=[&](FVector Base,double Height,double Radius,int Index){
        // Intersect a finite vertical cylinder, including frames that start inside.
        const auto O=From-Base;
        double Along=0,Far=Limit;
        double A=Ray.SizeSquared2D(),B=O.X*Ray.X+O.Y*Ray.Y,C=O.SizeSquared2D()-Radius*Radius;
        if(A>1.e-12){
            double Disc=B*B-A*C;if(Disc<0)return;
            const double Root=FMath::Sqrt(Disc);
            Along=FMath::Max(0.,(-B-Root)/A);Far=FMath::Min(Far,(-B+Root)/A);
        }else if(C>0)return;
        if(FMath::Abs(Ray.Z)>1.e-9){
            double Low=-O.Z/Ray.Z,High=(Height-O.Z)/Ray.Z;
            if(Low>High)Swap(Low,High);
            Along=FMath::Max(Along,Low);Far=FMath::Min(Far,High);
        }else if(O.Z<0||O.Z>Height)return;
        if(Along>Far||Along>=Limit)return;
        Limit=Along;Point=From+Ray*Along;Best=Index;
    };
    for(int I=0;I<Trees.Num();I++){
        const auto& T=Trees[I];if(T.Fallen)continue;
        double T0=FMath::Clamp(((T.Foot-From)|Ray),0.,Limit);
        if(FVector::DistSquared(From+T0*Ray,T.Foot)>FMath::Square(T.Length+60))continue;
        Check(T.Foot,T.Length,T.Radius+5,I);
    }
    if(Hostiles&&Running&&Runner.Model)Check(Runner.Model->GetComponentLocation()-FVector(0,0,140),171,34,-2);
    if(Hostiles&&!Guards.IsEmpty()&&Guards[0].House>=0&&Guards[0].Exposure>.6)
        Check(Guards[0].Model->GetComponentLocation()-FVector(0,0,52),83,32,-3);
    return Best;
}

void ARangeGameMode::AdvanceShot(float Delta)
{
    Cooldown=FMath::Max(0.f,Cooldown-Delta);
    RecoilTime=Cooldown>0?FMath::Max(0.f,RecoilTime-Delta):0;
    Barrel->SetWorldLocation(Turret->GetComponentLocation()-Barrel->GetForwardVector()*RecoilTime*100);
    BlastAge+=Delta;
    if(Flying){
        FlightAge+=Delta;
        FHitResult H;
        FCollisionQueryParams Params;
        Params.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
        const FVector End=Travel+Velocity*Delta;
        bool Solid=GetWorld()->LineTraceSingleByChannel(H,Travel,End,ECC_Visibility,Params);
        FVector Spot;
        int Soft=SoftTarget(Travel,Solid?H.ImpactPoint:End,Spot);
        if(Soft!=-1){
            Flying=false;Blast=Spot;BlastAge=0;BurstAxis=-Velocity.GetSafeNormal();
            SoftKind=Soft<0?3:Trees[Soft].Pole?2:1;
            if(Soft>=0)ShotTree(Soft,Velocity);
            else{
                if(Soft==-2){Down25();}
                else{
                    auto& G=Guards[0];
                    FHitResult Wall;
                    if(GetWorld()->LineTraceSingleByChannel(Wall,G.Home+G.Out*72,G.Home-G.Out*95,ECC_Visibility,Params))
                        DamageHouse(Wall.GetComponent(),Wall.ImpactPoint,Velocity.GetSafeNormal());
                    else if(auto* Support=WindowSupport(G.House,G.Home,G.Out))
                        DamageHouse(Support,G.Home-FVector(0,0,100),Velocity.GetSafeNormal());
                    WindowFall();
                }
            }
            Cue(3,.89f);SuppressWindows(Blast);
            Status=SoftKind==1?TEXT("Дерево повалено"):SoftKind==2?TEXT("Фонарь сбит"):TEXT("Цель поражена");
        }else if(Solid){
            Blast=H.ImpactPoint;BlastAge=0;SoftKind=0;BurstAxis=H.ImpactNormal;
            SuppressWindows(Blast);
            if(Running&&FVector::Dist(Blast,Runner.Home)<325){
                FCollisionQueryParams Ray;
                Ray.AddIgnoredActor(Runner.Model->GetOwner());
                if(!GetWorld()->LineTraceTestByChannel(Blast+H.ImpactNormal*8,Runner.Home,ECC_Visibility,Ray)){
                    Down25();
                }
            }
            if(Opponent&&H.GetActor()==Opponent->GetOwner())HitRival(Blast,H.ImpactNormal);
            else if(BTRHP>0&&H.GetActor()==BTRActor)HitBTR(Blast,H.ImpactNormal);
            else Impact(H.GetComponent(),Blast,Velocity.GetSafeNormal());
            Flying=false;
        }else if(FlightAge>3.5f){Flying=false;Status=TEXT("Промах");}
        Travel=End;
        Tracer->SetActorLocation(End);
        Tracer->SetActorHiddenInGame(!Flying);
    }
    if(BlastAge>3.5&&!Flying&&!Flash->IsVisible())return;
    Flash->SetVisibility(Flying||BlastAge<3.5);
    Flash->SetWorldLocation(Flying?Travel:Blast+BurstAxis*50+FVector(0,0,42));
    Flash->SetIntensity(Flying?12000.f:710000.f*FMath::Max(0.f,1-BlastAge*5));
    for(int I=0;I<Spray.Num();I++){
        auto* A=Spray[I];
        double T=BlastAge;
        bool Spark=SoftKind==2||I%5==0;
        double Angle=I*2.39996+Shots;
        auto D=FVector(FMath::Cos(Angle),FMath::Sin(Angle),.18+(I%9)*.135);
        FVector V=(D+BurstAxis*.45)*(Spark?915.:425.)*(.61+(I%7)*.11);
        FVector P=Blast+V*T-FVector(0,0,490*T*T);
        bool Show=T<(Spark?.44:1.58)&&P.Z>-29;
        A->SetActorHiddenInGame(!Show);
        if(Show){
            A->SetActorLocationAndRotation(P,Spark?(V-FVector(0,0,980*T)).Rotation():FRotator(I*64+T*550,I*31+T*212,T*311));
            A->SetActorScale3D(Spark?FVector(.24,.015,.015):FVector(SoftKind==1?.19:.081,.038,.03));
            if(T<.1)A->GetStaticMeshComponent()->SetMaterial(0,Paint(Spark?0xffb63c:SoftKind==1?0x654328:0x61584a));
        }
    }
    for(int I=0;I<Dust.Num();I++){
        auto* A=Dust[I];
        const bool Hot=I<5,LowRing=I>=13;
        const float T=BlastAge/(Hot?.33f:LowRing?1.65f:2.45f+I*.07f);
        A->SetActorHiddenInGame(T>=1);
        if(T>=1)continue;
        const float Radius=(Hot?103:LowRing?395:186)*(1-FMath::Exp(-T*6));
        const FVector Center=Blast+BurstAxis*Radius*.37+FVector(FMath::Cos(I*2.4f)*Radius+T*T*76,FMath::Sin(I*2.4f)*Radius,LowRing?T*44:T*(Hot?45+I*48:296+I*19));
        const FVector Eye=GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation();
        A->SetActorLocationAndRotation(Center,FRotationMatrix::MakeFromZ(Eye-Center).Rotator());
        A->SetActorScale3D(FVector((Hot?1.2f:.7f)+(Hot?2.4f:4.1f)*FMath::Sqrt(T)));
        if(auto* Mat=Cast<UMaterialInstanceDynamic>(A->GetStaticMeshComponent()->GetMaterial(0))){
            Mat->SetVectorParameterValue(TEXT("State"),FLinearColor(BlastAge,Hot?1-T*.48f:FMath::Max(0.f,.72f-BlastAge*2.5f),I*.137f));
            Mat->SetScalarParameterValue(TEXT("Fade"),(Hot?.99f:LowRing?.38f:.68f)*(1-T));
        }
    }
}


void ARangeGameMode::ParkTank()
{
    SurfaceReady=false;DriveSpeed=0;Following=false;Orbit=0;Zoom=960;Elevation=15;
    HullRoot->SetWorldLocationAndRotation({-1260,620,-4},FRotator(0,-25,0));
    Turret->SetWorldLocation({-1260,620,180});Barrel->SetWorldLocation({-1260,620,180});
    AimAt({-420,0,315});
}

void ARangeGameMode::MoveHull(float Dt,float Gas,float Steer)
{
    if(!HullRoot)return;
    if(HullHP<=0){DriveSpeed=0;return;}
    if(HullHP<=75){Gas*=HullHP<=30?.34f:HullHP<=60?.53f:.82f;Steer*=HullHP<=30?.4f:HullHP<=60?.6f:.9f;}
    Dt=FMath::Min(Dt,.08f);
    // Resolve steering as separate belt commands. A stalled track anchors its side.
    const float Motor=PartHP[2]*.01f;
    const float Scale=Gas<0?660.f:1450.f;
    const float YawRate=FMath::DegreesToRadians(52.f);
    const float Left=(Gas*Scale+Steer*137*YawRate)*PartHP[0]*.01f;
    const float Right=(Gas*Scale-Steer*137*YawRate)*PartHP[1]*.01f;
    const float Goal=(Left+Right)*.5f*Motor;
    DriveSpeed=FMath::FInterpConstantTo(DriveSpeed,Goal,Dt,(Goal==0||Goal*DriveSpeed<0)?900.f:650.f);
    Steer=FMath::Clamp((Left-Right)*Motor/(274*YawRate),-1.f,1.f);
    if(!PartHP[0]||!PartHP[1]){
        DriveSpeed=FMath::Clamp(DriveSpeed,-137*YawRate,137*YawRate);
        Steer=(!PartHP[0]?-1.f:1.f)*DriveSpeed/(137*YawRate);
        if(!PartHP[0]&&!PartHP[1])DriveSpeed=Steer=0;
    }
    if(DriveSpeed==0&&Steer==0)return;
    const auto Old=HullRoot->GetComponentLocation();
    FRotator Yaw(0,HullRoot->GetComponentRotation().Yaw,0);
    Yaw.Yaw+=Steer*Dt*52;
    FVector Next=Old+Yaw.Vector()*DriveSpeed*Dt;
    Next.Z=Old.Z;
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
    const FVector Lift(0,0,121);
    FHitResult Block;
    const bool Stop=Next.X < -271000||Next.X>217000||Next.Y< -319000||Next.Y>335000||OverWater(Next)||
        GetWorld()->SweepSingleByChannel(Block,Old+Lift,Next+Lift,Yaw.Quaternion(),ECC_Vehicle,FCollisionShape::MakeBox(FVector(288,172,77)),Q);
    if(Stop&&Block.GetComponent()&&FMath::Abs(DriveSpeed)>135&&FindHouse(Block.GetComponent(),Block.ImpactPoint)>=0){
        Ram=true;
        const FVector Dir=Yaw.Vector()*FMath::Sign(DriveSpeed);
        if(DamageHouse(Block.GetComponent(),Block.ImpactPoint,Dir)){
            Breaches++;DriveSpeed*=.69f;
            Blast=Block.ImpactPoint;BlastAge=.015f;
            Status=TEXT("Пролом в стене");
        }
        Ram=false;
        return;
    }
    if(Stop){
        DriveSpeed=0;Status=TEXT("Препятствие · сдайте назад");
        if(Steer==0||GetWorld()->OverlapBlockingTestByChannel(Old+Lift,Yaw.Quaternion(),ECC_Vehicle,FCollisionShape::MakeBox(FVector(288,172,77)),Q))return;
        Next=Old;
    }
    const double Travelled=(Next-Old)|Yaw.Vector();
    const double Turn=FMath::DegreesToRadians(FRotator::NormalizeAxis(Yaw.Yaw-HullRoot->GetComponentRotation().Yaw));
    AnimateTracks(Travelled,Turn);
    Motion=FMath::Max(Motion,FMath::Abs(Steer)*.34f);
    FellTrees(Next,Yaw,FMath::Sign(DriveSpeed));
    HullRoot->SetWorldLocationAndRotation(Next,Yaw);
    Turret->SetWorldLocation(Next+FVector(0,0,184));
    Barrel->SetWorldLocation(Turret->GetComponentLocation());
    if(!Flying)AimAt(LastAim);
}

void ARangeGameMode::ChaseCamera()
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC||!PC->GetPawn())return;
    const auto Yaw=FRotator(0,HullRoot->GetComponentRotation().Yaw+Orbit,0);
    FVector Pivot=Turret->GetComponentLocation()+FVector(0,0,100);
    if(DriveSpeed==0&&FVector::DistSquared(ParkedPivot,Pivot)<.25)Pivot=ParkedPivot;
    else ParkedPivot=Pivot;
    const FRotator View(-Elevation,Yaw.Yaw,0);
    FVector Eye=Pivot-View.Vector()*Zoom;
    FHitResult Block;
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(PC->GetPawn());
    if(GetWorld()->LineTraceSingleByChannel(Block,Pivot,Eye,ECC_Visibility,Q))
        Eye=Block.ImpactPoint+(Pivot-Eye).GetSafeNormal()*50;
    PC->GetPawn()->SetActorLocation(Eye);
    PC->SetControlRotation(View);
}

bool ARangeGameMode::OverWater(FVector P) const
{
    for(int I=0;I+2<Water.Num();I+=3){
        const auto A=Water[I],B=Water[I+1],C=Water[I+2];
        if(P.X<FMath::Min3(A.X,B.X,C.X)||P.X>FMath::Max3(A.X,B.X,C.X)||
           P.Y<FMath::Min3(A.Y,B.Y,C.Y)||P.Y>FMath::Max3(A.Y,B.Y,C.Y))continue;
        const double X=((B-A)^(P-A)).Z,Y=((C-B)^(P-B)).Z,Z=((A-C)^(P-C)).Z;
        if((X>0&&Y>0&&Z>0)||(X<0&&Y<0&&Z<0))return true;
    }
    return false;
}
