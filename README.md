# DEAD AIR

Атмосферная игра о ночной смене на горном радиопосту. Игрок принимает эфир, работает с кассетами и компьютером и решает, как ответить на сигнал бедствия.

## Запуск

- **Готовая Windows-сборка.** Распакуйте ZIP целиком и запустите `DEAD AIR.exe`. Требуются Windows x64 и DirectX 11. Если системе нужны компоненты запуска, установщик находится в `Engine/Extras/Redist/en-us/UEPrereqSetup_x64.exe`.
- **Готовая Linux-сборка.** Распакуйте TAR.GZ и запустите `./DEAD-AIR.sh`. Требуются Linux x86_64 и драйвер Vulkan. В главном меню используется статичный фон.
- **Исходный проект.** После клонирования ветки `dev` выполните `git lfs pull` и откройте `nto_dead_air/nto_dead_air.uproject` в Unreal Engine **5.0.3**. Начальная карта — `/Game/UI/MainMenuMap`, игровая — `/Game/StationIntegration/StationIntegrationMap`.

ЛКМ открывает приборы и взаимодействует с ними. ПКМ возвращает к общему виду. `Esc` открывает паузу. Автосохранение показывается отдельной строкой в меню загрузки.

## Упаковка

В Unreal Editor используйте `Platforms → Windows → Package Project` с конфигурацией Shipping и установленным Windows SDK. Для Linux x86_64 из Windows нужен кросс-компилятор UE 5.0 v20. В коде игры используются Blueprint, UMG и Data Table. Исходные ассеты загружаются через Git LFS.

## Как устроена смена

```mermaid
flowchart LR
    Player[Игрок] --> Input[BP_OperatorController]
    Input --> Camera[BP_DeskWorkstationRig]
    Input --> Instrument[BPI_Instrument]
    Instrument --> Devices[Радио, дека, ЭЛТ, блокнот]
    Tables[Таблицы частот, кассет и реплик] --> Devices
    Devices --> Manager[BP_MenuManager]
    Manager --> Result[Письма, архив, сюжетный выбор]
    Manager <--> Save[SG_StationCheckpoint]
```

Частота, положение ленты и введённый ответ поступают из приборов. Диспетчер смены проверяет условия задания и открывает письмо или запись. При потере настройки во время SOS незавершённый захват отбрасывается. После полного приёма запись становится доступна в архиве. Три ручных слота и автосохранение хранят состояние приборов, письма, записи и сюжетные решения.

Источники материалов перечислены в [CREDITS.md](CREDITS.md).
