#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/SaveGame.h"
#include "RangeGameMode.generated.h"

class AStaticMeshActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;

UCLASS()
class URangeSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame)
    int32 Removed = 0;
};

UCLASS()
class ARangeGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARangeGameMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    void BuildYard();
    void ResetView();
    UMaterialInstanceDynamic* Paint(uint32 RGB);
    UPROPERTY()
    TObjectPtr<UMaterialInterface> BaseMaterial;
    UPROPERTY()
    TMap<uint32,TObjectPtr<UMaterialInstanceDynamic>> Palette;
    float CaptureTime = -1.f;
    float TestTime = -1.f;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Cube;

    UPROPERTY()
    TArray<TObjectPtr<AStaticMeshActor>> Parts;

    int32 Removed = 0;
    AStaticMeshActor* Box(FVector Center, FVector Size);
    void Rebuild(int32 Mask);
    void RemovePart(int32 Index);
    void Display(const FString& Message);
};
