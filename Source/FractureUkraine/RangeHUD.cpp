#include "RangeHUD.h"
#include "RangeGameMode.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

void ARangeHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !GEngine || FParse::Param(FCommandLine::Get(),TEXT("FleetCapture"))) return;

    const FLinearColor Ink(.008f,.017f,.023f,.88f), Gold(1,.54f,.12f), White(.95f,.97f,1);
    float MX=0,MY=0;
    const bool Hot=GetOwningPlayerController()->GetMousePosition(MX,MY)&&MX>Canvas->SizeX-177&&MX<Canvas->SizeX-20&&MY>=24&&MY<=68;
    DrawRect(Hot?FLinearColor(.38f,.085f,.025f,.98f):Ink,Canvas->SizeX-177,24,157,44);
    DrawRect(Gold,Canvas->SizeX-177,24,4,44);
    DrawText(TEXT("ESC"),Gold,Canvas->SizeX-160,37,GEngine->GetMediumFont(),1.1f);
    DrawText(TEXT("ВЫХОД"),White,Canvas->SizeX-110,37,GEngine->GetMediumFont(),1.1f);
    DrawRect(Ink,26,26,250,46);
    DrawRect(Gold,26,26,4,46);
    DrawText(TEXT("FRACTURE"),White,43,37,GEngine->GetLargeFont(),1.f);
    DrawText(TEXT("МАРИУПОЛЬ"),Gold,157,40,GEngine->GetMediumFont(),1.f);
    DrawRect(Ink,26,74,325,32);
    DrawText(TEXT("V  Город    N  Улица    B  Камера    Home  База"),White,42,81,GEngine->GetMediumFont(),1.f);
    DrawText(TEXT("© OpenStreetMap contributors · OpenFreeMap · OpenMapTiles"),White,28,Canvas->SizeY-22,GEngine->GetSmallFont(),1.f);
    const auto* Game=Cast<ARangeGameMode>(GetWorld()->GetAuthGameMode());
    if(!Game)return;
    if(Game->ShowFPS){
        DrawRect(Ink,Canvas->SizeX-183,74,163,32);
        DrawText(Game->FrameRate>0?FString::Printf(TEXT("%.0f FPS   %.1f мс"),Game->FrameRate,1000/Game->FrameRate):FString(TEXT("FPS   ...")),Gold,Canvas->SizeX-170,81,GEngine->GetMediumFont());
    }
    if(Game->Options){
        DrawRect(FLinearColor(.004,.008,.015,.61),0,0,Canvas->SizeX,Canvas->SizeY);
        float X=Canvas->SizeX*.5f-266,Y=Canvas->SizeY*.5f-216;
        DrawRect(FLinearColor(.015,.027,.039,.99),X,Y,532,432);
        DrawRect(Gold,X,Y,532,3);
        auto Text=[&](FString S,float L,float T,float Scale=1.f){DrawText(S,White,X+L,Y+T,GEngine->GetMediumFont(),Scale);};
        Text(TEXT("НАСТРОЙКИ"),26,18,1.45f);Text(TEXT("F2   /   ESC"),415,23);
        Text(TEXT("Качество"),26,63);
        Text(TEXT("Дальность прорисовки"),26,155);
        auto Choice=[&](float L,float T,float W,FString S,bool Active){
            bool Over=MX>=X+L&&MX<X+L+W&&MY>=Y+T&&MY<Y+T+41;
            DrawRect(Active?Gold:Over?FLinearColor(.14,.19,.22):FLinearColor(.047,.073,.098),X+L,Y+T,W-4,41);
            float Width,Height;GetTextSize(S,Width,Height,GEngine->GetMediumFont());
            DrawText(S,Active?FLinearColor::Black:White,X+L+(W-Width)*.5f-2,Y+T+11,GEngine->GetMediumFont());
        };
        for(int I=0;I<3;I++)Choice(26+I*160,91,160,I==0?TEXT("Экономный"):I==1?TEXT("Средний"):TEXT("Высокий"),Game->Profile==I);
        for(int I=0;I<5;I++)Choice(26+I*96,184,96,I==4?FString(TEXT("Весь город")):FString::Printf(TEXT("%d м"),250<<I),Game->DistanceIndex==I);
        Text(FString::Printf(TEXT("Разрешение  %d%%     ·     Лимит мелких обломков  %d"),Game->Resolution(),Game->BudgetChips()),26,245);
        Text(TEXT("Чувствительность мыши  ·  Пехота"),26,280);
        Text(FString::Printf(TEXT("%d%%"),Game->MousePercent),454,280);
        Choice(26,308,50,TEXT("−"),false);Choice(456,308,50,TEXT("+"),false);
        const float Fill=352.f*(Game->MousePercent-25)/325;
        DrawRect(FLinearColor(.12f,.17f,.21f),X+90,Y+325,352,6);
        DrawRect(Gold,X+90,Y+325,Fill,6);
        DrawRect(White,X+85+Fill,Y+317,10,22);
        Choice(26,366,200,Game->ShowFPS?TEXT("F3   FPS   ВКЛ"):TEXT("F3   FPS   ВЫКЛ"),Game->ShowFPS);
        Choice(230,366,280,TEXT("Вернуться в игру"),false);return;
    }
    DrawRect(Ink,Canvas->SizeX-339,24,154,44);
    DrawText(TEXT("F2   НАСТРОЙКИ"),Gold,Canvas->SizeX-315,37,GEngine->GetMediumFont());
    if(Game->Driver25>=0){
        DrawRect(Ink,24,Canvas->SizeY-110,600,84);
        DrawText(FString::Printf(TEXT("%d км/ч     %s"),FMath::RoundToInt32(Game->CarMotion.Speed*.036),*Game->Navigation25()),Gold,40,Canvas->SizeY-96,GEngine->GetMediumFont());
        DrawText(TEXT("W/S  Ход   A/D  Руль   Пробел  Тормоз   ПКМ  Обзор   C  Камера   E  Выйти после остановки"),White,40,Canvas->SizeY-62,GEngine->GetMediumFont());
        return;
    }
    if(!Game->OnFoot){
    const int HP=Game->HullHP;
    const auto Bar=HP>60?FLinearColor(.24f,.83f,.51f):HP>30?Gold:FLinearColor(1,.18f,.09f);
    DrawRect(Ink,26,276,325,43);
    DrawText(FString::Printf(TEXT("КОРПУС   %d%%     %s"),HP,!HP?TEXT("E  Выйти"):HP<=30?TEXT("КРИТИЧЕСКИЙ УРОН"):HP<=75?TEXT("СНИЖЕНА ТЯГА"):TEXT("")),Bar,42,279,GEngine->GetMediumFont());
    DrawRect(FLinearColor(.16f,.17f,.18f),42,305,290,6);
    DrawRect(Bar,42,305,HP*2.9f,6);
    if(HP>0){
        const int Left=Game->PartHP[0], Right=Game->PartHP[1];
        if(Left<100||Right<100){
            const bool Broken=Left==0||Right==0;
            const auto Alert=Broken?FLinearColor(1,.23f,.12f):Gold;
            const float Top=Canvas->SizeY>=532?374.f:110.f;
            const float Edge=Canvas->SizeY>=532?26.f:Canvas->SizeX-351.f;
            DrawRect(Ink,Edge,Top,325,57);
            DrawRect(Alert,Edge,Top,4,57);
            const TCHAR* Note=(!Left&&!Right)?TEXT("ОБЕ ГУСЕНИЦЫ ОБОРВАНЫ"):
                !Left?TEXT("ОБРЫВ ЛЕВОЙ ГУСЕНИЦЫ"):
                !Right?TEXT("ОБРЫВ ПРАВОЙ ГУСЕНИЦЫ"):
                Left<100&&Right<100?TEXT("ПОВРЕЖДЕНЫ ОБЕ ГУСЕНИЦЫ"):
                Left<100?TEXT("ПОВРЕЖДЕНА ЛЕВАЯ ГУСЕНИЦА"):TEXT("ПОВРЕЖДЕНА ПРАВАЯ ГУСЕНИЦА");
            DrawText(Note,Alert,Edge+16,Top+6,GEngine->GetMediumFont());
            const TCHAR* Effect=(!Game->PartHP[2]||(!Left&&!Right))?TEXT("Ход невозможен"):
                Left==Right?TEXT("Тяга снижена"):Left<Right?TEXT("При движении вперёд тянет влево"):TEXT("При движении вперёд тянет вправо");
            DrawText(Effect,White,Edge+16,Top+30,GEngine->GetMediumFont(),.94f);
        }
        const TCHAR* Labels[]={TEXT("ЛЕВАЯ"),TEXT("ПРАВАЯ"),TEXT("ДВИГ"),TEXT("БАШНЯ")};
        DrawRect(Ink,26,319,325,52);
        for(int I=0;I<4;I++){
            const float X=42+I*76;
            const int Condition=Game->PartHP[I];
            const auto Tint=Condition==100?White:Condition>0?Gold:FLinearColor(1,.22f,.10f);
            DrawText(Labels[I],Tint,X,320,GEngine->GetMediumFont(),.9f);
            DrawText(Condition?FString::Printf(TEXT("%d%%"),Condition):FString(I<2?TEXT("ОБРЫВ"):TEXT("ОТКАЗ")),Tint,X,338,GEngine->GetMediumFont(),.9f);
            DrawRect(FLinearColor(.16f,.17f,.18f),X,359,63,4);
            DrawRect(Tint,X,359,Condition*.63f,4);
        }
    }
    }
    if(Game->OnFoot){
        const float X=Canvas->SizeX*.5f,Y=Canvas->SizeY*.5f;
        if(Game->Health<=0){
            DrawRect(FLinearColor(.013f,.017f,.022f,.62f),0,0,Canvas->SizeX,Canvas->SizeY);
            DrawRect(Ink,X-180,Y-73,360,146);
            DrawRect(FLinearColor(1,.2f,.08f),X-180,Y-73,360,4);
            auto CenterLine=[&](const FString& Label,float Top,FLinearColor Color,float Scale){
                float W=0,H=0;
                GetTextSize(Label,W,H,GEngine->GetMediumFont(),Scale);
                DrawText(Label,Color,X-W*.5f,Top,GEngine->GetMediumFont(),Scale);
            };
            CenterLine(TEXT("БОЕЦ ПОГИБ"),Y-51,White,1.45f);
            CenterLine(TEXT("R  /  Enter     Начать заново"),Y-6,Gold,1.15f);
            CenterLine(TEXT("Esc     Выйти из игры"),Y+32,White,1.f);
            return;
        }
        const auto Tint=Game->HitMark>0?Gold:White;
        DrawRect(Ink,26,108,325,88);
        DrawText(FString::Printf(TEXT("ПЕХОТА     Здоровье %d     Цели %d/2"),Game->Health,Game->Defeated),Game->HitGlow>0?Gold:White,42,116,GEngine->GetMediumFont());
        DrawText(TEXT("1   Автомат      2   Базука      /   Колесо"),White,42,166,GEngine->GetMediumFont());
        if(Game->Tube)DrawText(FString::Printf(TEXT("БАЗУКА     %d     %s"),Game->Rockets,!Game->Rockets?TEXT("Нет ракет"):Game->TubeDelay>0?TEXT("Перезарядка"):TEXT("Готова")),Gold,42,140,GEngine->GetMediumFont());
        else DrawText(FString::Printf(TEXT("АВТОМАТ     %02d / %d    %s"),Game->Ammo,Game->Reserve,Game->MagazineTime>0?TEXT("Перезарядка"):TEXT("R  Магазин")),Gold,42,140,GEngine->GetMediumFont());
        if(Game->AimBlend<.4f||Game->Health<=0){
            DrawRect(Ink,26,Canvas->SizeY-95,362,64);
            DrawText(Game->MagazineTime>0?FString(TEXT("Смена магазина")):Game->Tube&&Game->TubeDelay>0&&Game->Rockets>0?FString(TEXT("Заряжаю базуку")):Game->Status,White,38,Canvas->SizeY-86,GEngine->GetMediumFont(),.92f);
            DrawText(Game->Nearby25()>=0?TEXT("E   Сесть за руль"):TEXT("ЛКМ  Огонь     ПКМ  Прицел     E  В танк     Shift  Бег"),White,38,Canvas->SizeY-59,GEngine->GetMediumFont());
        }
        if(Game->AimBlend>.96f){
            const FLinearColor Red(1,.06f,.012f);
            DrawRect(FLinearColor(1,.04f,.01f,.24f),X-4,Y-4,8,8);
            DrawRect(Red,X-1.5f,Y-1.5f,3,3);
            if(Game->Tube){
                for(int S:{-1,1})DrawRect(Red,X+S*26-13,Y-1,26,2);
                for(int K=0;K<4;K++)DrawRect(Red,X-9+K*2,Y+14+K*10,18-K*4,1);
            }
        }else if(Game->AimBlend<.35f)for(int S:{-1,1}){DrawRect(Tint,X+S*9-3,Y-1,6,2);DrawRect(Tint,X-1,Y+S*9-3,2,6);}
        return;
    }
    DrawRect(Ink,26,239,325,30);
    if(Game->Protected30)DrawText(TEXT("Защита старта до выстрела или выезда за 22 м"),Gold,42,217,GEngine->GetMediumFont());
    DrawText(Game->AtWorks?TEXT("E  Выйти    Z  Город    X  Азовсталь"):TEXT("E  Выйти    Z  Цеха    X  Азовсталь"),Gold,42,245,GEngine->GetMediumFont());
    if(GetOwningPlayerController()->GetPawn()->GetActorLocation().Z>15000){
        const auto Site=Project(FVector(62600,366800,0));
        if(Site.Z>0){
            DrawRect(Ink,Site.X-71,Site.Y-36,142,28);
            DrawText(TEXT("АЗОВСТАЛЬ   [X]"),Gold,Site.X-57,Site.Y-31,GEngine->GetMediumFont());
            DrawRect(Gold,Site.X-4,Site.Y-4,8,8);
        }
    }
    DrawRect(Ink,26,108,325,30);
    DrawText(FString::Printf(TEXT("%.0f км/ч    %s"),Game->SpeedOnScreen()*.036f,Game->WatchRival?TEXT("Танк противника"):TEXT("J  Подвеска   H  Таран   G  Огонь")),Gold,42,114,GEngine->GetMediumFont(),1.f);
    DrawRect(Game->HitGlow>0?FLinearColor(.54f,.075f,.015f,.94f):Ink,26,140,325,31);
    DrawText(Game->Hostiles?FString::Printf(TEXT("Y  Стрелки %d    I  Демо    Попадания %d"),Game->VisibleGuards,Game->ArmorHits):FString(TEXT("Y   Включить стрелков     I   Демо")),White,42,146,GEngine->GetMediumFont(),1.f);
    DrawRect(Ink,26,173,325,32);
    DrawText(Game->Duel?FString::Printf(TEXT("U  Танк РФ  %d%%    Свой  %d%%    O  Бой"),Game->RivalHP,Game->HullHP):FString(TEXT("U  Включить танк РФ     O  Показать бой")),Game->HullHP<=45?Gold:White,42,179,GEngine->GetMediumFont(),1.f);
    DrawRect(Ink,26,Canvas->SizeY-99,824,73);
    if(Game->Duel){
        DrawRect(Ink,26,207,325,30);
        DrawText(Game->WatchRival?FString(TEXT("P  К своему танку    ·    "))+Game->RivalAction:FString(TEXT("P  Камера противника")),Gold,42,213,GEngine->GetMediumFont(),1.f);
    }
    if(Game->WatchRival){
        DrawText(TEXT("КАМЕРА   /   РФ"),Gold,42,Canvas->SizeY-88,GEngine->GetMediumFont(),1.f);
        DrawText(Game->HullHP>0?TEXT("Ваш танк стоит на месте и остаётся под огнём"):TEXT("Ваш танк уничтожен"),White,190,Canvas->SizeY-88,GEngine->GetMediumFont(),1.f);
        DrawText(TEXT("P   Вернуться к управлению      R   Начать заново      Esc   Выйти"),White,42,Canvas->SizeY-58,GEngine->GetMediumFont(),1.f);
        return;
    }
    if(!Game->Manual&&Game->HasSight&&Game->HullHP>0&&Game->PartHP[3]>0){
        const FVector Aim=Project(Game->SightPoint);
        const float X=Aim.X,Y=Aim.Y;
        if(Aim.Z>0){
            const FLinearColor Lime=Game->BlockedSight?Gold:FLinearColor(.48,1,.44);
            auto Line=[&](float A,float B,float C,float D){
                DrawLine(X+A,Y+B,X+C,Y+D,FLinearColor::Black,3.5f);
                DrawLine(X+A,Y+B,X+C,Y+D,Lime,1.5f);
            };
            for(float S:{-1.f,1.f}){
                Line(S*12,0,S*78,0);Line(S*9,10,0,0);
                for(int I=1;I<=4;I++)Line(S*I*18,-3,S*I*18,I%2?4:8);
                Line(S*82,-15,S*82,15);Line(S*82,-15,S*72,-15);
                Line(S*82,15,S*72,15);
            }
            Line(0,-31,0,-12);Line(0,15,0,31);
            DrawRect(Ink,X-55,Y+37,110,26);
            DrawText(FString::Printf(TEXT("%04d  м"),FMath::RoundToInt(Game->RangeM)),Lime,X-31,Y+40,GEngine->GetMediumFont());
            if(Game->BlockedSight)DrawText(Game->AimLimit?TEXT("ВНЕ УГЛА"):TEXT("ПРЕГРАДА"),Gold,X-36,Y-55,GEngine->GetMediumFont());
        }
    }else if(!Game->Manual&&!Game->WatchRival&&!GetOwningPlayerController()->IsInputKeyDown(EKeys::RightMouseButton)){
        DrawRect(White,MX-2,MY-2,4,4);
    }
    DrawText(Game->Manual?TEXT("ВРУЧНУЮ"):(Game->IsFollowing()?TEXT("ТАНК"):TEXT("КАМЕРА")),Gold,42,Canvas->SizeY-88,GEngine->GetMediumFont(),1.1f);
    DrawText(Game->Status,White,147,Canvas->SizeY-88,GEngine->GetMediumFont(),1.1f);
    DrawText(TEXT("E  Выйти   ЛКМ  Огонь    ПКМ  Обзор    WASD  Ход / полёт    F  Демо    T  Медленно    M  Режим    R  Заново    K/L  Сохранить / Загрузить"),White,42,Canvas->SizeY-58,GEngine->GetMediumFont(),1.f);
}
