#include "RangeGameMode.h"
#include "Components/BoxComponent.h"
#include "Engine/Texture2D.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "ProceduralMeshComponent.h"
#include "Misc/FileHelper.h"
#include "Serialization/MemoryReader.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace {
bool IsGrass23(uint32 Color)
{
    return Color==0x586e2e||Color==0x4c6127||Color==0x607339||Color==0x384e1b||Color==0x849745;
}
bool IsFoliageTint(uint32 Color)
{
    switch(Color){
        case 0x23331e: case 0x334923: case 0x455a26: case 0x65773c: case 0x758543:
        case 0x233426: case 0x314931: case 0x415d36: case 0x597744: case 0x799350:
            return true;
        default:return false;
    }
}
}

UMaterialInstanceDynamic* ARangeGameMode::Paint(uint32 RGB)
{
    if(auto* Existing=Palette.Find(RGB)) return Existing->Get();
    const uint32 Key=RGB;
    const TCHAR* Surface=nullptr;
    float Meters=4.f,Gain=1.f,Rough=.84f;
    switch(RGB){
        case 0x798d8b: case 0x716d64: case 0x657d82: case 0x918473: case 0x956857:
        case 0x686360: case 0x807969: case 0xaaa59c:
            Surface=TEXT("worn_plaster_wall");Gain=2.65f;Meters=3.1f;break;
        case 0x797b79: case 0x8a8982:
            Surface=TEXT("cracked_concrete_wall");Gain=1.42f;Meters=1.75f;break;
        case 0xaaa696: case 0xb5ab93: case 0xaba696:
            Surface=TEXT("concrete_floor_damaged_01");Gain=2.4f;Meters=4;break;
        case 0xe1d8b7: case 0x85847b:
            Surface=TEXT("concrete_floor_damaged_01");Gain=2.25f;Meters=2.8f;break;
        case 0x464f55: case 0x515659: case 0x574d45:
            Surface=TEXT("asphalt_02");Meters=8.2f;Gain=2.45f;break;
        case 0x858888: case 0x949994: case 0x666766: case 0x848584: case 0x525b60:
            Surface=TEXT("concrete_floor_damaged_01");Gain=8;Meters=5;break;
        case 0xceccc0: case 0x978878: case 0xd58a41:
            Surface=TEXT("cracked_concrete_wall");Gain=1.06f;Meters=2.8f;
            RGB=RGB==0xd58a41?0x978c78:RGB;break;
        case 0xb58b72: case 0x865549: case 0x77645a:
            Surface=TEXT("factory_brick");Gain=2.05f;break;
        case 0xc5bca7: case 0xada494: case 0xc3aa88: case 0x98958b: case 0xd1c8b5:
            Surface=TEXT("cracked_concrete_wall");Gain=1.18f;Meters=8;break;
        case 0x43552f: case 0x526438: case 0x394d35: case 0x64763f:
            Surface=TEXT("forest_leaves_03");Gain=6.1f;Meters=2;break;
        case 0x495e38: case 0x79844e: case 0x697b46: case 0x75844e:
            Surface=TEXT("grass_ground");Gain=3;Meters=7;break;
        case 0x898868: case 0x99927f: case 0x918d78: case 0x898783: case 0xa59a8b:
            Surface=TEXT("aerial_grass_rock");Gain=1.55f;Meters=10;break;
        case 0x59664b: case 0x78835c: case 0x282d27: case 0x9d4531: case 0x37566a: case 0x416b6d: case 0xb8aa89: case 0x283039:
            Surface=TEXT("rusty_metal_02");Gain=1.15f;Meters=3;Rough=.68f;break;
    }
    UMaterialInterface* Parent=BaseMaterial;
    switch(RGB){
        case 0x1d303b:
            if(auto* Glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/Fleet24/M_CarGlass24.M_CarGlass24")))Parent=Glass;
            break;
        case 0x538aad:case 0x9f3026:case 0xe0ddd1:case 0x586f86:case 0xb5bab6:case 0x395349:
            if(auto* Enamel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/Fleet24/M_Enamel24.M_Enamel24")))Parent=Enamel;
            break;
        case 0x35444a: case 0x677679: case 0x485963: case 0x829699: case 0x46575a:
        case 0x111619: case 0x15191c:
            if(auto* Pane=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_Pane.M_Pane")))Parent=Pane;
            break;
    }
    if(IsGrass23(RGB)){
        if(auto* Grass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/Detail23/M_Grass23.M_Grass23")))Parent=Grass;
    }
    if(IsFoliageTint(RGB)){
        if(auto* Leaves=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/Detail23/M_Twig23.M_Twig23")))Parent=Leaves;
    }
    UTexture2D* Photo=nullptr;
    UTexture2D *Relief=nullptr,*Packed=nullptr;
    if(Surface){
        const FString Path=FString::Printf(TEXT("/Game/Surfaces/%s.%s"),Surface,Surface);
        Photo=LoadObject<UTexture2D>(nullptr,*Path);
        if(auto* Shader=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/M_Surface.M_Surface"));Shader&&Photo)
            Parent=Shader;
        else Gain=1;
        if(Photo){
            auto Map=[&](const TCHAR* Suffix){
                FString Asset=FString(Surface)+Suffix;
                return LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Surfaces/Detail23/%s.%s"),*Asset,*Asset));
            };
            Relief=Map(TEXT("_nor_dx")); Packed=Map(TEXT("_arm"));
            if(Relief&&Packed){
                if(auto* Shader=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/Detail23/M_Street23.M_Street23")))Parent=Shader;
            }
        }
    }
    auto* Mat=UMaterialInstanceDynamic::Create(Parent,this);
    if(Photo){
        if(Relief&&Packed){
            Mat->SetTextureParameterValue(TEXT("Relief"),Relief);
            Mat->SetTextureParameterValue(TEXT("Packed"),Packed);
            Mat->SetScalarParameterValue(TEXT("DetailLevel"),Profile);
            Mat->SetScalarParameterValue(TEXT("Facade"),FCString::Strstr(Surface,TEXT("wall"))||FCString::Strstr(Surface,TEXT("brick"))?1.f:0.f);
        }
        Mat->SetTextureParameterValue(TEXT("Surface"),Photo);
        Mat->SetScalarParameterValue(TEXT("Meters"),Meters);
        Mat->SetScalarParameterValue(TEXT("Roughness"),Rough);
    }
    FLinearColor Tone=FLinearColor::FromSRGBColor(FColor(RGB>>16,(RGB>>8)&255,RGB&255))*Gain;
    if(Key==0x99927f||Key==0x898868||Key==0x918d78)
        Tone*=FLinearColor(.44f,.66f,.61f);
    if(Key==0x59664b||Key==0x78835c||Key==0x282d27)
        Tone*=FLinearColor(.47f,.72f,.98f);
    if(Key==0x43552f||Key==0x526438||Key==0x394d35||Key==0x64763f)
        Tone*=FLinearColor(.53f,.95f,.94f);
    Mat->SetVectorParameterValue(TEXT("Color"),Tone);
    Palette.Add(Key,Mat);
    return Mat;
}

void ARangeGameMode::BuildYard()
{
    auto* W=GetWorld();
    auto* Grade=W->SpawnActor<APostProcessVolume>();
    Grade->bUnbound=true;
    auto& Film=Grade->Settings;
    Film.bOverride_ColorSaturation=true;
    Film.ColorSaturation=FVector4(1,1,1,.87);
    Film.bOverride_ColorContrast=true;
    Film.ColorContrast=FVector4(1,1,1,1.045);
    Film.bOverride_AutoExposureBias=true;Film.AutoExposureBias=-.34f;
    Film.bOverride_BloomIntensity=true;Film.BloomIntensity=.21f;
    Film.bOverride_AmbientOcclusionIntensity=true;Film.AmbientOcclusionIntensity=.74f;
    Film.bOverride_AmbientOcclusionRadius=true;Film.AmbientOcclusionRadius=62.f;
    Film.bOverride_AutoExposureMinBrightness=Film.bOverride_AutoExposureMaxBrightness=true;
    Film.AutoExposureMinBrightness=Film.AutoExposureMaxBrightness=0.55f;
    Film.bOverride_FilmGrainIntensity=true;Film.FilmGrainIntensity=0;
    if(auto* SkyMat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surfaces/Detail23/M_Sky23.M_Sky23"))){
        auto* Dome=W->SpawnActor<AStaticMeshActor>()->GetStaticMeshComponent();
        Dome->SetMobility(EComponentMobility::Movable);
        Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);Dome->SetCastShadow(false);
        Dome->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
        Dome->GetOwner()->SetActorEnableCollision(false);
        Dome->SetCollisionProfileName(TEXT("NoCollision"));Dome->SetCollisionResponseToAllChannels(ECR_Ignore);
        Dome->SetWorldScale3D(FVector(26000));Dome->SetMaterial(0,SkyMat);
    }else W->SpawnActor<ASkyAtmosphere>();
    auto* Sun=W->SpawnActor<ADirectionalLight>(FVector(0,0,4000),FRotator(-21,123,0))->GetLightComponent();
    Sun->SetMobility(EComponentMobility::Movable);
    CastChecked<UDirectionalLightComponent>(Sun)->SetForwardShadingPriority(1);
    CastChecked<UDirectionalLightComponent>(Sun)->SetAtmosphereSunLight(true);
    Sun->SetIntensity(5.35f);
    Sun->SetLightColor(FLinearColor(1,.891f,.766f));
    auto* Day=CastChecked<UDirectionalLightComponent>(Sun);
    Day->SetDynamicShadowDistanceMovableLight(24000.f);
    Day->SetDynamicShadowCascades(4);
    auto* Fill=W->SpawnActor<ADirectionalLight>(FVector(0,0,3500),FRotator(-32,-48,0))->GetLightComponent();
    Fill->SetMobility(EComponentMobility::Movable);
    CastChecked<UDirectionalLightComponent>(Fill)->SetAtmosphereSunLight(false);
    Fill->SetCastShadows(false);
    Fill->SetIntensity(.32f);
    Fill->SetLightColor(FLinearColor(.72f,.84f,1));
    auto* Ambient=W->SpawnActor<ASkyLight>()->GetLightComponent();
    Ambient->SetMobility(EComponentMobility::Movable);
    Ambient->SetLowerHemisphereColor(FLinearColor(.17f,.19f,.23f));
    Ambient->SetIntensity(1.19f);
    Ambient->RecaptureSky();
    auto* Fog=W->SpawnActor<AExponentialHeightFog>()->GetComponent();
    Fog->SetFogDensity(.005f);
    Fog->SetFogHeightFalloff(.015f);
    Fog->SetStartDistance(1650);
    Fog->SetFogInscatteringColor(FLinearColor(.4f,.53f,.68f));

    // Batch static scenery by material. Keep decorations out of the damage trace.
    auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    auto* Scenery=W->SpawnActor<AActor>();
    TMap<uint32,UInstancedStaticMeshComponent*> Groups;
    auto Add=[&](uint32 Color,FVector P,FVector Size,bool Round=false){
        auto& Group=Groups.FindOrAdd(Color|(Round?0x1000000:0));
        if(!Group){
            Group=NewObject<UInstancedStaticMeshComponent>(Scenery);
            Group->SetStaticMesh(Round?Cylinder:Cube.Get());
            Group->SetMaterial(0,Paint(Color));
            const bool Obstacle=Color==0x949994||Color==0x37566a||Color==0x9d4531||Color==0x416b6d||Color==0xb8aa89;
            Group->SetCollisionEnabled(Obstacle?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
            if(Obstacle){
                Group->SetCollisionResponseToAllChannels(ECR_Ignore);
                Group->SetCollisionResponseToChannel(ECC_Vehicle,ECR_Block);
                Group->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
            }
            Group->RegisterComponent();
        }
        Group->AddInstance(FTransform(FQuat::Identity,P,Size/100.),true);
    };
    constexpr uint32 Yellow=0xffb22e, Dark=0x283039, White=0xd6d7ca;
    for(int S : {-1,1}){
        Add(Yellow,{S*810.,0,1},{10,1440,1});
        Add(Yellow,{0,S*720.,1},{1620,10,1});
        for(int i=-6;i<=6;++i){
            Add(White,{S*760.,i*100.,1},{i%5==0?70.:34.,5,1});
            Add(White,{i*100.,S*670.,1},{5,i%5==0?70.:34.,1});
        }
        if(S>0) for(int i=-4;i<=4;++i){
            Add(0x565b5b,{i*190.,0,.3},{1.5,1599,.4});
            Add(0x565b5b,{0,i*190.,.3},{1799,1.5,.4});
        }
        for(int i=-12;i<=12;i++){
            Add(White,{i*420.,S*1600.,-4},{180,14,1});
            Add(White,{S*1950.,i*420.,-4},{14,180,1});
        }
    }
    // Perimeter barriers, cargo containers and floodlights.
    for(int S : {-1,1})for(int i=-4;i<=4;i++){
        const double X=i*490.,Y=S*1100.;
        Add(0x949994,{X,Y,39},{445,75,88});
        Add(Dark,{X,Y,89},{445,38,14});
        for(int j=-3;j<=3;j++) Add(Yellow,{X+j*62.,Y,89},{31,40,15});
    }
    auto Container=[&](FVector P,uint32 Color){
        Add(Color,P,{590,243,246});
        for(int s : {-1,1}){
            for(int i=-13;i<=13;i++)Add(Color,P+FVector(i*21,s*123,0),{8,6,226});
            for(int z : {-117,117})Add(Dark,P+FVector(0,s*123,z),{600,9,12});
            for(int y : {-104,-24,24,104})Add(White,P+FVector(s*299,y,0),{5,4,220});
        }
    };
    for(int S : {-1,1})for(int i=-3;i<=3;i++){
        const FVector P(i*625.,S*2200.,120);
        Container(P,i%2?0x37566a:0x9d4531);
        if(i%3)Container(P+FVector(0,0,250),i%2?0x416b6d:0xb8aa89);
    }
    LoadSceneMesh(TEXT("Mariupol25"));
}

// Query the same planar triangles that are drawn. Raised kerbs and loose debris
// are resolved separately, so crossing asphalt cannot inherit their heights.
double ARangeGameMode::PavementZ(FVector P) const
{
    double Z=-40.;
    auto* Ids=RoadGrid.Find(FIntPoint(FMath::FloorToInt(P.X/3200.),FMath::FloorToInt(P.Y/3200.)));
    if(Ids)for(int Id:*Ids){
        const auto& S=RoadTriangles[Id];
        if(S.A.Z<=Z)continue;
        if((((S.B-S.A)^(P-S.A)).Z<=.0001)&&
           (((S.C-S.B)^(P-S.B)).Z<=.0001)&&
           (((S.A-S.C)^(P-S.C)).Z<=.0001))Z=S.A.Z;
    }
    return Z;
}

void ARangeGameMode::LoadSceneMesh(const TCHAR* Name,USceneComponent* Pivot)
{
    TArray<uint8> Bytes;
    if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/FString::Printf(TEXT("City/%s.bin"),Name)))){
        UE_LOG(LogTemp,Error,TEXT("Missing geometry %s"),Name);
        return;
    }
    FMemoryReader Stream(Bytes);
    auto* City=Pivot?Pivot->GetOwner():GetWorld()->SpawnActor<AActor>();
    auto* Geometry=NewObject<UProceduralMeshComponent>(City);
    if(Pivot)Geometry->SetupAttachment(Pivot);else City->SetRootComponent(Geometry);
    Geometry->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Geometry->RegisterComponent();
    if(FCString::Strncmp(Name,TEXT("FP_"),3)==0)Geometry->SetCastShadow(false);
    constexpr double CellWidth=3200.;
    int32 Section=0;
    while(Stream.TotalSize()-Stream.Tell()>=8){
        uint32 Color=0;
        int32 Count=0;
        Stream<<Color<<Count;
        if(!Count&&!Color&&FCString::Strcmp(Name,TEXT("Gardens"))==0){
            Gardens.Add(Geometry);
            if(Stream.AtEnd())break;
            City=GetWorld()->SpawnActor<AActor>();Geometry=NewObject<UProceduralMeshComponent>(City);
            City->SetRootComponent(Geometry);Geometry->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Geometry->RegisterComponent();Section=0;continue;
        }
        if(Count<=0||Count%3||Count>2000000||int64(Count)*12>Stream.TotalSize()-Stream.Tell())break;
        TArray<FVector> V,N;
        TArray<int32> I;
        V.Reserve(Count);N.Reserve(Count);I.Reserve(Count);
        for(int32 i=0;i<Count;++i){
            float X,Y,Z;
            Stream<<X<<Y<<Z;
            V.Emplace(X*100.,Y*100.,Z*100.);
            I.Add(i);
            if(i%3==2){
                FVector Normal=FVector::CrossProduct(V[i]-V[i-2],V[i-1]-V[i-2]).GetSafeNormal();
                N.Add(Normal);N.Add(Normal);N.Add(Normal);
            }
        }
        if(Color==0x43552f||Color==0x526438||Color==0x394d35||Color==0x64763f){
            TMap<FVector,FVector> Sums;
            for(int32 j=0;j<Count;++j)Sums.FindOrAdd(V[j],FVector::ZeroVector)+=N[j];
            for(int32 j=0;j<Count;++j)N[j]=Sums.FindChecked(V[j]).GetSafeNormal();
        }
        // Keep kerbs out of the city-wide triangle collision. Each cut strip
        // has its own tight box, taken directly from its rendered end vertices.
        if(Color==0x85847b&&FCString::Strcmp(Name,TEXT("Mariupol25"))==0){
            UE_LOG(LogTemp,Display,TEXT("Street kerbs=%d bytes=%d"),Count/36,Bytes.Num());
            for(int J=0;J+35<Count;J+=36){
                const FVector Axis=V[J+5]-V[J];
                const FVector Across=V[J+18]-V[J];
                const FVector Rise=V[J+1]-V[J];
                auto* Kerb=NewObject<UBoxComponent>(City);
                Kerb->SetupAttachment(Geometry);
                Kerb->SetRelativeLocationAndRotation(V[J]+(Axis+Across+Rise)*.5,Axis.Rotation());
                Kerb->InitBoxExtent(FVector(Axis.Size(),Across.Size(),Rise.Size())*.5);
                Kerb->SetGenerateOverlapEvents(false);
                Kerb->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
                Kerb->SetCollisionObjectType(ECC_WorldStatic);
                Kerb->SetCollisionResponseToAllChannels(ECR_Ignore);
                Kerb->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Block);
                Kerb->ComponentTags.Add(TEXT("RoadBed"));
                Kerb->ComponentTags.Add(TEXT("Kerb"));
                Kerb->RegisterComponent();
            }
        }else if(!Pivot&&Color!=0x387584&&Color!=0x868246&&Color!=0x646835&&Color!=0xe1d8b7&&FCString::Strcmp(Name,TEXT("Gardens"))!=0){
            for(int J=0;J<Count;J+=3){
                // Asphalt and terrain are horizontal. Never cook markings, foliage
                // or a raised strip into the continuous ground collision.
                if(V[J].Z>0||V[J+1].Z>0||V[J+2].Z>0||N[J].Z<.95)continue;
                const FVector A=V[J],B=V[J+1],C=V[J+2];
                int Id=RoadTriangles.Add(FRoadSurface{A,B,C});
                for(int X=FMath::FloorToInt(FMath::Min3(A.X,B.X,C.X)/CellWidth);X<=FMath::FloorToInt(FMath::Max3(A.X,B.X,C.X)/CellWidth);X++)
                for(int Y=FMath::FloorToInt(FMath::Min3(A.Y,B.Y,C.Y)/CellWidth);Y<=FMath::FloorToInt(FMath::Max3(A.Y,B.Y,C.Y)/CellWidth);Y++)
                    RoadGrid.FindOrAdd(FIntPoint(X,Y)).Add(Id);
            }
        }
        if(Color==0x387584)Water=V;
        if(Pivot&&FCString::Strncmp(Name,TEXT("Auto"),4)==0&&
            (Color==0x538aad||Color==0x9f3026||Color==0x586f86||Color==0xb5bab6||Color==0x395349||Color==0xe0ddd1||Color==0x1d303b)){
            // Blend neighbouring body facets, preserving sharp folds and door edges.
            TMultiMap<FVector,int> Adj;
            for(int I0=0;I0<Count;++I0)Adj.Add(V[I0],I0);
            const auto Raw=N;
            for(int I0=0;I0<Count;++I0){
                FVector Sum=Raw[I0];
                for(auto It=Adj.CreateConstKeyIterator(V[I0]);It;++It)
                    if(It.Value()!=I0&&(Raw[I0]|Raw[It.Value()])>.79)Sum+=Raw[It.Value()];
                N[I0]=Sum.GetSafeNormal();
            }
        }
        TArray<FVector2D> UV;
        if(Pivot){
            for(int j=0;j<Count;j++){
                const auto A=N[j].GetAbs();
                const auto P=V[j]/100.;
                UV.Add(A.Z>FMath::Max(A.X,A.Y)?FVector2D(P.X,P.Y):FVector2D(A.X>A.Y?P.Y:P.X,-P.Z));
            }
        }else if(IsGrass23(Color)&&FCString::Strcmp(Name,TEXT("Gardens"))==0){
            // Opposite faces can belong to distinct streaming tiles. Match by height.
            UV.Reserve(Count);
            for(int j=0;j<Count;j+=3){
                const int Tip=V[j].Z>V[j+2].Z?j:j+2;
                const int Other=Tip==j?j+2:j;
                const auto Root=(V[Other]+V[j+1])*.5;
                const auto Lean=(V[Tip]-Root).GetSafeNormal2D();
                const double Seed=FMath::Sin(Root.X*.096+Root.Y*.071);
                V[Tip]+=Lean*(5.+6.*Seed);
                V[Tip].Z*=.83+.17*Seed;
                for(int k=j;k<j+3;k++){
                    if(k!=Tip)V[k]=Root+(V[k]-Root)*.74;
                    N[k]=(FVector::UpVector+Lean*.32).GetSafeNormal();
                    UV.Emplace(.5,k==Tip?1.:0.);
                }
            }
        }else if(IsFoliageTint(Color)){
            UV.Reserve(Count);
            for(int32 j=0;j<Count;j+=3){
                UV.Emplace(-1,0);UV.Emplace(0,1);UV.Emplace(1,0);
            }
        }
        Geometry->CreateMeshSection(Section,V,I,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        auto* Material=Paint(Color);
        if(Pivot&&FCString::Strncmp(Name,TEXT("Auto"),4)!=0){
            const bool Fabric=FCString::Strncmp(Name,TEXT("Rig"),3)==0;
            if(auto* Field=LoadObject<UMaterialInterface>(nullptr,Fabric?TEXT("/Game/Surfaces/M_FieldPaint.M_FieldPaint"):TEXT("/Game/Surfaces/Detail23/M_Armor23.M_Armor23"))){
                uint32 Dye=Color;
                const bool Camouflage=Color==0x51543a||Color==0x68694b||Color==0x404633;
                if(Camouflage&&!Fabric)Dye=Color==0x51543a?0x465043:(Color==0x68694b?0x73775c:0x323b36);
                if(Color==0x414235||Color==0x555643||Color==0x32342c)Dye=Color==0x414235?0x394339:Color==0x555643?0x515d4b:0x282e2a;
                Material=UMaterialInstanceDynamic::Create(Field,Geometry);
                Material->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(Dye>>16,(Dye>>8)&255,Dye&255)));
                Material->SetScalarParameterValue(TEXT("Pattern"),Camouflage?(Fabric?.72f:1.f):((Color==0x414235||Color==0x32342c)?.37f:0.f));
                if(FCString::Strncmp(Name,TEXT("Rival"),5)==0)
                    RivalPaint.Add(Material,FLinearColor::FromSRGBColor(FColor(Dye>>16,(Dye>>8)&255,Dye&255)));
                else if(FCString::Strncmp(Name,TEXT("BTR"),3)==0||FCString::Strncmp(Name,TEXT("BMP"),3)==0)
                    BTRPaint.Add(Material,FLinearColor::FromSRGBColor(FColor(Dye>>16,(Dye>>8)&255,Dye&255)));
            }
        }
        Geometry->SetMaterial(Section++,Material);
    }
    UE_LOG(LogTemp,Display,TEXT("%s geometry sections %d"),Name,Section);
}

