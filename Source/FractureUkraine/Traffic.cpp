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

namespace {
double ContactDepth(FVector Gap,FVector F,double L,double W,FVector G,FVector& Normal)
{
    if(Gap.SizeSquared2D()>390000)return -1;
    FVector R=FVector::UpVector^F,S=FVector::UpVector^G;
    double Best=1e6;
    for(auto Axis:{F,R,G,S}){
        double Dot=Gap|Axis;
        double Depth=L*FMath::Abs(F|Axis)+W*FMath::Abs(R|Axis)+225*FMath::Abs(G|Axis)+97*FMath::Abs(S|Axis)-FMath::Abs(Dot);
        if(Depth<=0)return -1;
        if(Depth<Best){Best=Depth;Normal=Dot<0?-Axis:Axis;}
    }
    return Best;
}
}

void ARangeGameMode::MoveCars(float Dt,FVector Eye,FVector Hull,bool Demo)
{
    CarResistance=0;
    const double FrameStep=FMath::Min(.06f,Dt);
    FVector F=HullRoot->GetForwardVector().GetSafeNormal2D(),R=FVector::UpVector^F;
    FCollisionQueryParams Q;
    Q.AddIgnoredActor(GetWorld()->GetFirstPlayerController()->GetPawn());
    int Budget29=1;
    for(auto& C:Cars){
        if(View30>=0&&Driver25>=0&& &C==&Cars[Driver25])continue;
        auto* Actor=C.Root->GetOwner();
        bool Show=!Demo&&FVector::DistSquared(Eye,C.Pos)<FMath::Square(FMath::Min(double(Sight()),Profile==0?240.:580.)*100.);
        if(Actor->IsHidden()==Show){
            Actor->SetActorHiddenInGame(!Show);
            C.Root->SetCollisionEnabled(Show?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
        }
        if(Show&&C.Distant26){
            const double Range=Profile==0?3500.:Profile==1?6000.:9200.;
            const bool Low=!C.Broken&&!C.Wreck&&C.BurnTime<0&&!CarPanes.Contains(C.Shell)
                &&FVector::DistSquared(Eye,C.Pos)>FMath::Square(Range+(C.Low26?0.:950.));
            if(C.Low26!=Low){
                C.Low26=Low;
                C.Shell->SetVisibility(!Low);
                C.Distant26->SetVisibility(Low);
            }
        }
        CarFire(C,Dt,Eye);
        if(Driver25>=0 && &C==&Cars[Driver25])continue;
        if(Demo)continue;
        if(!Show&&C.Animated29)PoseWheels29(C,false,0);
        double Step=FrameStep;
        if(!Show&&!C.Wreck&&!C.Broken){
            if(C.Speed<=0)continue;
            C.Idle25+=Step;
            if(C.Idle25<.099)continue;
            Step=C.Idle25;C.Idle25=0;
        }else C.Idle25=0;
        auto Blocked=[&](FVector Next){
            FVector Lift(0,0,89);
            return GetWorld()->SweepTestByChannel(C.Pos+Lift,Next+Lift,C.Dir.Rotation().Quaternion(),ECC_Vehicle,
                FCollisionShape::MakeBox(FVector(210,88,53)),Q);
        };
        if(!C.Wreck&&C.Speed>0&&Streets.IsValidIndex(C.To)&&Streets.IsValidIndex(C.From)){
            auto& Node=Streets[C.To];
            auto Line=(Node.P-Streets[C.From].P).GetSafeNormal2D();
            if(((Node.P-C.Pos)|Line)<260){
                int Next=C.From;double Best=-10;
                for(const auto& Link:Node.Links){
                    if(Link.Key==C.From)continue;
                    FVector Out=(Streets[Link.Key].P-Node.P).GetSafeNormal2D();
                    double Score=(Out|Line)+FMath::FRand()*1.85;
                    if(Score>Best){Next=Link.Key;Best=Score;}
                }
                C.From=C.To;C.To=Next;C.Width=Node.Links.FindChecked(Next);C.Turns++;
                Line=(Streets[C.To].P-Node.P).GetSafeNormal2D();
            }
            FVector Side=FVector::UpVector^Line;
            double Lane=(C.Pos-Streets[C.From].P)|Side;
            bool Wait=false,Pass=false,Free=true;
            auto Sense=[&](FVector P,double Width,double Length,bool Fixed){
                auto D=P-C.Pos;
                if(D.SizeSquared2D()>6250000)return;
                double Ahead=D|Line,Y=(D|Side)+Lane;
                if(Ahead> -580&&Ahead<2160&&FMath::Abs(Y+175)<Width+114)Free=false;
                if(Ahead> -Length-230&&Ahead<Length+1270&&FMath::Abs(Y-175)<Width+115&&Fixed)Pass=true;
                if(Ahead>0&&Ahead<Length+325+C.Run*.46&&FMath::Abs(Y-Lane)<Width+109)Wait=true;
            };
            Sense(Hull,185,330,true);
            if(OnFoot)Sense(FootEye,42,42,true);
            if(Duel&&Opponent)Sense(Opponent->GetComponentLocation(),190,330,true);
            for(const auto& O:Cars)if(&O!=&C&&FVector::DistSquared2D(O.Pos,C.Pos)<6250000){
                double Cross=FMath::Abs(O.Dir|Side);
                Sense(O.Pos,96+135*Cross,225,O.Wreck||O.Speed==0);
            }
            if(Show){
                for(int Id:ActiveHouses)for(const auto& Part:Houses[Id].Parts){
                    if(!Part.Loose||!IsValid(Part.Body))continue;
                    const auto& BoxBounds=Part.Body->Bounds;
                    if(BoxBounds.Origin.Z-BoxBounds.BoxExtent.Z>155||BoxBounds.Origin.Z+BoxBounds.BoxExtent.Z<25)continue;
                    FVector E=BoxBounds.BoxExtent;
                    Sense(BoxBounds.Origin,FMath::Abs(Side.X)*E.X+FMath::Abs(Side.Y)*E.Y,
                        FMath::Abs(Line.X)*E.X+FMath::Abs(Line.Y)*E.Y,true);
                }
                for(int Id:FallenTrees){
                    const auto& T=Trees[Id];
                    if(FVector::DistSquared2D(T.Foot,C.Pos)>16000000)continue;
                    auto Axis=T.Axis^FVector::UpVector;
                    for(double U=0;U<T.Length;U+=115)Sense(T.Foot+Axis*U,60,60,true);
                }
                if(Blocked(C.Pos+Line*1050+Side*(175-Lane)))Pass=true;
                if(Pass&&Blocked(C.Pos+Line*850+Side*(-175-Lane)))Free=false;
                if(Blocked(C.Pos+C.Dir*(110+C.Run*.36)))Wait=true;
            }
            if(Pass&&Free&&C.Width>=305)C.Bypass=.85;
            else C.Bypass=FMath::Max(0.,C.Bypass-Step);
            double Shift=(C.Bypass>0?-175.:175.)-Lane;
            auto Desired=(Line*455+Side*Shift).GetSafeNormal2D();
            double Angle=FRotator::NormalizeAxis(Desired.Rotation().Yaw-C.Dir.Rotation().Yaw);
            const double DeltaYaw=FMath::Clamp(Angle,-82*Step,82*Step);
            C.Dir=C.Dir.RotateAngleAxis(DeltaYaw,FVector::UpVector);
            const double Bend=FMath::DegreesToRadians(DeltaYaw);
            C.Steer29=FMath::Clamp(FMath::Atan2(284.*Bend,FMath::Max(1.,C.Run*Step)),-.59,.59);
            double Goal=Wait?0.:FMath::Abs(Angle)>25?290.:C.Bypass>0?440.:C.Speed;
            C.Run=FMath::FInterpConstantTo(C.Run,Goal,Step,Wait?920.:285.);
            C.Delay=Wait?C.Delay+Step:0.;
            if(C.Delay>4.5){
                Swap(C.From,C.To);C.Delay=C.Bypass=0;
            }
            C.Pos+=C.Dir*(C.Run*Step);C.Phase+=C.Run*Step;
            if(Show&&C.Run>0)for(int Wheel=0;Wheel<4;++Wheel){
                const double Path=C.Run*Step-(Wheel%2?85.5:-85.5)*Bend;
                C.Roll29[Wheel]=FMath::Fmod(C.Roll29[Wheel]+Path/36.,2.*PI);
            }
        }
        if(!Show&&!C.Wreck)continue;
        C.Cool=FMath::Max(0.,C.Cool-Step);
        FVector D=C.Pos-Hull,N;
        double Depth=ContactDepth(D,F,307,177,C.Dir,N);
        bool Contact=false;
        C.ScrapeWait=FMath::Max(0.,C.ScrapeWait-Step);
        if(Depth>0&&(FMath::Abs(DriveSpeed)>5||Depth>3||C.Crush>=2)){
            double Y=D|R;
            FVector Out=Y<0?-R:R;
            FVector Push=F*(DriveSpeed<0?-1.:1.);
            bool Under=C.Crush>=2||FMath::Abs(Y)<125;
            FVector Relative=F*DriveSpeed-C.Dir*C.Run-C.Slide;
            double Speed=FMath::Max(55.,FMath::Max(Relative|N,Relative.Size2D()*.34));
            FVector Point=Hull+F*FMath::Clamp(D|F,-307.,307.)+R*FMath::Clamp(Y,-177.,177.);
            if(!C.Wreck)HitCar(C.Root,Under?Push:Out,false);
            if(Under&&!C.Broken&&C.Shifted==0&&C.Shove==0&&FMath::Abs(DriveSpeed)>5){
                C.PushAxis=Push;
                C.Shove=FMath::Min(780.,FMath::Abs(double(DriveSpeed))*(C.HalfZ>100?.55:.72));
                C.Slide=FVector::ZeroVector;C.Spin=0;
            }
            if(C.Shove<=0&&C.Crush<2&&C.Cool<=0)Deform(C,Point,(N+Push*.28).GetSafeNormal2D(),Speed);
            if(C.Shove>0){
                CarResistance+=380.;
            }else if(Under){
                if(C.Crush<2){
                    // Dissipation on first contact, stronger broadside or against a van.
                    double Cross=FMath::Abs(C.Dir|R);
                    DriveSpeed*=float(1.-FMath::Clamp(.12+Cross*.21+(C.HalfZ>100?.09:0.)+Speed*.00007,.12,.45));
                }
                C.Slide=FVector::ZeroVector;C.Spin=0;
                Contact=true;
                C.Crush=C.MaxPress>.32?3:2;
            }else{
                C.Pos+=N*(Depth+1);
                if(C.Cool<=0){
                    double Kick=FMath::Clamp(90.+Speed*.87,130.,1260.);
                    C.Slide=(Out*.92+Push*.33+N*.28)*Kick;
                    C.Spin=(Y<0?-1.:1.)*(DriveSpeed<0?-1.:1.)*Kick*.19;
                    C.Cool=.55;
                }
            }
        }
        if(C.Shove>0){
            if(CrossTime>=0&&C.Broken)CrossOK=false;
            const double Dist=FMath::Min(98.-C.Shifted,C.Shove*Step);
            const auto Next=C.Pos+C.PushAxis*Dist;
            if(Blocked(Next)){C.Shove=0;C.Shifted=-1;}
            else{
                C.Pos=Next;C.Shifted+=Dist;
                C.Shove=C.Shifted>=97.99?0.:FMath::Max(0.,C.Shove-Step*(C.HalfZ>100?1900.:1550.));
            }
        }
        if(C.Broken)PressCar(C,Step,Hull,F,Contact);
        if(Contact)CarResistance+=620.;
        if(C.Wreck&&C.Slide.SizeSquared()>1){
            auto Next=C.Pos+C.Slide*Step;
            if(Blocked(Next)){C.Slide*=-.2;C.Spin*=-.32;}
            else C.Pos=Next;
            C.Dir=C.Dir.RotateAngleAxis(C.Spin*Step,FVector::UpVector);
            C.Slide*=FMath::Exp(-1.65*Step);C.Spin*=FMath::Exp(-2.1*Step);
        }
    }
    if(Demo)return;
    for(int Pass=0;Pass<3;Pass++)for(int I=0;I<Cars.Num();I++){
        auto& C=Cars[I];
        if(C.Root->GetOwner()->IsHidden())continue;
        for(int J=0;J<I;J++){
            auto& O=Cars[J];FVector N;
            if(FVector::DistSquared2D(C.Pos,O.Pos)>250000||O.Root->GetOwner()->IsHidden())continue;
            double Depth=ContactDepth(C.Pos-O.Pos,O.Dir,225,97,C.Dir,N);
            if(Depth<=0)continue;
            double Share=C.Crush>=2?0.:O.Crush>=2?1.:.5;
            C.Pos+=N*((Depth+.1)*Share);O.Pos-=N*((Depth+.1)*(1.-Share));
            double Closing=((O.Slide+O.Dir*O.Run)-(C.Slide+C.Dir*C.Run))|N;
            if(Closing>185&&(C.Wreck||O.Wreck)){
                FVector Point=(C.Pos+O.Pos)*.5;
                if(!C.Wreck){HitCar(C.Root,N,false);Deform(C,Point,N,Closing);}
                if(!O.Wreck){HitCar(O.Root,-N,false);Deform(O,Point,-N,Closing);}
                C.Slide+=N*(Closing*Share);O.Slide-=N*(Closing*(1.-Share));
            }
        }
    }
    for(auto& C:Cars)if(!C.Root->GetOwner()->IsHidden()&&(Driver25<0||&C!=&Cars[Driver25]))
        {
        FVector Center=C.Pos+FVector(0,0,C.Root->GetUnscaledBoxExtent().Z);
        FRotator Pose=C.Dir.Rotation();
        const bool Near29=C.Speed>0&&!C.Wreck&&!C.Broken&&!C.Low26&&FVector::DistSquared(Eye,C.Pos)<FMath::Square(C.Animated29?3800.:3300.);
        if(Near29){
            C.SampleDelay29-=FrameStep;
            if(C.SampleDelay29<=0||!C.Ride.Ready){
                SampleWheels29(C,C.Pos,C.Dir,Q);
                C.SampleDelay29=Profile==0?.10:.05;
            }
            const double Accel29=C.Ride.Ready?FMath::Clamp((C.Run-C.LastSpeed29)/FMath::Max(.001,double(FrameStep)),-980.,650.):0.;
            C.LastSpeed29=C.Run;
            C.Ride.Step(FrameStep,C.Surface29[0],C.Surface29[1],C.Surface29[2],C.Surface29[3],
                Accel29,C.Run*C.Run*FMath::Tan(C.Steer29)/284.,C.HalfZ>100);
            Center.Z+=C.Ride.Z-C.Pos.Z;
            Pose.Pitch=FMath::RadiansToDegrees(C.Ride.Pitch);
            Pose.Roll=FMath::RadiansToDegrees(C.Ride.Roll);
        }else C.Ride={};
        C.Root->SetWorldLocationAndRotation(Center,Pose);
        if(C.Animated29||Near29){
            if(Near29&&!C.Tire29[0]&&Budget29--<=0)continue;
            PoseWheels29(C,Near29,C.Steer29);
        }
    }
}

void ARangeGameMode::CheckRam(float Dt)
{
    if(Cars.Num()<250){FPlatformMisc::RequestExitWithStatus(false,1);return;}
    FVector F=Cars[0].Forward,R=FVector::UpVector^F;
    FVector Origin=Cars[0].Start;
    if(RamClock==0){
        HullRoot->SetWorldLocationAndRotation(Origin-FVector(0,0,34),F.Rotation());
        DriveSpeed=620;SurfaceReady=false;
        for(auto& C:Cars)if(FVector::Dist2D(C.Pos,Origin)<10500){C.Pos+=R*15000;C.Speed=C.Run=0;}
        for(int I=0;I<4;I++){Cars[I].Dir=F;Cars[I].Speed=Cars[I].Run=0;}
        Cars[0].Pos=Origin+F*1280+R*204;
        Cars[4].Speed=Cars[4].Run=0;
        Cars[4].Dir=F;Cars[4].Pos=Cars[0].Pos+R*215+F*150;
        Cars[1].Pos=Origin+F*3250-R*67;
        Cars[2].Pos=Origin+F*5200;Cars[2].Speed=Cars[2].Run=540;
        Cars[2].From=Cars[0].A;Cars[2].To=Cars[0].B;Cars[2].Width=500;
        Cars[3].Pos=Origin+F*6500;
    }
    float Last=RamClock; RamClock+=FMath::Min(.06f,Dt);
    Drive(FMath::Min(Dt,.06f),RamClock<2.6?1:0,0);
    auto* PC=GetWorld()->GetFirstPlayerController();
    FVector Focus=RamClock<1.7?Cars[0].Pos:RamClock<3.7?Cars[1].Pos:Cars[2].Pos;
    FVector Cam=Focus+(RamClock<1.7?R*830+F*420:-R*880-F*620)+FVector(0,0,440);
    PC->GetPawn()->SetActorLocation(Cam);
    PC->SetControlRotation((Focus+FVector(0,0,70)-Cam).Rotation());
    if(Last<1.08&&RamClock>=1.08)FScreenshotRequest::RequestScreenshot(TEXT("Ram13.png"),true,false);
    if(!CapturedPress&&Cars[1].MaxPress>.32){
        CapturedPress=true;
        FScreenshotRequest::RequestScreenshot(TEXT("Press14.png"),true,false);
    }
    if(Last<3.1&&RamClock>=3.1)FScreenshotRequest::RequestScreenshot(TEXT("Crush13.png"),true,false);
    if(Last<3.82&&RamClock>=3.82)FScreenshotRequest::RequestScreenshot(TEXT("Pass13.png"),true,false);
    if(RamClock>6){
        double Side=(Cars[0].Pos-Origin)|R,Passed=(Cars[2].Pos-Cars[3].Pos)|F;
        int Turns=0;for(auto& C:Cars)Turns+=C.Turns;
        FVector Axis;
        const bool Split=ContactDepth(Cars[4].Pos-Cars[0].Pos,Cars[0].Dir,225,97,Cars[4].Dir,Axis)<=0;
        bool Ok=Split&&Cars[4].Broken&&Cars[0].Broken&&Side>360&&Cars[1].Crush==3&&TrackContact&&Cars[0].Glass&&Cars[1].Missing!=0&&Cars[1].MaxPress>.36&&Cars[1].MaxPress<.8&&Cars[1].Root->GetUnscaledBoxExtent().Z>26&&CarParts.Num()>=36&&Passed>250&&Turns>0;
        UE_LOG(LogTemp,Display,TEXT("RamTest %s side=%.1f crush=%d track=%d parts=%d pass=%.1f turns=%d split=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),Side,Cars[1].Crush,int(TrackContact),CarParts.Num(),Passed,Turns,int(Split));
        RestoreTraffic();
        Ok&=CarParts.IsEmpty()&&!Cars[0].Broken&&Cars[1].Crush==0;
        auto& Probe=Cars[0];
        FVector Hit=Probe.Pos-F*224;
        Deform(Probe,Hit,F,200);
        double SlowDent=Probe.MaxDent;
        FoldCar(Probe,0,FVector::ZeroVector);
        Deform(Probe,Hit,F,1100);
        double FastDent=Probe.MaxDent;
        for(int I=0;I<12;I++)PressCar(Probe,.045,Origin,F,false);
        double Rear=Probe.Panels[68].Shift.Size2D(),Front=Probe.Panels[84].Shift.Size2D();
        FVector Base=Probe.Pos-F*416+R*85;
        PressCar(Probe,.016,Base,F,true);
        double Early=Probe.MaxPress;
        for(int I=0;I<8;I++)PressCar(Probe,.016,Base,F,true);
        double Late=Probe.MaxPress;
        Ok&=SlowDent>0&&FastDent>SlowDent*3&&Rear>30&&Front<1&&Early>0&&Late>Early&&Probe.Panels[84].Shift.Z<1;
        UE_LOG(LogTemp,Display,TEXT("PanelTest %s slow=%.2f fast=%.2f rear=%.2f front=%.2f early=%.2f late=%.2f"),Ok?TEXT("PASS"):TEXT("FAIL"),SlowDent,FastDent,Rear,Front,Early,Late);
        RestoreTraffic();
        FPlatformMisc::RequestExitWithStatus(false,Ok?0:1);
    }
}


void ARangeGameMode::CheckCrossing(float Dt)
{
    if(Cars.Num()<5){FPlatformMisc::RequestExitWithStatus(false,1);return;}
    const FVector F=Cars[0].Forward,R=FVector::UpVector^F,Origin=Cars[0].Start;
    if(CrossTime==0){
        HullRoot->SetWorldLocationAndRotation(Origin,F.Rotation());
        SurfaceReady=false;DriveSpeed=520;
        for(auto& C:Cars)if(FVector::Dist2D(C.Pos,Origin)<11500){C.Pos+=R*15000;C.Speed=C.Run=0;}
        for(int I=0;I<3;I++){
            auto& C=Cars[I];C.Speed=C.Run=0;C.Dir=I==2?R:F;
            C.Pos=Origin+F*(1200+I*2450)+R*(I==1?88.:0.);
        }
    }
    float Step=FMath::Min(.05f,Dt);CrossTime+=Step;
    auto& C=Cars[CrossIndex];
    double Cruise=CrossIndex==0?520.:CrossIndex==1?920.:1300.;
    Drive(Step,Cruise/1450.,0);
    FVector P=HullRoot->GetComponentLocation();
    auto Rot=HullRoot->GetComponentRotation();
    double Along=(P-C.Pos)|F;
    if(Along< -575){BaseZ=P.Z;MinRun=DriveSpeed;}
    else if(Along<810){
        PeakZ=FMath::Max(PeakZ,P.Z-BaseZ);
        EntryPitch=FMath::Max(EntryPitch,Rot.Pitch);ExitPitch=FMath::Min(ExitPitch,Rot.Pitch);
        PeakBank=FMath::Max(PeakBank,FMath::Abs(Rot.Roll));
        MinRun=FMath::Min(MinRun,double(DriveSpeed));
    }
    auto* PC=GetWorld()->GetFirstPlayerController();
    FVector Cam=C.Pos-R*880+F*175+FVector(0,0,211);
    PC->GetPawn()->SetActorLocation(Cam);PC->SetControlRotation((C.Pos+FVector(0,0,115)-Cam).Rotation());
    if(!OverShot&&Along> (CrossIndex==2?-85.:-190.)){
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Climb16%d.png"),CrossIndex),true,false);
        OverShot=true;
    }
    if(Along>880||CrossTime>22){
        double Remaining=C.Root->GetUnscaledBoxExtent().Z*2;
        UE_LOG(LogTemp,Display,TEXT("CrossTest case=%d lift=%.1f pitch=%.1f/%.1f bank=%.1f speed=%.0f residual=%.1f settle=%.1f"),CrossIndex,PeakZ,EntryPitch,ExitPitch,PeakBank,MinRun,Remaining,P.Z-BaseZ);
        UE_LOG(LogTemp,Display,TEXT("ShoveTest travel=%.1f"),C.Shifted);
        CrossOK&=C.Shifted>1&&C.Broken&&PeakZ>25&&PeakZ<100&&EntryPitch>2&&ExitPitch< -1&&Remaining>43&&MinRun<Cruise*.94&&FMath::Abs(P.Z-BaseZ)<23&&MinRun>0&&CrossTime<=22;
        if(++CrossIndex==3||CrossTime>22){
            UE_LOG(LogTemp,Display,TEXT("CrossingTest %s"),CrossOK?TEXT("PASS"):TEXT("FAIL"));
            FPlatformMisc::RequestExitWithStatus(false,CrossOK?0:1);
            CrossTime=-1;return;
        }
        PeakZ=EntryPitch=ExitPitch=PeakBank=0;OverShot=false;
    }
}
