#include "RangeHUD.h"
#include "RangeGameMode.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

void ARangeHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !GEngine) return;

    const FLinearColor Ink(.008f,.017f,.023f,.88f), Gold(1,.54f,.12f), White(.95f,.97f,1);
    DrawRect(Ink,26,26,250,46);
    DrawRect(Gold,26,26,4,46);
    DrawText(TEXT("FRACTURE"),White,43,37,GEngine->GetLargeFont(),1.f);
    DrawText(TEXT("ПОЛИГОН  01"),Gold,157,40,GEngine->GetMediumFont(),1.f);
    const auto* Game=Cast<ARangeGameMode>(GetWorld()->GetAuthGameMode());
    if(!Game)return;
    DrawRect(Ink,26,Canvas->SizeY-99,796,73);
    DrawText(Game->Manual?TEXT("ВРУЧНУЮ"):TEXT("ТАНК"),Gold,42,Canvas->SizeY-88,GEngine->GetMediumFont(),1.1f);
    DrawText(Game->Status,White,147,Canvas->SizeY-88,GEngine->GetMediumFont(),1.1f);
    DrawText(TEXT("ЛКМ  Огонь    ПКМ  Обзор    WASD  Полёт    F  Демо    T  Медленно    M  Режим    R  Заново    K/L  Сохранить / Загрузить"),White,42,Canvas->SizeY-58,GEngine->GetMediumFont(),1.f);
}
