# Как менять игру и не ломать управление

Запускай Pi из каталога с FractureUkraine.uproject. Сверяй git rev-parse --show-toplevel, git status --short, git diff и .agent/HANDOFF.md. Для короткой задачи прочитай только нужную строку таблицы и соответствующий код. Данные пользователя о баге записывай отдельно от своей гипотезы.

## Передача задач

Постоянный режим задан в AGENTS.md. Новые задачи разработки ведёт Pi с локальной Qwen4 от Start до проверенной сборки и Review. Codex ставит задачу и выполняет только итоговую приёмку или Return. После Return автор Pi сам исправляет и тестирует. Предыдущие задачи с владельцем Codex завершай по фактическим ролям из Status, без самоприёмки и фиктивной смены владельца.

## Журнал

Из PowerShell в корне проекта. Команды примера выполняй по одной на соответствующем этапе. В новой сессии возьми реальный Id из Status. Указывай фактические результаты.

```powershell
./Tools/Team.ps1 Status
$id = (./Tools/Team.ps1 Start -By Pi -Summary 'Проверка посадки' -Scope 'Driver25.cpp' | ConvertFrom-Json).id
./Tools/Team.ps1 Note -Id $id -By Pi -Summary 'Уточнена причина' -Next 'Сверить подсказку'
./Tools/Team.ps1 Review -Id $id -By Pi -Summary 'Изменён выбор транспорта' -Checks 'Указать лог и результат' -Next 'Codex проверяет E рядом с танком'
```

Проверяющий после своей проверки выбирает **одну** команду. Если автор Codex, рецензент Pi. При Return владелец продолжает с тем же ID. При отмене владелец выполняет Stop с причиной и планом. Скрипт сериализует записи, он не блокирует редактор и не проверяет личность.

```powershell
./Tools/Team.ps1 Return -By Codex -Id $id -Summary 'Описать дефект' -Checks 'Привести воспроизведение' -Next 'Исправить одну причину'
./Tools/Team.ps1 Accept -By Codex -Id $id -Summary 'Что подтверждено' -Checks 'Указать свои результаты'
```

## Что проверять

| Симптом | Где смотреть | Проверка |
|---|---|---|
| W/S уводит танк | RangeGameMode.cpp, StreetStart и Tick → Suspension.cpp Drive → RangeTank.cpp MoveHull и ChaseCamera | W, S, FixCapture, ModuleCapture. Сверь ключ, курс HullRoot, боковое смещение, Orbit, PartHP и направление дороги. Угол башни не определяет курс. |
| Танк качается | Suspension.cpp, RoadHeight и PavementZ | RideCapture, KerbCapture. Сохрани подшаги и знак крена. |
| Не садится по E | Infantry.cpp ToggleFoot, Driver25.cpp Nearby25 и UseCar25, RangeHUD.cpp | BoardCapture, FixCapture, Drive25Capture, FootCapture. Подсказка должна выбирать тот же объект. У движущегося транспорта различай фактическую Run и маршрутную Speed. |
| Раскачка или тормоза автомобиля | CarDrive25.h, Driver25.cpp, Traffic.cpp | BoardCapture, Drive25Capture, RamCapture. Проверить седан и грузовик, наезд одним колесом и возврат в покой. Единицы см, с, радианы внутри подвески, градусы в FRotator. |
| Внешний вид машин | Street.cpp, Content/City/Auto*, Tools/blender | Сверить ближний и дальний вид, оси, центр, масштаб и точки колёс. Не править физику ради внешнего вида. |
| Урон и индикация | Armor.cpp ApplyStrike, RangeHUD.cpp | ModuleCapture, TrackLeft.png и TrackRight.png. PartHP по порядку — левая, правая, двигатель, башня. Разная тяга может вызвать поворот. При сбросе все 100. |
| Изменился ИИ | BTR.cpp, RivalMotion.cpp, WindowGuards.cpp, Infantry.cpp | BTRCapture, HuntCapture, FootCapture. Проверить позиции, обзор и препятствия после смены старта до правок ИИ. |
| Изменился город | RangeYard.cpp, CityPhysics.cpp, Industrial.cpp | RangeSmokeTest, IndustryCapture, StreetCapture. Мир строится при BeginPlay. Не импортировать ассеты для диагностики. |

## Проверки из корня

```powershell
./Tools/CheckGameplay.ps1 -Modes W,S,FixCapture,ModuleCapture
./Tools/CheckGameplay.ps1 -Modes BoardCapture,Drive25Capture
git diff --check
```

Скрипт собирает Editor, запускает отдельные процессы без звука и читает уникальные Saved/Logs/Team-*.log. Снимки в Saved/Screenshots/WindowsEditor. Сначала проверь отсутствие конкурирующей сборки. Не считай один код выхода доказательством. Не перезаписывай пользовательский ZIP. Для запуска актуальной сборки используй Start-Range.cmd после успешной компиляции. Результаты тестов редактора не подтверждают работоспособность старого EXE.

0.6.2 — C в авто переключает салон. Защита до выезда за 22 м или выстрела. Регрессии WalkCapture и WheelCapture обязательны при правке движения. Сценарий CityCapture учитывает падение панели более чем на 95 см до дробления.
