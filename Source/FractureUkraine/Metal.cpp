#include "RangeGameMode.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

void ARangeGameMode::Shed(FStreetCar& C,int Mask,bool Glass,FVector Push)
{
    Mask&=~C.Missing;Glass=Glass&&!C.Glass;
    if(Glass){
        CarAudioGlass(C.Pos+FVector(0,0,103));
    }
    if(Mask||Glass){
        C.Missing|=Mask;C.Glass|=Glass;
        CarParts.RemoveAll([](const auto& P){return !P.IsValid();});
        for(int J=0;J<20;J++){
            bool Wheel=J<4; if(Wheel?!(Mask&(1<<J)):!Glass)continue;
            double Side=J%2?1.:-1.;
            FVector Local(Wheel?(J<2?142.:-142.):FMath::RandRange(-115.,105.),Side*(Wheel?90.:80.),Wheel?42.:117.);
            auto* A=Detail(nullptr,C.Pos+C.Dir*Local.X+(FVector::UpVector^C.Dir)*Local.Y+FVector(0,0,Local.Z),
                Wheel?FVector(72,72,26):FVector(6+J%6,3+J%5,1),Wheel?0x202220:0x91bdc4,Wheel);
            A->SetActorRotation(FRotator(0,C.Dir.Rotation().Yaw,90));
            CarParts.Add(A); A->SetLifeSpan(Wheel?25:2.5);
            auto* M=A->GetStaticMeshComponent();
            if(Wheel){
                auto* Rim=Detail(M,FVector::ZeroVector,{44,44,28},0x93999c,true);
                CarParts.Add(Rim);Rim->SetLifeSpan(25);
            }
            M->SetCollisionResponseToAllChannels(ECR_Ignore);
            M->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
            M->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
            M->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            M->SetSimulatePhysics(true);
            M->SetPhysicsLinearVelocity(Push.GetSafeNormal2D()*250+(FVector::UpVector^C.Dir)*Side*FMath::RandRange(220.,530.)+
                C.Dir*FMath::RandRange(-310.,310.)+FVector(0,0,FMath::RandRange(170.,430.)));
            M->SetPhysicsAngularVelocityInDegrees({Side*480,320,100});
        }
    }
}


namespace Sheet14 {
constexpr int NX=17,NY=9,Count=NX*NY;
FVector Local(FVector V,FVector Dir){return {V|Dir,V|(FVector::UpVector^Dir),V.Z};}
FVector Site(int I){return {(I%NX-8)*28.,(I/NX-4)*24.,0};}
double HardHeight(FVector P,double Roof){
    double Engine=FMath::Clamp((P.X-68.)/68.,0.,1.)*FMath::Clamp((103.-FMath::Abs(P.Y))/42.,0.,1.);
    double Axle=FMath::Max(0.,1.-FMath::Abs(FMath::Abs(P.X)-142.)/48.);
    double Sill=FMath::Clamp((FMath::Abs(P.Y)-48.)/42.,0.,1.);
    return 43.+23.*Engine+9.*Axle+8.*Sill+(Roof>190?13.:0.);
}
template<class A> FVector Sample(const A& Grid,FVector P){
    double X=FMath::Clamp(8+P.X/28,0.,15.99999),Y=FMath::Clamp(4+P.Y/24,0.,7.99999);
    int I=int(Y)*NX+int(X);
    auto Row=[&](int K){return FMath::Lerp(Grid[K].Shift,Grid[K+1].Shift,X-int(X));};
    return FMath::Lerp(Row(I),Row(I+NX),Y-int(Y));
}
int Tire(FVector P){
    if(FMath::Abs(FMath::Abs(P.X)-142)>38||FMath::Abs(P.Y)<66||P.Z>74)return 0;
    return 1<<((P.X>0?2:0)+(P.Y>0?1:0));
}
}

void ARangeGameMode::FoldCar(FStreetCar& C,int Stage,FVector Push)
{
    if(!Stage){
        Reskin(C,true);
        C.Panels.Empty();C.Original.Empty();C.Skin.Empty();
        C.Shove=C.Shifted=C.ScrapeWait=0;
        C.Glass=C.Broken=false;C.Missing=C.Crush=0;
        C.MaxDent=C.MaxPress=C.ActiveTime=C.MeshTime=0;
        return;
    }
    if(C.Broken||!C.Shell)return;
    const bool ShotGlass=CarPanes.Contains(C.Shell);
    RestoreGlazing(C);
    if(ShotGlass)C.Glass=true;
    C.Broken=true;C.Crush=1;
    C.Panels.SetNum(Sheet14::Count);
    for(int J=0;J<C.Finish.Num();J++){
        auto& Points=C.Original.AddDefaulted_GetRef();
        auto& Skin=C.Skin.AddDefaulted_GetRef();
        auto* Section=C.Shell->GetProcMeshSection(J);
        if(!Section)continue;
        for(auto I:Section->ProcIndexBuffer)Points.Add(Section->ProcVertexBuffer[I].Position);
        // Bisect long edges so dents can form inside the original flat panels.
        auto Split=[&](auto&& Self,FVector A,FVector B,FVector D,int Level)->void{
            if(Level<9){
                double AB=(A-B).SizeSquared(),BD=(B-D).SizeSquared(),DA=(D-A).SizeSquared();
                double Long=FMath::Max3(AB,BD,DA);
                if(Long>1024){
                    if(Long==BD){Swap(A,B);Swap(B,D);}
                    else if(Long==DA){Swap(A,D);Swap(B,D);}
                    FVector Mid=(A+B)*.5;
                    Self(Self,A,Mid,D,Level+1);Self(Self,Mid,B,D,Level+1);return;
                }
            }
            Skin.Add(A);Skin.Add(B);Skin.Add(D);
        };
        for(int K=0;K+2<Points.Num();K+=3)Split(Split,Points[K],Points[K+1],Points[K+2],0);
        // Rasterise the actual body outline, excluding glass and removable wheels.
        if(C.Finish[J]==Paint(0x1d303b)||C.Finish[J]==Paint(0x272929)||C.Finish[J]==Paint(0x8c9294))continue;
        for(const FVector& V:Skin){
            int X=FMath::Clamp(FMath::RoundToInt(V.X/28)+8,0,16);
            int Y=FMath::Clamp(FMath::RoundToInt(V.Y/24)+4,0,8);
            auto& Node=C.Panels[X+Y*Sheet14::NX];
            Node.Top=FMath::Max(Node.Top,V.Z);
        }
    }
    for(int I=0;I<C.Panels.Num();I++){
        auto& Node=C.Panels[I];
        FVector P=Sheet14::Site(I);
        if(Node.Top<76)Node.Top=FMath::Abs(P.X+26)<90&&FMath::Abs(P.Y)<72?2*C.HalfZ:85.;
    }
}

void ARangeGameMode::Deform(FStreetCar& C,FVector Point,FVector Push,double Speed)
{
    if(!C.Shell)return;
    FoldCar(C,1,Push);
    FVector Hit=Sheet14::Local(Point-C.Pos,C.Dir);
    FVector Axis=Sheet14::Local(Push.GetSafeNormal2D(),C.Dir);
    Hit.X=FMath::Clamp(Hit.X,-224.,224.);Hit.Y=FMath::Clamp(Hit.Y,-96.,96.);
    // Reduced mass of a passenger car against a much heavier vehicle. cm/s to m/s.
    const double Energy=.5*(C.HalfZ>100?2100.:1350.)*FMath::Square(Speed*.01);
    const double Stroke=FMath::Clamp(FMath::Sqrt(Energy/30.),1.,78.);
    const double Radius=48+Stroke*.82;
    C.Dent=Axis;
    for(int I=0;I<C.Panels.Num();I++){
        auto& B=C.Panels[I];
        FVector P=Sheet14::Site(I);
        double Weight=FMath::Max(0.,1.-FVector::DistSquared2D(P,Hit)/(Radius*Radius));
        if(Weight<=0)continue;
        double Amount=Stroke*Weight*Weight;
        // Beyond the elastic travel the panel keeps a permanent set.
        B.Set+=Axis*FMath::Max(0.,Amount-2.5);
        B.Set=B.Set.GetClampedToMaxSize(86.);
        B.Rate+=Axis*(Amount*10.);
        B.Shift+=Axis*(Amount*.42);
        C.MaxDent=FMath::Max(C.MaxDent,B.Set.Size2D());
    }
    int Mask=0;
    for(int J=0;J<4;J++){
        FVector Hub(J<2?-142.:142.,J%2?83.:-83.,0);
        if(Stroke>28&&FVector::Dist2D(Hub,Hit)<Radius+38)Mask|=1<<J;
    }
    Shed(C,Mask,Stroke>17,Push);
    C.ActiveTime=.48;C.MeshTime=0;
}

double ARangeGameMode::PanelTop(const FStreetCar& C,FVector P,bool Belly) const
{
    FVector L=Sheet14::Local(P-C.Pos,C.Dir);
    if(FMath::Abs(L.X)>226||FMath::Abs(L.Y)>97)return -1000.;
    const double X=FMath::Clamp(8+L.X/28,0.,15.9999),Y=FMath::Clamp(4+L.Y/24,0.,7.9999);
    int I=int(X)+Sheet14::NX*int(Y);
    auto Height=[&](int K){
        const auto& B=C.Panels[K];
        // A yielding roof cannot transmit the same load as the engine block.
        double Rigid=Sheet14::HardHeight(Sheet14::Site(K),2*C.HalfZ);
        double Loaded=Rigid+(Belly?19.:0.)+.12*FMath::Max(0.,B.Top-Rigid);
        return FMath::Min(Loaded,B.Top*(1.-B.Shift.Z/(2*C.HalfZ)));
    };
    auto Row=[&](int K){return FMath::Lerp(Height(K),Height(K+1),X-int(X));};
    return C.Pos.Z+FMath::Lerp(Row(I),Row(I+Sheet14::NX),Y-int(Y));
}

void ARangeGameMode::PressCar(FStreetCar& C,double Dt,FVector Hull,FVector F,bool Contact)
{
    if(!C.Broken||(!Contact&&C.ActiveTime<=0))return;
    constexpr int NX=Sheet14::NX;
    FVector R=FVector::UpVector^F,Side=FVector::UpVector^C.Dir;
    int Mask=0;
    const double Roof=C.HalfZ*2;
    const int Steps=FMath::Max(1,FMath::CeilToInt(Dt*120));
    const double H=Dt/Steps;
    for(int I=0;I<C.Panels.Num();I++){
        auto& B=C.Panels[I];B.Load=0;
        if(!Contact)continue;
        FVector P=Sheet14::Site(I),D=C.Pos+C.Dir*P.X+Side*P.Y-Hull;
        double X=FMath::Abs(D|F),Y=FMath::Abs(D|R);
        if(Y>178||X>303)continue;
        // Clearance and contact position move with the sprung hull.
        double TreadLoad=FMath::Clamp((54.-FMath::Abs(Y-137))/24.,0.,1.);
        double Ramp=FMath::Clamp((303.-X)/93.,0.,1.);
        double TreadZ=Hull.Z-C.Pos.Z+(D|F)*Incline+(D|R)*Bank;
        double Clearance=FMath::Max(0.,TreadZ)+31*(1.-TreadLoad)+52*(1.-Ramp);
        // The engine, axles and sills limit permanent compaction even under repeated loads.
        if(Clearance>B.Top)continue;
        double Core=Sheet14::HardHeight(P,Roof)+19.*(1.-TreadLoad);
        double Limit=FMath::Clamp(Clearance,Core,Core+13.);
        B.Load=Roof*FMath::Clamp(1.-Limit/B.Top,0.,.76)*Ramp;
        if(B.Load>B.Set.Z+.1){
            C.ActiveTime=.38;
            if(TreadLoad>.18&&FMath::Abs(FMath::Abs(P.X)-142)<30&&FMath::Abs(P.Y)>64)
                Mask|=1<<((P.X>0?2:0)+(P.Y>0?1:0));
        }
    }
    if(C.ActiveTime<=0)return;
    if(Mask)Shed(C,Mask,true,F);
    double Work=0;
    for(int S=0;S<Steps;S++){
        for(int I=0;I<C.Panels.Num();I++){
            auto& B=C.Panels[I];
            double Old=B.Set.Z;
            if(B.Load>Old){
                // Plastic flow under sustained load, with lateral buckling.
                double Flow=FMath::Min(B.Load-Old,H*Roof*6.4);
                Work+=Flow/Roof;
                B.Set.Z+=Flow;
                FVector P=Sheet14::Site(I);
                B.Set.Y+=Flow*(P.Y/96.)*.095;
                B.Set.X+=Flow*.042*FMath::Sin(P.X*.13+P.Y*.08);
                C.MaxPress=FMath::Max(C.MaxPress,B.Set.Z/Roof);
            }
            FVector Force=(B.Set-B.Shift)*1450.-B.Rate*60.;
            auto Link=[&](int J){Force+=(C.Panels[J].Shift-B.Shift)*110.;};
            if(I%NX)Link(I-1);
            if(I%NX<NX-1)Link(I+1);
            if(I>=NX)Link(I-NX);
            if(I+NX<C.Panels.Num())Link(I+NX);
            B.Rate+=Force*H;
        }
        for(auto& B:C.Panels){
            B.Shift+=B.Rate*H;
            B.Shift.Z=FMath::Clamp(FMath::Max(B.Shift.Z,B.Set.Z-4.),0.,Roof-12.);
        }
    }
    // Energy spent crushing metal is lost from forward motion.
    if(Contact&&Work>0&&C.ScrapeWait<=0){Cue(8,.7f);C.ScrapeWait=.48;}
    if(Contact&&Dt>0)CarResistance+=Work/(Sheet14::Count*Dt)*128.;
    C.ActiveTime-=Dt;C.MeshTime-=Dt;
    if(C.MeshTime<=0||C.ActiveTime<=0){
        C.MeshTime=1./45.;
        Reskin(C,false);
    }
}

void ARangeGameMode::Reskin(FStreetCar& C,bool Restore)
{
    double Top=0;
    for(int J=0;J<C.Original.Num();J++){
        const auto& Src=Restore?C.Original[J]:C.Skin[J];
        if(!Restore&&C.Glass&&C.Finish[J]==Paint(0x1d303b)){C.Shell->ClearMeshSection(J);continue;}
        TArray<FVector> V,N;V.Reserve(Src.Num());N.Reserve(Src.Num());
        bool Wheels=C.Finish[J]==Paint(0x272929)||C.Finish[J]==Paint(0x8c9294);
        for(int I=0;I+2<Src.Num();I+=3){
            int Tire=Wheels?(Sheet14::Tire(Src[I])&Sheet14::Tire(Src[I+1])&Sheet14::Tire(Src[I+2])):0;
            if(!Restore&&(C.Missing&Tire))continue;
            for(int K=0;K<3;K++){
                FVector P=Src[I+K];
                if(!Restore){
                    FVector D=Sheet14::Sample(C.Panels,P);
                    double Fold=FMath::Sin(.12*P.X+.071*P.Y+.083*P.Z);
                    double Dent=FMath::Clamp(D.Size2D()/65.,0.,1.);
                    double Scale=FMath::Clamp(1-D.Z/(2*C.HalfZ),.07,1.);
                    double Blend=FMath::Clamp(1.-FMath::Abs(P.Z-75.)/210.,.32,1.);
                    P.X+=D.X*Blend;
                    P.Y+=D.Y*Blend+Fold*(Dent*4+(1-Scale)*5);
                    P.Z=FMath::Max(1.,P.Z*Scale+Fold*(Dent*4+(1-Scale)*3)-Dent*7);
                }
                Top=FMath::Max(Top,P.Z);V.Add(P);
            }
            int K=V.Num()-3;
            auto Normal=((V[K+2]-V[K])^(V[K+1]-V[K])).GetSafeNormal();
            N.Add(Normal);N.Add(Normal);N.Add(Normal);
        }
        auto* Existing=C.Shell->GetProcMeshSection(J);
        if(V.IsEmpty())C.Shell->ClearMeshSection(J);
        else if(Existing&&Existing->ProcVertexBuffer.Num()==V.Num())
            C.Shell->UpdateMeshSection(J,V,N,{},TArray<FColor>(),{});
        else{
            TArray<int32> Id;Id.Reserve(V.Num());
            for(int I=0;I<V.Num();I++)Id.Add(I);
            C.Shell->CreateMeshSection(J,V,Id,N,{},TArray<FColor>(),{},false);
        }
    }
    double Half=Restore?C.HalfZ:FMath::Max(8.,Top*.5);
    C.Root->SetBoxExtent({225,96,Half});
    C.Shell->GetAttachParent()->SetRelativeLocation({0,0,-Half});
}
