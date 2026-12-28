# Заметки по UE 5.9 (для continuing-сессий)

Собрано 2026-12 по данным dev.epicgames.com / unrealengine.com / forums.unrealengine.com
(поиск сработал до rate-limit; часть страниц не открылась целиком — помечено ⚠).
Локально установлен UE 5.9.0, changelist 61469031, ветка ++UE5+Release-5.9
(проверено по Engine/Build/Build.version).

## Что нового в 5.9 (кратко)
- Фокус релиза — перенос рабочих процессов в редактор:
  - **Unreal MCP server** — интеграция с внешними AI-агентами (можноуправлять
    редактором через MCP; в 5.9 это официальный канал).
  - **Python scripting** — расширен; документация «Scripting the Unreal Editor
    Using Python» (статус Experimental — с осторожностью для shipping).
  - **Unreal Canvas** — генерация ассетов (изображения, видео, 3D-модели)
    внутри редактора; требует API-ключи AI-провайдеров.
- **Web как целевая платформа** — сборка проектов под браузер (аналог нашего
  Preview/index.html, но нативный экспорт).
- Новые инструменты анимации, рендеринга и worldbuilding (детали ⚠ не открыты).
- **Новая EULA с 5.9** (от 10.12.2026): репозиторий GitHub содержит версии
  начиная с 5.9; исходники движка доступны для модификации и распространения.
- Многие новые системы помечены Experimental/Beta — не production-ready.

## Chaos / разрушения (релевантно нашему проекту)
- Документация: «Physics in Unreal Engine», «Chaos Destruction Key Concepts» (5.9).
- **GeometryCollection** (`UGeometryCollectionComponent`) — основной компонент
  динамического разрушения; fracture авторится в редакторе (Geometry Collections
  plugin), clustering model + strain evaluation.
- Интеграция с **Niagara**: Break Events / Collision Events триггерят частицы.
- Рекомендация Epic: **convex collision** для производительности разрушений.
- В нашем проекте используется упрощённая схема: PhysX-совместимые
  UPhysicsConstraintComponent + отдельные меш-куски (RangeYard/RangeFracture),
  а не GeometryCollection. Это осознанный выбор — легче контролировать массы и
  сохранение поз (K/L слот v2).

## Практика для этого проекта
- Сборка: `Tools/Run.ps1` (-BuildOnly, -EngineRoot, -SmokeTest). Проверено на
  5.9.0 / MSVC 14.52 / SDK 10.0.26100.0.
- Автотесты без графики: `-game -RangeCapture`, `-RangeSmokeTest` и прочие
  *Capture-параметры из BeginPlay().
- Python в редакторе может пригодиться для пачечного импорта FBX
  (Content/Buildings → uasset) вместо ручного импорта — проверить доступность
  плагина Python Editor Script Plugin в 5.9.
- MCP-сервер UE теоретически позволяет агенту управлять редактором напрямую —
  кандидат на интеграцию в следующих сессиях (⚠ требования/установка не
  проверены, страница не открылась из-за rate-limit).

## Проверено через Context7 (index dev.epicgames.com, 2026-12-27)
- Release notes 5.9 подтверждены: focus на editor workflows — Unreal MCP server,
  расширенный Python scripting, генерация ассетов Unreal Canvas; также новые
  инструменты анимации/рендеринга/worldbuilding и web-платформа; улучшения от
  community-контрибьюторов на GitHub.
- Control Rig: новая CVar `a.AnimNode.ControlRig.LODThreshold` (кап LOD-порога
  через scalability).
- `UE_EXPERIMENTAL(5.9, ...)` — например, panel drawer в Status Bar (может
  измениться/быть удалён).
- FRichCurve::Keys — с 5.9 ScriptNoExport, editor-property сохранён для
  совместимости с 5.8.
- FSlateBrushTemplates устарел с 5.8 → использовать FAppStyle.

## Chaos — API для наших разрушений (подтверждено в API-доках)
- `UPhysicsConstraintComponent::BreakConstraint()` —BlueprintCallable, штатный
  разрыв связи (мы уже используем этот путь в RangeFracture/RangeYard).
- `SetLinearBreakable(bLinearBreakable, LinearBreakThreshold)` — линейный
  порог разрыва; аналогично есть угловой.
- `FConstraintInstance::InitConstraint(..., FOnConstraintBroken, ...)` —
 нижний API с делегатом сломанного ограничения и plastic deformation.
- `TermComponentConstraint()` — завершение (terminate) компонент-связи.

## Открытые вопросы
- Детали Chaos solver в 5.9 (что именно изменилось движком) ⚠
- Условия запуска Unreal MCP server ⚠
- Полный список breaking changes 5.8→5.9 ⚠