#include "RangeHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

void ARangeHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !GEngine) return;
    const float X=Canvas->SizeX*.5f, Y=Canvas->SizeY*.5f;
    const FLinearColor Ink(.008f,.017f,.023f,.88f), Gold(1,.54f,.12f), White(.95f,.97f,1);
    DrawRect(Ink,26,26,250,46);
    DrawRect(Gold,26,26,4,46);
    DrawText(TEXT("FRACTURE"),White,43,37,GEngine->GetLargeFont(),1.f);
    DrawText(TEXT("ПОЛИГОН  01"),Gold,157,40,GEngine->GetMediumFont(),1.f);
    DrawRect(Ink,26,Canvas->SizeY-66,657,38);
    DrawText(TEXT("Home  Камера     WASD  Полёт     ЛКМ  Убрать     R  Заново     K  Сохранить     L  Загрузить"),White,41,Canvas->SizeY-56,GEngine->GetMediumFont(),1.05f);
    for(int32 S : {-1,1})
    {
        DrawLine(X+S*5,Y,X+S*13,Y,Ink,4);
        DrawLine(X,Y+S*5,X,Y+S*13,Ink,4);
        DrawLine(X+S*5,Y,X+S*13,Y,White,2);
        DrawLine(X,Y+S*5,X,Y+S*13,White,2);
    }
    DrawRect(Gold,X-2,Y-2,4,4);
}
