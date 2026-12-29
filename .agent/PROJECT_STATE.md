# FractureUkraine

Корень Git содержит FractureUkraine.uproject. EngineAssociation 5.9, локальный Build.version и Saved/Logs/FractureUkraine.log подтверждают 5.9.0, CL 61469031. Цели проекта Windows и Android. Модуль Runtime FractureUkraine расположен в Source/FractureUkraine. В дескрипторе включены ProceduralMeshComponent и PythonScriptPlugin. Зависимости см. FractureUkraine.Build.cs.

RangeGameMode.cpp запускает генерацию при BeginPlay. RangeHUD отвечает за интерфейс. Для транспорта см. RangeTank, Suspension, VehicleMotion, Traffic, Driver25 и BTR. Данные находятся в Content/City, Content/Buildings, Content/RangeAudio и Content/Surfaces.

Tools/Run.ps1 собирает редактор. Tools/blender содержит Python-сценарии подготовки моделей. Tools/import_buildings.py меняет ассеты, не запускать для аудита. В прежнем логе видны ToolsetRegistry и ModelContextProtocol. Наличие модуля не доказывает активное подключение клиента.

Согласование изменений через Tools/Team.ps1 и .agent/TEAM.jsonl. Справочник .agent/GAMEPLAY.md. Проверки Unreal через Tools/CheckGameplay.ps1. Pi читает корневой AGENTS.md при запуске из доверенного проекта.
