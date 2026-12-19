#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/SaveGame.h"
#include "RangeGameMode.generated.h"

class AStaticMeshActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPhysicsConstraintComponent;

UCLASS()
class URangeSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame)
    int32 Seed=0;
    UPROPERTY(SaveGame)
    TArray<int32> Released;
    UPROPERTY(SaveGame)
    TArray<FTransform> Poses;
    UPROPERTY(SaveGame)
    TArray<FTransform> Rubble;
};

struct FRangePiece
{
    UPrimitiveComponent* Mesh=nullptr;
    int32 Level=0;
    int32 Post=-1;
    bool Loose=false;
    FVector Origin;
    TArray<FVector2D> Polygon;
    TArray<int32> Neighbors;
};

UCLASS()
class ARangeGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARangeGameMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    int32 Shots=0;
    bool Flying=false;
    bool Manual=false;
    FString Status;
private:
    void BuildYard();
    void ResetView();
    UMaterialInstanceDynamic* Paint(uint32 RGB);
    UPROPERTY()
    TObjectPtr<UMaterialInterface> BaseMaterial;
    UPROPERTY()
    TMap<uint32,TObjectPtr<UMaterialInstanceDynamic>> Palette;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Cube;
    AStaticMeshActor* Box(FVector Center,FVector Size);
    TArray<FRangePiece> Pieces;
    TArray<AStaticMeshActor*> Debris;
    TArray<UPhysicsConstraintComponent*> Ties;
    int32 Pattern=0;
    void Rebuild(int32 Seed);
    void Floor(int32 Level,FRandomStream& Random);
    void Release(int32 Index);
    void Collapse();
    void Impact(UPrimitiveComponent* Hit,FVector Point,FVector Direction);
    void Chip(const FTransform& Pose,FVector Kick);
    void SaveState();
    void LoadState();
    void BuildTank();
    AStaticMeshActor* Detail(USceneComponent* Base,FVector Offset,FVector Size,uint32 Color,bool Round=false);
    USceneComponent* Turret=nullptr;
    USceneComponent* Barrel=nullptr;
    AStaticMeshActor* Tracer=nullptr;
    class UPointLightComponent* Flash=nullptr;
    TArray<AStaticMeshActor*> Dust;
    FVector Muzzle,Travel,Velocity,Blast;
    float FlightAge=0,BlastAge=10,Cooldown=0;
    void AimAt(FVector Target);
    void Fire(FVector Target);
    void AdvanceShot(float DeltaSeconds);
    float TestTime=-1,DemoTime=-1;
    bool Capture=false,Looking=false;
};

