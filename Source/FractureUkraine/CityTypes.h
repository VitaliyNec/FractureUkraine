#pragma once
#include "CoreMinimal.h"

class UProceduralMeshComponent;
struct FCityFace
{
    uint32 Paint;
    int32 Edge;
    FVector A,B,C;
};
struct FCityWall
{
    FVector A,B;
};
enum class EWallKind : uint8 { Brick,Panel,Slab,Post };
struct FCityPart
{
    EWallKind Kind=EWallKind::Slab;
    float Integrity=1.f;
    bool Brick() const {return Kind==EWallKind::Brick;}
    bool Post() const {return Kind==EWallKind::Post;}
    float Strength() const {return Post()?2.4f:Brick()?.64f:Kind==EWallKind::Panel?1.f:1.48f;}
    UPrimitiveComponent* Body=nullptr;
    FVector Center;
    int Level=0,Column=-1;
    bool Loose=false;
    double Span=0; int Edge=-1;
    double LastFall=0;
    TArray<FVector> Outline;
    TArray<TArray<FVector>> Solids;
    FVector Extrusion=FVector::ZeroVector;
    uint32 Tint=0;
};
struct FCityHouse
{
    double Height=0;
    uint32 Wall=0,Roof=0;
    TArray<FCityFace> Faces;
    TArray<FCityWall> Walls;
    TArray<FCityPart> Parts;
    FBox Bounds=FBox(ForceInit);
    int Levels=0;
    bool Active=false;
};
struct FCityBatch
{
    UProceduralMeshComponent* Display=nullptr;
    UProceduralMeshComponent* Shell=nullptr;
};

struct FSteelMember {
    UProceduralMeshComponent* Body=nullptr;
    FVector Base,Size;
    int Axis=-1,Stack=-1,House=-1;
    double Tip=0;
    uint32 Color=0;
    bool Free=false,Bent=false;
};
struct FTipping {
    TArray<int> Ids;
    FVector Pivot,Axis;
    double Angle=0,Speed=.19,Length=0;
};
struct FCityTree
{
    bool Detailed=false;
    FVector Foot=FVector::ZeroVector;
    TArray<FCityFace> Faces;
    UProceduralMeshComponent* Fallen=nullptr;
    FVector Axis=FVector::ZeroVector;
    double Original=300,Angle=0,Rate=0,Length=300,Radius=18; bool Pole=false;
};

class AStaticMeshActor;
struct FWindowActor
{
    int House=-1;
    FVector Home=FVector::ZeroVector,Out=FVector::ZeroVector;
    USceneComponent* Model=nullptr;
    USceneComponent* Chest=nullptr;
    USceneComponent* Head=nullptr;
    USceneComponent* Shoulder[2]={};
    USceneComponent* Elbow[2]={};
    USceneComponent* Hand[2]={};
    USceneComponent* Weapon=nullptr;
    AStaticMeshActor* Beam=nullptr;
    AStaticMeshActor* Flare=nullptr;
    class UPointLightComponent* Light=nullptr;
    FVector Start=FVector::ZeroVector;
    float Wait=0,Flight=2,Exposure=0,Cover=0,Lean=0;
    int Burst=0;
    bool Clear=false;
};
