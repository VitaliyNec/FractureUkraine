#include "RangeGameMode.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"
#include "UnrealClient.h"

void ARangeGameMode::MovingAA(float Dt)
{
    if(!StableAA)return;
    const bool Moving=Following&&!OnFoot&&(FMath::Abs(DriveSpeed)>4||Looking||Motion>.05f);
    AAHold=Moving?.28f:FMath::Max(0.f,AAHold-Dt);
    auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod"));
    int Method=AAHold>0?2:0;
    if(C&&C->GetInt()!=Method)C->Set(Method,ECVF_SetByCode);
    auto* Sharp=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen"));
    const float Amount=Method==2?.52f:0.f;
    if(Sharp&&Sharp->GetFloat()!=Amount)Sharp->Set(Amount,ECVF_SetByCode);
}

void ARangeGameMode::UpdateOptions(bool Save,bool Preview)
{
    const TCHAR* Section=MenuFrame>=0?TEXT("FractureDaylightTest"):OptionsTest>=0?TEXT("FractureCheck"):TEXT("FractureVideo");
    if(Save){
        GConfig->SetInt(Section,TEXT("InfantryMousePercent"),MousePercent,GGameUserSettingsIni);
        GConfig->SetBool(Section,TEXT("FPS"),ShowFPS,GGameUserSettingsIni);
        GConfig->SetInt(Section,TEXT("Preset"),Profile,GGameUserSettingsIni);
        GConfig->SetInt(Section,TEXT("Distance"),DistanceIndex,GGameUserSettingsIni);
        GConfig->Flush(false,GGameUserSettingsIni);
    }else if(!Preview){
        GConfig->GetInt(Section,TEXT("InfantryMousePercent"),MousePercent,GGameUserSettingsIni);
        MousePercent=FMath::Clamp(MousePercent,25,350);
        GConfig->GetBool(Section,TEXT("FPS"),ShowFPS,GGameUserSettingsIni);
        GConfig->GetInt(Section,TEXT("Preset"),Profile,GGameUserSettingsIni);
        GConfig->GetInt(Section,TEXT("Distance"),DistanceIndex,GGameUserSettingsIni);
        Profile=FMath::Clamp(Profile,0,2);DistanceIndex=FMath::Clamp(DistanceIndex,0,4);
    }
    auto Set=[](const TCHAR* K,int V){if(auto* C=IConsoleManager::Get().FindConsoleVariable(K))C->Set(V,ECVF_SetByCode);};
    Set(TEXT("r.ScreenPercentage"),Resolution());
    Set(TEXT("r.ShadowQuality"),Profile==0?1:Profile==1?3:5);
    Set(TEXT("r.Shadow.MaxResolution"),Profile==0?512:Profile==1?1024:2048);
    Set(TEXT("r.Shadow.CSM.MaxCascades"),Profile==0?1:Profile==1?2:3);
    Set(TEXT("r.BloomQuality"),Profile==0?2:4);
    Set(TEXT("r.AntiAliasingMethod"),StableAA?0:2);
    Set(TEXT("r.Upscale.Quality"),3);
    Set(TEXT("r.Shadow.FilterMethod"),0);
    Set(TEXT("r.MaxAnisotropy"),Profile==0?4:16);
    Set(TEXT("r.Tonemapper.GrainQuantization"),0);
    Set(TEXT("r.Tonemapper.Sharpen"),0);
    Set(TEXT("r.Tonemapper.Quality"),2);
    Set(TEXT("r.TemporalAA.Upsampling"),0);
    Set(TEXT("r.Shadow.CSMDepthBias"),12);
    Set(TEXT("r.Shadow.MaxCSMResolution"),Profile==0?768:Profile==1?1280:2048);
    Set(TEXT("r.AmbientOcclusionLevels"),Profile==0?0:1);
    for(auto& Item:Palette){
        if(auto* Mat=Item.Value.Get();Mat&&Mat->Parent&&Mat->Parent->GetFName()==TEXT("M_Street23"))
            Mat->SetScalarParameterValue(TEXT("DetailLevel"),Profile);
    }
    Set(TEXT("r.SSR.Quality"),0);
    Set(TEXT("r.ContactShadows"),0);
    Set(TEXT("r.Shadow.DitheredCascadeTransition"),0);
    Set(TEXT("r.VolumetricFog"),0);
    Set(TEXT("r.MotionBlurQuality"),0);
    for(auto* G:ForestGroups)G->SetCastShadow(Profile!=0);
    for(auto* G:Gardens){G->SetCullDistance(Profile==0?15500:Profile==1?24000:36000);G->SetCastShadow(Profile==2);}
    ViewTimer=LodTimer=0;ViewRange(0);
}
void ARangeGameMode::ViewRange(float Dt)
{
    ViewTimer-=Dt;if(ViewTimer>0)return;
    ViewTimer=.19f;
    const FVector Eye=GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation();
    auto Cull=[&](UPrimitiveComponent* M,double Radius){
        if(!M)return;
        bool Show=Eye.Z>55000||M->Bounds.GetBox().ComputeSquaredDistanceToPoint(Eye)<FMath::Square(Radius+(M->IsVisible()?2800.:0.));
        if(Show!=M->IsVisible())M->SetVisibility(Show);
    };
    for(auto& B:Blocks)Cull(B.Display,Sight()*100.);
    for(auto* G:ForestGroups)Cull(G,FMath::Min(Sight()*100.,Profile==0?30000.:Profile==1?55000.:90000.));
    for(auto& B:Steel)Cull(B.Body,Sight()*100.);
    for(int Id:ActiveHouses)for(auto& P:Houses[Id].Parts)Cull(P.Body,Sight()*100.);
    // Recycle the oldest small debris only. Never remove structural sections.
    int Extra=CityChips.Num()-BudgetChips();
    if(Extra>0){
        for(int I=0;I<Extra;I++){
            auto* A=CityChips[I];if(!IsValid(A))continue;
            TArray<AActor*> Attachments10;A->GetAttachedActors(Attachments10);
            for(auto* Child:Attachments10)if(Bars.RemoveSingleSwap(Cast<AStaticMeshActor>(Child)))Child->Destroy();
            A->Destroy();
        }
        CityChips.RemoveAt(0,Extra,EAllowShrinking::No);
    }
}
bool ARangeGameMode::MenuInput(float Dt)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC)return false;
    if(OptionsTest>=0){
        const float Last=OptionsTest;OptionsTest+=Dt;
        if(Last<.65f&&OptionsTest>=.65f){
            Options=true;
            if(!FParse::Param(FCommandLine::Get(),TEXT("ReadSettings"))){Profile=0;DistanceIndex=0;MousePercent=215;ShowFPS=true;UpdateOptions(true);}
            else if(Profile!=0||DistanceIndex!=0||!ShowFPS||MousePercent!=215){FPlatformMisc::RequestExitWithStatus(false,1);return true;}
        }
        if(Last<1.4f&&OptionsTest>=1.4f)FScreenshotRequest::RequestScreenshot(TEXT("Graphics10.png"),true,false);
        if(OptionsTest>2){
            Profile=2;DistanceIndex=4;MousePercent=160;UpdateOptions(false);
            int Visible=0;for(auto& B:Blocks)Visible+=B.Display->IsVisible()?1:0;
            bool Pass=MousePercent==215&&ShowFPS&&FrameRate>0&&Profile==0&&DistanceIndex==0&&Visible>0&&Visible<Blocks.Num();
            UE_LOG(LogTemp,Display,TEXT("OptionsTest %s batches=%d/%d"),Pass?TEXT("PASS"):TEXT("FAIL"),Visible,Blocks.Num());
            FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
        }
        return Options;
    }
    int W,H;PC->GetViewportSize(W,H);
    float X=0,Y=0;
    bool Click=PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)&&PC->GetMousePosition(X,Y);
    bool Toggle=PC->WasInputKeyJustPressed(EKeys::F2);
    if(!Options&&!OnFoot&&Click&&X>=W-339&&X<W-185&&Y>=24&&Y<=68)Toggle=true;
    if(!Options&&!Toggle){
        if(PC->WasInputKeyJustPressed(EKeys::F3)){ShowFPS=!ShowFPS;UpdateOptions(true);}
        return false;
    }
    X-=W*.5f-266;Y-=H*.5f-216;
    if(!Options){
        Options=true;OldRate=UGameplayStatics::GetGlobalTimeDilation(this);
        UGameplayStatics::SetGlobalTimeDilation(this,.0001f);
        PC->CurrentMouseCursor=EMouseCursor::Default;PC->SetShowMouseCursor(true);
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
        PC->SetIgnoreMoveInput(true);
    }else if(Toggle||PC->WasInputKeyJustPressed(EKeys::Escape)||PC->WasInputKeyJustPressed(EKeys::Enter)||
      (Click&&X>=230&&X<506&&Y>=366&&Y<408)){
        if(DragSense){DragSense=false;UpdateOptions(true);}
        WaitForRelease=OnFoot&&PC->IsInputKeyDown(EKeys::LeftMouseButton);
        Options=false;UGameplayStatics::SetGlobalTimeDilation(this,OldRate);
        PC->SetIgnoreMoveInput(false);
        if(!OnFoot)PC->CurrentMouseCursor=EMouseCursor::None;
        if(OnFoot||Driver25>=0||Looking){PC->SetShowMouseCursor(false);PC->SetInputMode(FInputModeGameOnly());}
    }else{
        if((Click&&X>=26&&X<226&&Y>=366&&Y<408)||PC->WasInputKeyJustPressed(EKeys::F3)){
            ShowFPS=!ShowFPS;UpdateOptions(true);return true;
        }
        if(Click&&Y>=307&&Y<352&&X>=26&&X<506){
            if(X<76||X>=456){
                MousePercent=FMath::Clamp(MousePercent+(X<76?-5:5),25,350);
                UpdateOptions(true);return true;
            }
            DragSense=true;
        }
        if(DragSense){
            if(PC->GetMousePosition(X,Y)){
                X-=W*.5f-266;
                MousePercent=25+5*FMath::RoundToInt(65.f*FMath::Clamp((X-90)/352.f,0.f,1.f));
            }
            if(!PC->IsInputKeyDown(EKeys::LeftMouseButton)){DragSense=false;UpdateOptions(true);}
            return true;
        }
        int Prev=Profile,PrevD=DistanceIndex;
        if(PC->WasInputKeyJustPressed(EKeys::Left))DistanceIndex--;
        if(PC->WasInputKeyJustPressed(EKeys::Right))DistanceIndex++;
        if(PC->WasInputKeyJustPressed(EKeys::Up))Profile++;
        if(PC->WasInputKeyJustPressed(EKeys::Down))Profile--;
        if(Click&&X>=26&&X<506){
            if(Y>=91&&Y<132)Profile=int(X-26)/160;
            if(Y>=184&&Y<225)DistanceIndex=int(X-26)/96;
        }
        Profile=FMath::Clamp(Profile,0,2);DistanceIndex=FMath::Clamp(DistanceIndex,0,4);
        if(Prev!=Profile&&PrevD==DistanceIndex)DistanceIndex=Profile==0?0:Profile==1?2:4;
        if(Prev!=Profile||PrevD!=DistanceIndex)UpdateOptions(true);
    }
    return true;
}

void ARangeGameMode::TestSoft(float Dt)
{
    float Old=SoftClock;SoftClock+=Dt;
    auto At=[&](float T){return Old<T&&SoftClock>=T;};
    auto* PC=GetWorld()->GetFirstPlayerController();
    for(int I=0;I<3;I++){
        float Start=.38f+I*1.65f;
        if(At(Start)){
            FVector P=Runner.Model->GetComponentLocation()-FVector(0,0,48);
            FVector D=HullRoot->GetForwardVector();
            if(I){
                double Best=1e12;
                for(auto& T:Trees){
                    if(T.Pole!=(I==2)||T.Fallen)continue;
                    double Dist=FVector::DistSquared(T.Foot,HullRoot->GetComponentLocation());
                    if(Dist>=Best)continue;
                    Best=Dist;P=T.Foot+FVector(0,0,172);
                }
                D=(P-HullRoot->GetComponentLocation()).GetSafeNormal2D();
            }
            FVector Eye=P-D*1420+FVector(0,0,216);
            PC->GetPawn()->SetActorLocation(Eye);PC->SetControlRotation((P-Eye).Rotation());
            Fire(P);
            // Isolate the final metre of flight, independent of other cover along the street.
            Travel=P-D*100;Velocity=D*3600;
        }
        if(At(Start+.19f))FScreenshotRequest::RequestScreenshot(I==0?TEXT("Burst10.png"):I==1?TEXT("Wood10.png"):TEXT("Pole10.png"),true,false);
        if(At(Start+.78f)){
            UE_LOG(LogTemp,Display,TEXT("Contact case %d type %d"),I,SoftKind);
            if(SoftKind==(I==0?3:I))SoftTest++;
        }
    }
    if(SoftClock>5){
        bool Pass=SoftTest==3&&NoRunner&&FallenTrees.Num()==2;
        UE_LOG(LogTemp,Display,TEXT("SoftTest %s hits=%d runner=%d fallen=%d"),Pass?TEXT("PASS"):TEXT("FAIL"),SoftTest,NoRunner,FallenTrees.Num());
        FPlatformMisc::RequestExitWithStatus(false,Pass?0:1);
    }
}
