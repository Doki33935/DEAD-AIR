# Звукачу — что сделать и когда

Ты отвечаешь за весь звук демо: голоса, аппаратуру, комнату, погоду, тарелку и музыкальную атмосферу. Игра длится 20–30 минут; не нужно сочинять 30 минут музыки или делать отдельный звук на каждый предмет.
Слова, персонажи и эмоции находятся в [AUDIO_SCENARIO](AUDIO_SCENARIO.md). Этого файла и сценария достаточно для начала.

На 28 ноября сюжетные дорожки подключены, включая присланный дубль после T2. Текущая задача — прослушать прохождение в игре и передать только нужные замены. Первоначальный план записи и форматы файлов приведены ниже.

### Звуки станции из поставки 28 ноября

| Звук | Источник и применение |
|---|---|
| Фон комнаты и ветер | `ambience_2.wav` и `winds_2.wav` из командной поставки. Подготовлены бесшовные петли. Фон стерео, ветер звучит из области окна. |
| Сигнал почты и кнопка питания ЭЛТ | DRAGON-STUDIO, Pixabay Content License. Button Press 3 звучит при включении и выключении. [Distorted Electronic Click](https://pixabay.com/sound-effects/technology-distorted-electronic-click-472367/) · [Button Press 3](https://pixabay.com/sound-effects/film-special-effects-button-press-3-386171/) |
| Клик интерфейса ЭЛТ | Короткий программно синтезированный тон в духе настольных интерфейсов начала 2000-х. [Скрипт синтеза](../Tools/RadioBuilder/Audio/prepare_station_effects.py) |
| Клавиши деки | Короткий щелчок из присланного эффекта SoundReality, Pixabay Content License. Звучит у деки при нажатии PLAY, FF, STOP, REW и REC. [Closing Tape Cassette](https://pixabay.com/sound-effects/film-special-effects-closing-tape-cassette-172756/) |
| Извлечение и вставка кассеты | SoundReality, Pixabay Content License. Звуки срабатывают при начале соответствующего движения. [Cassette Eject](https://pixabay.com/sound-effects/film-special-effects-cassette-eject-172757/) · [Tape Cassette Insert](https://pixabay.com/sound-effects/film-special-effects-tape-cassette-insert-172758/) |
| Щелчки ручек радио и акцент плохой концовки | Шесть вариантов нарезаны из `radio_tumblers.mp3` с сохранением разницы в громкости. При повороте ручки соседние щелчки используют разные варианты. Короткий акцент у тарелки взят из `scrimer.mp3`. [Подготовка щелчков](../Tools/RadioBuilder/Audio/prepare_knob_detents.py) |
| Музыка главного меню | `soundtrack.mp3` и звуковая дорожка `mix.mp4` из командной поставки сведены в стереопетлю на 86,5 с. Переходы занимают 3,2 и 2,6 с. [Подготовка звука](../Tools/RadioBuilder/Audio/prepare_station_music.py) |
| Фоновая музыка в игре | Спокойная часть `background.mp4` из командной поставки сведена в стереопетлю на 24,9 с. Громкость снижается во время обычной речи и кассет. Во вступлении, отдыхе, SOS, ночной диктовке, T2 и финале музыка уступает место звукам сцены. [Подготовка игрового фона](../Tools/RadioBuilder/Audio/prepare_gameplay_audio.py) |
| Музыка концовок | В плохой концовке громкая часть `background.mp4` начинается при повороте тарелки и продолжается поверх текста. Хорошую концовку сопровождает `trailer.mp4`. Громкость регулируется ползунком «Музыка». |

Авторство записей из командной поставки сверить по исходникам. Сторонние клипы используем внутри игры по условиям площадки. [Лицензия Pixabay](https://pixabay.com/service/license-summary/) · [Подготовка файлов](../Tools/RadioBuilder/Audio/prepare_station_effects.py)

Допустимость внешнего авторского вклада и синтезированных реплик для конкурсной сборки уточняет Doki. Запасной вариант — запись силами команды. [Чек-лист источников](SUBMISSION_CHECKLIST.md#ассеты-и-12)

## 1. Подача и контроль звучания

1. Прочитать сценарий.
2. Сделать 15–20 секунд SOS: альпинист, ветер, вставка «Я здесь» предшественника.
3. Сделать 10–15 секунд плохого финала: смена знакомых голосов и начало гула. Так проверим также голос базы.
4. Отдать Doki. Он выбирает подачу, разборчивость и степень обработки. Не нужно семь отдельных тестовых сцен.

Референс по ощущению — огромный источник звука вдали, как тревога от неизвестного существа в Subnautica. Не копировать готовый рёв, мелодии и чужие игровые записи. У нас гора и металл: медленное движение, тяжесть, гул, который трудно локализовать.

## 2. Сюжетные голоса

1. Собрать рабочие передачи, тоны T0, T1, SOS, TX, T2, OFF, BAD и мысли героя. Для GOOD подготовить окружение и короткий стук у окна.
2. Выбрать один хороший дубль каждого текста; не отправлять десятки необозначенных вариантов.
3. Для замены подключённой дорожки передать чистый и обработанный варианты с тем же ID сцены.
4. Сохранить точный дубль героя «Пост принял» и предшественника «Я здесь»: они повторяются специально.

В T1 страх сдержанный, в T2 предшественник на грани паники. Радиопомеха не должна скрывать ответ загадки. Все тексты писем на ЭЛТ остаются текстом — отдельный диктор для них не нужен.

## 3. Набор звуков

Список ниже — группы переиспользуемых звуков, не требование уникальных десятков записей. Начать с одного подходящего звука на действие и одного бесшовного фона; варианты только если остаётся время.

| Что нужно | Где используем |
|---|---|
| Тихий фон комнаты | Паузы, бумага, ожидание действия игрока; без голосов |
| Ветер/снег снаружи | Окно; другой монтаж того же материала — ветер альпинистов |
| Гул работающей аппаратуры | Радио/ПК; отдельный от общего фона, чтобы отключать |
| Обычный радиошум | Между каналами, негодная запись |
| Более тревожная помеха | TX, OFF; отдельный слой под речь |
| Щелчок питания и переключатель | Радио, фильтр; можно один набор |
| Короткие срывы при настройке | Движение ручки, исчезновение несущей |
| Низкая помеха резерва | Рабочее задание 42; фильтр убирает именно её |
| Крышка/вставка/извлечение кассеты | Дека и работа с оригиналами |
| Кнопка транспорта и мотор ленты | PLAY/STOP/перемотка; мотор короткий loop |
| Шорох ленты и короткий обрыв | T1/T2/TX; не заглушает слова |
| Три контрольных тона | T0 и подсказка T1: низкий/средний/высокий |
| IBM: старая мышь, питание, гул | У мыши короткий механический микропереключатель. Щелчок питания ощущается отдельным более тяжёлым реле. Тихий бесшовный гул объединяет ЭЛТ и вентилятор. Звуки письма и ошибки короткие, без современной мелодии уведомлений |
| Бумага и карандаш | Блокнот/журнал, тихо под воспроизведение |
| Ящик, коробка, ткань | Поиск T1/T2; обойтись общими бытовыми звуками |
| Кресло/кровать | Поворот/отдых, короткий переход |
| Стук по стеклу, дверь, шаги | Хороший финал; два удара также пригодятся в T1 |
| Прибытие/отъезд машины | Хороший финал, без новой наружной сцены |
| Поворот тарелки: старт, движение, остановка | Мотор и скрип; движение loop, длину задаст анимация |
| Глубокий гул горы | T2 и плохой финал; нарастание без резкого скачка громкости |

Допустимы подходящие бесплатные звуки с разрешающей лицензией и указанием источника. Не покупать пакеты; «скачал бесплатно» само по себе не подтверждает права. Если можно переиспользовать свой один щелчок — переиспользуй.
Скрипы в T2 и финале должны напоминать одну и ту же тарелку, а не двух разных монстров.

### Промпты ElevenLabs Sound Effects

Каждая строка — отдельная генерация. Длительность в таблице задаётся в настройках. Loop включить только для отмеченного фона и моторов. У коротких эффектов обрезать тишину по краям после выбора варианта. [Sound Effects](https://elevenlabs.io/app/sound-effects) · [Руководство ElevenLabs](https://elevenlabs.io/docs/eleven-creative/playground/sound-effects)

| Файл / действие | Длительность | Промпт |
|---|---|---|
| Фон комнаты | 20 с, Loop | `Quiet interior room tone inside a remote timber radio station at night. Faint warm air and distant building resonance, close, dry and steady. No voices, clocks, music or distinct events. Seamless stereo ambience.` |
| Ветер за окном | 24 с, Loop | `Cold mountain wind heard through a closed double-glazed window. Uneven low gusts and fine snow brushing the outside glass. Muffled indoors, no rattling hardware, voices or music. Seamless.` |
| Ветер SOS | 15 с, Loop | `Exposed snowy mountain wind at night, close to a handheld radio microphone. Soft cloth shielding the mic, scattered fine gusts, enough space for intelligible speech. No words or music.` |
| Гул радиоприёмника | 12 с, Loop | `Quiet powered late-1990s tabletop analogue receiver. Low transformer hum with a trace of cabinet vibration, very steady, close and dry. No hiss, speech, switches or melody.` |
| Радиошум между каналами | 15 с, Loop | `Empty analogue VHF channel, fine broadband hiss with a few soft granular pops. Flat sustained noise matched across the seam, no tuned station, speech, music or pitched whine.` |
| Помеха TX и OFF | 16 с, Loop | `Near-silent unsettling VHF interference bed, unstable granular crackle and soft low electric flutter, narrow-band speaker quality. Leave the midrange clear for dialogue. No identifiable words, rhythm or music.` |
| Срыв несущей при настройке | 0,5 с | `One brief analogue radio tuning transient: a tiny band-limited chirp and a fast spray of hiss as a carrier drops out. Close dry receiver, no words, no mechanical click.` |
| Помеха резерва | 12 с, Loop | `Single low electrical interference bed on a VHF receiver. A steady 120 Hz hum with faint second harmonic and slight wobble. Leave speech frequencies clear. No rhythm or music.` |
| Щелчки ручки радио, вырезать варианты | 5 с | `Close microphone recording of an old analog radio tuning knob being turned by hand. Several distinct tiny mechanical detents, separated by irregular pauses. Vary the pressure, pitch and texture naturally, with subtle plastic rubbing and a little shaft friction. Dry isolated foley.` |
| Кнопка питания радио | 0,5 с | `One old mechanical mains toggle on a heavy radio, firm low clack with a tiny contact snap and short metal spring release. Close dry mono. No electrical arc, voice or music.` |
| Клавиша деки | 0,5 с | `Single mechanical push on a 1990s cassette deck transport key. Firm plastic-to-metal clack with a short internal latch settling. Close, dry, no tape motor, no second action.` |
| Крышка кассеты | 0,7 с | `Close-up cassette compartment door closing, brief hinge movement followed by one small plastic latch click. Compact dry foley, no button press or motor.` |
| Вставка кассеты | 0,9 с | `One cassette slides into a metal tape deck slot, light plastic scraping followed by a soft seated click and a short spring settling. Close dry handling, no playback or lid slam.` |
| Извлечение кассеты | 0,9 с | `One cassette deck eject action, spring lifts the tape with a small mechanical snap and a short plastic slide out. Close and dry, no hand dropping the tape or motor loop.` |
| Мотор ленты PLAY | 10 с, Loop | `Steady quiet cassette capstan turning at normal playback speed, thin motor whirr with barely audible belt flutter. Close dry transport sound with no start, stop, voices or rhythm.` |
| Мотор перемотки | 8 с, Loop | `Steady fast cassette tape spooling, light electric motor and fine flutter around the reel. One stable speed, dry close-up. No button, end click, footsteps or music.` |
| Шорох и обрыв плёнки | 0,9 с | `Brief analogue cassette dropout. Fine dry tape hiss flutters for a fraction of a second, then cuts off cleanly at a tiny mechanical snap. No song or speech.` |
| Контрольный низкий тон, референс | 0,55 с | `One clean 440 Hz sine tone lasting 0.55 seconds with a soft short onset and release. Constant pitch and level, no vibrato, room sound or overtones.` |
| Контрольный средний тон, референс | 0,55 с | `One clean 880 Hz sine tone lasting 0.55 seconds with a soft short onset and release. Constant pitch and level, no vibrato, room sound or overtones.` |
| Контрольный высокий тон, референс | 0,55 с | `One clean 1760 Hz sine tone lasting 0.55 seconds with a soft short onset and release. Constant pitch and level, no vibrato, room sound or overtones.` |
| Клик интерфейса | 0,5 с | `One soft, dry early-2000s desktop interface click: a tiny tactile microswitch snap with a very short, lightly pitched electronic tick. Original sound, no recognizable OS jingle, echo or music.` |
| Питание ЭЛТ | 0,7 с | `One physical power button on a bulky late-1990s CRT computer monitor. Solid plastic click, low metal relay snap immediately after it, close and dry. No startup melody or continuing hum.` |
| Гул ЭЛТ | 12 с, Loop | `Low steady hum from a working old CRT terminal combined with a quiet fan and a faint warm electrical buzz. No sharp whistle, clicks or alerts. Seamless quiet loop.` |
| Почта | 0,5 с | `Single short muted electronic mail alert from a cheap late-1990s built-in computer speaker. Two tightly connected dry pulses, gentle low-mid tone, no melody or modern phone sound.` |
| Ошибка ЭЛТ | 0,5 с | `An old terminal rejects an input: one short rounded low buzzer pulse heard through a small tinny speaker. Dry, understated, no alarm sequence or music.` |
| Бумага | 1,1 с | `One worn notebook page lifted and set down on a wooden desk. Short fibrous paper rustle, soft fingertips and gentle contact. Dry close-up, no tearing or voices.` |
| Карандаш и ластик | 1,3 с | `A short close-up graphite pencil stroke on slightly rough paper followed by one short soft rubber eraser rub. Quiet dry foley with clear separation between the actions.` |
| Выдвижение ящика | 1,3 с | `One shallow old desk drawer pulled open slowly. Dry wood friction along rails followed by a soft stop, with an empty quiet tail. No impacts elsewhere or ambience.` |
| Коробка и ткань | 1,4 с | `A worn cardboard box is handled on a wooden shelf and a small piece of coarse cloth shifts inside. Close and quiet, no tearing, lid slam or voices.` |
| Вставание со стула | 1,1 с | `Subtle weight shift and rise from an old wooden chair, one restrained creak with a small work-jacket cloth rustle, close dry foley. No footsteps or crash.` |
| Кровать | 1,2 с | `A person settles briefly on an old narrow bed. One low mattress spring creak with light dry blanket movement. Quiet and close, no speech, footsteps or wooden crash.` |
| Стук по стеклу | 1,2 с | `Two distinct gentle knocks by gloved knuckles on a cold pane, heard from inside a quiet cabin. Slightly muffled resonant glass, a short gap between knocks, no breaking.` |
| Дверь | 1,6 с | `Heavy wooden cabin door moves on its old hinge and settles into its frame. Muffled close indoor sound, brief hinge creak and soft latch, no aggressive slam.` |
| Сапоги | 2 с | `Two or three measured winter work boot steps on worn cabin floorboards, medium distance, muted weight and slight board creaks. No voices, extra footsteps or echo.` |
| Машина снаружи | 6 с | `An older utility vehicle heard from inside a mountain cabin through a closed window. Brief muffled idle and a slow departure into snowy distance. No horn, music or squealing tyres.` |
| Тарелка, запуск | 1,2 с | `A huge old satellite dish drive engages outside: one heavy relay thunk and a low slow gear motor catches. Distant through snow, strained real metal, no roar or music.` |
| Тарелка, движение | 8 с, Loop | `Slow motor-driven rotation of a heavy weathered satellite dish. Deep sustained gearbox and intermittent restrained metal strain. Steady pace, perspective through a cabin window, seamless movement bed.` |
| Тарелка, остановка | 1,3 с | `A large old satellite dish gear motor winds down, then its heavy mechanical brake seats with a muted metallic clunk. Distant snowy exterior, no creature or musical sting.` |
| Гул горы | 9 с | `Low vast rumble from somewhere beyond a remote snowy radio station. Infrasound-like foundation with faint vibrating metal, slowly thickening and then receding. Unclear distance, no beat, speech or sudden impact.` |

### Реплика героя для ElevenLabs

В Voice Design или в режиссуре дубля использовать голос героя проекта. Текст вставить отдельно в Text to Speech.

**Подача:** `Male Russian voice, a tired radio engineer on a night shift. Intimate close-mic, conversational and slightly breathless. First sentence low and disbelieving, short silent beat, then a quieter frightened question. Clear consonants, no shouting, restrained acting. Dry clean voice, no room tone, radio processing or music.`

**Текст:** «Я даже не включал радио. Чей это голос?»

### Контрольные тоны T0

T0 — учебная кассета. До первого отдыха игрок пробует запись с деки и слышит, что нормальный порядок тонов идёт вверх. На найденной T1 те же сигналы идут вниз вместе с обратной речью. Игрок использует это как подсказку к реверсу цифровой копии.

Команда `python Tools/RadioBuilder/Audio/make_control_tones.py <папка вывода>` создаёт синусоиды 440, 880 и 1760 Гц по 0,55 с с мягкими краями по 30 мс. Это отдельные моно WAV, 48 кГц, PCM 16 бит. В монтаж T0 поставить их сразу после слов «Низкий», «Средний», «Высокий». Голос и паузы доводят всю дорожку до 10–15 секунд. В начало прямой версии T1 добавить готовый `T0_pattern_forward.wav`, затем развернуть весь смонтированный файл. `T1_pattern_reverse.wav` служит образцом того, что слышно до реверса.

Для резерва на 153,500 нужен отдельный голос базы с кодом `42` и отдельный низкий гул. Это третья рабочая проверка после SOS, в которой игроку действительно приходится воспользоваться фильтром. Квитанция подтверждает готовность резерва и открывает второй отдых.

В проекте подключены `SW_ScreenClick`, `SW_ComputerButton` и `SW_ComputerLoop`. Замены передавать отдельными моно WAV. Клик отрабатывает при принятом действии на экране, реле — при ручном переключении питания, гул запускается и останавливается вместе с питанием, в том числе после загрузки слота. Свести их так, чтобы щелчки были слышны у стола и не перекрывали переговоры.

## 4. Музыка — один небольшой атмосферный набор

Сначала закончить голоса и важные SFX. Затем, если успеваем:

1. Сделать спокойную бесшовную фактуру на 45–60 секунд: редкий аналоговый тон, очень тихое электрическое дрожание, без ведущей мелодии.
2. Из той же основы сделать отдельный тревожный слой: низкая пульсация, медленное расхождение тонов, далёкий металлический резонанс.
3. Дать слоям входить и уходить плавно. В обычной игре звучит спокойная петля из присланного `background.mp4`. Под речь фон приглушается, ключевые передачи и страшные сцены получают тишину.
4. В тревожной концовке громкий фрагмент `background.mp4` (`SW_BadFinaleMusic`) начинается с катсцены и продолжает играть после «Пост принял». В благополучном финале `trailer.mp4` (`SW_FinaleMusic`) звучит с появления проверяющего и продолжается поверх текста.

Ритмический бит, вокал, постоянное «нагнетание» и громкий аккорд на каждой находке не нужны. Ощущение — тяжёлое пространство за окном, которое начало прислушиваться.
Песни 90-х и отдельный музыкальный радиоканал в демо не включаем.

## Стуки T1

В прямой T1 слышны два удара по стеклу в 22,02 и 22,33 с. Первый взят из `T1_Window_Knocks 1`, второй из `T1_Window_Knocks 2`. Для обратной версии оба удара развёрнуты вместе с лентой.

## Финальная озвучка и механика

| Материал команды | Где звучит |
| --- | --- |
| `T0_Voice`, `T0_Voice_Low`, `T0_Voice_Medium`, `T0_Voice_High` | Начало T0 и объявления перед контрольными тонами |
| `SOS_Wind`, `SOS_Climber2` | Ветер за голосами и реплика второго альпиниста в конце передачи SOS |
| `T0_Voice_Iamhere`, `T2_IAmHere_Climber0`, `T2_IAmHere_Climber1`, `T2_Tape_Cut` | Ответ из дальнего динамика и обрыв T2 после «Это не я» |
| `Hero_AfterTX` | Мысль героя после диктовки TX |
| `Radio_Power_Click` и два его дубля, `Radio_Carrier_Drop 1` | Ручное включение, отключение, включение ночью и потеря захвата частоты |
| `Deck_Wind_Motor`, `Deck_Wind_Motor 2`, `Eraser_Rub_Loop` | Петли перемотки и шорох ластика при движении по бумаге с зажатой ЛКМ |
| `Box07_Lid`, `Box07_Lining`, `Dish_Motor_Stop` | Открытие коробки, подъём подкладки, остановка тарелки |

`Radio_Carrier_Drop 1 (1)` побайтово совпадает с основным файлом. [Скрипт монтажа](../Tools/RadioBuilder/Audio/prepare_final_audio.py) сохраняет длительности сюжетных записей и готовит тайминг новых субтитров.

```text
Two distinct, uneven knuckle knocks on an old exterior window frame at an isolated mountain radio post. Recorded inside the room from a cassette recorder on the desk, about three metres away. First a soft, low tap; 0.3 seconds later a firmer knock with a short, dry rattle from the loose glass. Let the vibration die quickly into silence. One take around one second. No wind, footsteps, voices, music, reverb tail or extra knocks.
```

## Звук в комнате

- В петле `SW_RoomTone` поверх `Quiet_interior_room__#1` слышны далёкий металлический скрип, мотор и низкий гул. `SW_WindowWind` остаётся отдельным ветром у окна.
- `SW_GameplayMusic` использует спокойный фрагмент `background.mp4`. Ползунок музыки управляет его громкостью. Под обычной речью фон тише, во время SOS и важных сцен уступает место сюжетному звуку.
- После первого короткого скрипа стула сразу слышно укладывание. Шорох карандаша продолжается во время движения по бумаге и останавливается при отпускании ЛКМ или паузе в штрихе.
- Роллеры радио используют шесть отдельных щелчков из `koiroylers-gear-click-351962.mp3`. В T2 новые стуки взяты из `Two_distinct_gentle__#1`. Поворот тарелки в T2 и финале использует присланные `A_huge_old_satellite #2` и `#3`.
- В TX помеха и низкое дрожание нарастают в паузах диктовки. Имена и цифры остаются на прежних позициях. В SOS всплеск ослабевает под «Я здесь», а в T2 реплика звучит через дальний радиодинамик.

### Промпты ElevenLabs для проверяющего

В текущем сценарии проверяющий появляется молча. Описание ниже подходит для создания и прослушивания голоса в Voice Design. Сюжетный текст для него должен утвердить Doki. [Руководство Voice Design](https://elevenlabs.io/docs/eleven-creative/voices/voice-design)

```text
A native Russian-speaking man in his late forties, a field inspection engineer arriving at a remote mountain radio station on a winter night. A grounded low-mid baritone with slight natural rasp and audible fatigue. Calm, practical, quietly reassuring, with an undertone of concern. Conversational delivery, measured pace, precise Russian consonants, small natural breaths. Intimate studio recording, dry clean voice, consistent volume.
```

Для будущего утверждённого текста подойдёт такое актёрское указание.

```text
Speak Russian naturally as a tired field engineer addressing one person nearby. Keep the voice low and steady. Pause briefly between practical instructions. Let relief emerge subtly at the end. Use restrained concern and human warmth, with clear consonants and unhurried breathing.
```

## 5. Форматы финальных файлов

- WAV PCM, 48 kHz, 16-bit для импорта. Сначала проверить один файл в UE 5.0.3 со Славой.

- Отдельные голоса/локальные эффекты — mono, широкий фон/музыкальная фактура — stereo.

- Папки: Voices, Effects, Ambience. Понятные имена латиницей: T1_forward, T1_reverse, SOS, OFF_plea, OFF_threat, BAD_climber, dish_move_loop.

- Внутри цельных T1/T2/SOS можно смонтировать сцену. Мольбу, предупреждение OFF и голоса BAD передавать отдельно. Моменты их запуска зависят от действий игрока.

- Сохранить чистые голоса и обработанные варианты. Сюжетные радиоголоса отдельно от управляемой помехи; не нужно экспортировать каждую реплику в пяти степенях шума.

- При замене мастеров выровнять уровни внутри сцены. В T1 «Там кто-то есть» звучит сначала рядом с диктофоном, затем тем же дублем из радиодинамика, тише и с ограниченной полосой. «Я здесь» остаётся в SOS и T2. Мысль после T2 уже подключена из присланного дубля. После замены записи сверить субтитры по словам.

- Начала/концы чистые, без случайных щелчков и перегруза; фон зацикливается без заметного шва. Loop тарелки без вшитого финального удара.

- Рядом короткий список: файл → где звучит → loop или разовый → источник/лицензия, если сторонний. Тексты уже есть в сценарии, большой новый паспорт не нужен.

Не сводить всю игру в один длинный трек: игрок слушает и ищет в своём темпе. Включение/выключение приборов, фильтр, сон и финал запускаются игрой.

## 6. Приёмка в игре

1. Послушать сцену на обычных наушниках и небольших колонках.
2. Проверить: 27, АБ37, 42 и БОКС 07 можно разобрать; мысли не перекрывают кассеты.
3. Оставаться у ЭЛТ после отправки итога, затем выйти по ПКМ. Мольба должна начаться после выхода. Нажать OFF посередине мольбы и проверить, что радио сразу замолкает.
4. Проверить оба финала: тембры узнаются, «Твой голос… уже здесь» — одна фраза.
5. Исправить громкости и технические дефекты, передать последние замены до конца 28-го.

29 ноября команда завершает проект. Основной пакет нужен 26-го, а не в ночь перед сдачей. Требования 12+ относятся и к звуку: без натуралистических мучений, брани и оглушающего скачка громкости. Настроение делаем паузами, пространством и человеческим голосом.
