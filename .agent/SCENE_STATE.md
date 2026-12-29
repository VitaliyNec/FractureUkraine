# Состояние сцены

По Config/DefaultEngine.ini обе стартовые карты указывают на /Engine/Maps/Entry. GlobalDefaultGameMode задан как /Script/FractureUkraine.RangeGameMode. На момент первичной проверки в Content нет файлов .umap.

В ARangeGameMode::BeginPlay найдены вызовы BuildYard, InitCity, LoadForest, BuildSteel, BuildTank, InitGuards, BuildRival, BuildBTR, InitStreet. Это сведения из исходников. Список акторов открытого мира, трансформы, состояние PIE и показатели FPS не подтверждены. Пустой Entry до запуска не означает отсутствия города.

Уличный старт перенесён на ось направления отрезка Roads.bin с боковым смещением 125 см. В UE 5.9.0 проверены снимки StartProbeW60, TrackLeft и TrackRight. Это runtime, постоянные ассеты уровней не изменялись.
