// Numeric probe for the 2026-12-28 bug report: floating parked cars, tank drifting
// sideways on W/S, and E failing to board. Runs headless via -FixCapture and logs
// "HullFixTest PASS/FAIL ...". Each phase runs once per tick; state lives in members.
#include "RangeGameMode.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void ARangeGameMode::TestFix(float Dt)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    FCollisionQueryParams Q;Q.AddIgnoredActor(PC->GetPawn());
    switch(FixPhase){
    case 0:{ // ground authority under every parked car and under the tank
        double Worst=0;int Parked=0;
        for(auto& C:Cars)if(C.Span==0){
            const double Gap=FMath::Abs(C.Pos.Z-RoadHeight(C.Pos,Q));
            if(Gap>Worst)Worst=Gap;Parked++;
        }
        const FVector Tank=HullRoot->GetComponentLocation();
        FixTankGap=FMath::Abs(Tank.Z-RoadHeight(Tank,Q));
        FixRoadTank=RoadHeight(Tank,Q);
        FixGap=Worst;
        // Visual ground: the same RoadBed/loose sweep the suspension uses.
        FCollisionObjectQueryParams Types;
        Types.AddObjectTypesToQuery(ECC_WorldDynamic);Types.AddObjectTypesToQuery(ECC_WorldStatic);Types.AddObjectTypesToQuery(ECC_PhysicsBody);
        FCollisionQueryParams P2;P2.AddIgnoredActor(PC->GetPawn());
        auto Visual=[&](FVector P){
            TArray<FHitResult> Hits;FVector P0=P+FVector(0,0,158);FVector P1=P-FVector(0,0,120);
            GetWorld()->SweepMultiByObjectType(Hits,P0,P1,FQuat::Identity,Types,FCollisionShape::MakeSphere(29.f),P2);
            double Z=-1000.;
            for(const auto& H:Hits){
                auto* C=H.GetComponent();
                if(!C||H.bStartPenetrating||H.Normal.Z<.22)continue;
                if(!C->ComponentHasTag(TEXT("Rubble"))&&!C->ComponentHasTag(TEXT("RoadBed")))continue;
                const double H2=H.Location.Z-29;if(H2>Z)Z=H2;
            }
            return Z;
        };
        UE_LOG(LogTemp,Display,TEXT("FixProbe tank road=%.1f visual=%.1f pav=%.1f"),FixRoadTank,Visual(Tank),PavementZ(Tank));
        int Show=0;
        for(auto& C:Cars)if(C.Span==0&&Show<3){
            UE_LOG(LogTemp,Display,TEXT("FixProbe car%d road=%.1f visual=%.1f pav=%.1f posZ=%.1f"),Show,RoadHeight(C.Pos,Q),Visual(C.Pos),PavementZ(C.Pos),C.Pos.Z);Show++;
        }
        FixPhase=1;break;
    }
    case 1:{ // W: tank must travel along its own forward, not sideways
        const FVector P0=HullRoot->GetComponentLocation();
        const FVector F=FRotator(0,HullRoot->GetComponentRotation().Yaw,0).Vector();
        for(int I=0;I<90;I++)Drive(.033f,1,0);
        const FVector D=HullRoot->GetComponentLocation()-P0;
        FixLen=D.Size2D();
        FixFwd=(D|F)>0?1:0;
        FixLat=FixLen>250?(D-F*(D|F)).Size2D()/FixLen:1;
        UE_LOG(LogTemp,Display,TEXT("FixTankFwd len=%.0f fwd=%d lat=%.3f"),FixLen,FixFwd,FixLat);
        FixPhase=2;break;
    }
    case 2:{ // S: tank must reverse backwards along the same line
        const FVector P0=HullRoot->GetComponentLocation();
        const FVector F=FRotator(0,HullRoot->GetComponentRotation().Yaw,0).Vector();
        for(int I=0;I<150;I++)Drive(.033f,-1,0);
        const FVector D=HullRoot->GetComponentLocation()-P0;
        FixBwd=(D|F)<0?1:0;
        FixLat2=D.Size2D()>250?(D-F*(D|F)).Size2D()/D.Size2D():1;
        UE_LOG(LogTemp,Display,TEXT("FixTankRev fwd=%d lat=%.3f"),FixBwd,FixLat2);
        FixPhase=3;break;
    }
    case 3:{ // E from ~5 m beside a parked car must board it
        ToggleFoot(); // leave the tank first
        int Pick=-1;double Best=1e9;
        for(int I=0;I<Cars.Num();++I){
            const auto& C=Cars[I];
            if(C.Span||C.Wreck||C.Crush||C.Missing||C.BurnTime>=0)continue;
            const double D=FVector::Dist2D(C.Pos,HullRoot->GetComponentLocation());
            if(D<Best&&D<4500){Best=D;Pick=I;}
        }
        {
            double B1=1e9,B2=1e9;int N=0;
            for(auto& C:Cars)if(C.Span==0){const double D=FVector::Dist2D(C.Pos,HullRoot->GetComponentLocation());if(D<B1){B2=B1;B1=D;}else if(D<B2)B2=D;N++;}
            UE_LOG(LogTemp,Display,TEXT("FixEnter nearest parked %d of %d d1=%.0f d2=%.0f tankY=%.0f"),B1<1e9?int(B1):-1,N,B1,B2,HullRoot->GetComponentLocation().Y);
        }
        if(Pick<0){FixEnter=0;UE_LOG(LogTemp,Display,TEXT("FixEnter no parked car found"));FixPhase=6;break;}
        FootEye=Cars[Pick].Pos+(HullRoot->GetComponentLocation()-Cars[Pick].Pos).GetSafeNormal2D()*500+FVector(0,0,163);
        ToggleFoot();
        FixEnter=Driver25>=0?1:0;
        UE_LOG(LogTemp,Display,TEXT("FixEnter car=%d boarded=%d"),Pick,FixEnter);
        if(!FixEnter){FixPhase=6;break;}
        FixPhase=4;break;
    }
    case 4:{ // W in the car: straight along the car nose
        FixP0Save=Cars[Driver25].Pos;FixDirSave=Cars[Driver25].Dir;
        // The van accelerates at 340 cm/s^2, so even without drag 1 s gives only 170 cm.
        const int AccelSteps=Cars[Driver25].HalfZ>100?90:60;
        for(int I=0;I<AccelSteps;I++)WheelStep25(1./60,1,0,false);
        const FVector D=Cars[Driver25].Pos-FixP0Save;
        const double CarDistance=D.Size2D();
        FixCLat=CarDistance>250&&(D|FixDirSave)>0?(D-FixDirSave*(D|FixDirSave)).Size2D()/CarDistance:1;
        UE_LOG(LogTemp,Display,TEXT("FixCarFwd len=%.0f lat=%.3f steps=%d"),CarDistance,FixCLat,AccelSteps);
        FixP0Save=Cars[Driver25].Pos;
        FixPhase=5;break;
    }
    case 5:{ // S in the car: backwards along the same line
        for(int I=0;I<120;I++)WheelStep25(1./60,-1,0,false);
        const FVector D=Cars[Driver25].Pos-FixP0Save;
        FixCRev=(D|FixDirSave)<0?1:0;
        UE_LOG(LogTemp,Display,TEXT("FixCarRev backwards=%d dot=%.0f speed=%.0f pos=(%.0f,%.0f) p0=(%.0f,%.0f)"),FixCRev,(D|FixDirSave),CarMotion.Speed,Cars[Driver25].Pos.X,Cars[Driver25].Pos.Y,FixP0Save.X,FixP0Save.Y);
        FixPhase=6;break;
    }
    default:{ // E back into the tank from ~4 m
        CarMotion.Speed=0;
        ToggleFoot(); // leave the car
        FootEye=HullRoot->GetComponentLocation()+FVector(0,420,163);
        ToggleFoot();
        FixTankEnter=!OnFoot?1:0;
        const bool Pass=FixGap<25&&FixTankGap<45&&FixFwd&&FixBwd&&FixLat<.03&&FixLat2<.03&&FixLen>250&&
            FixEnter&&FixCLat<.03&&FixCRev&&FixTankEnter;
        UE_LOG(LogTemp,Display,TEXT("HullFixTest %s gap=%.1f tankGap=%.1f road=%.1f fwd=%d lat=%.3f len=%.0f rev=%d lat2=%.3f enter=%d clat=%.3f crev=%d tankEnter=%d"),
            Pass?TEXT("PASS"):TEXT("FAIL"),FixGap,FixTankGap,FixRoadTank,FixFwd,FixLat,FixLen,FixBwd,FixLat2,FixEnter,FixCLat,FixCRev,FixTankEnter);
        FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
        break;
    }
    }
}