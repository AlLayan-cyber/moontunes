# MoonTune — контекст для Claude Code

Этот файл — передача дел из прошлого аккаунта Claude. Весь прошлый диалог сведён сюда, а полные
записи разговоров лежат в архиве передачи (папка `dialog/` рядом с репозиторием, если пользователь её даст).
Читай этот файл целиком перед работой.

## Репозиторий
Текущий репозиторий: **AlLayan-cyber/moontunes** (приватный; лимит минут GitHub Actions — macOS считается ×10).
Старый `alenlayangroup-lgtm/Moontunenew1` больше не используется (нет записи).

## Перенос в новый аккаунт (справка)
- Репозиторий создан заново из архива (без старой истории git). Если ещё не на GitHub: `git init`,
  первый коммит, создать **публичный** репозиторий (сборки на GitHub для публичных бесплатны без лимита)
  и запушить в `main`. Проверить, что папка `.github/workflows/build.yml` на месте — без неё сборки нет.
- Заменить старый адрес `alenlayangroup-lgtm/Moontunenew1` (если встречается) на новый.
- Первый push в `main` запустит сборку и создаст релиз `latest` с установщиками. Секреты не нужны:
  release-джоб использует встроенный `GITHUB_TOKEN` (`permissions: contents: write`).
- Если репозиторий приватный: в Settings → Actions → General → Workflow permissions поставить
  «Read and write», иначе релиз не создастся.

## Как работаем дальше
Рабочая ветка — `main` (выпущена 0.3.6). Новые правки до «собирай» держи в отдельной ветке `wip/...`
и пушь с `[skip ci]`; по «собирай» — влить в `main`, поднять `VERSION` в CMakeLists.txt, push в `main`
→ CI соберёт и выложит установщики в Releases `latest`.

## Пользователь и правила работы
- Владелец бренда **Moon Music Label** (https://www.moonmusiclabel.com). Отвечай **по-русски**.
- **Не собирать и не пушить**, пока пользователь не скажет «собирай». Push в `main` запускает CI-сборку и обновляет релиз.
- Когда просят — **сначала показать пункты** (план), потом делать.
- Пользователь устал от ручных шагов: всё, что можешь проверить сам на этом Маке (файлы, auval, логи), делай сам.
- Главное — **качество и естественность звука**. Никогда не имитировать функциональность.
- Любит слушать результат: для звуковых правок делай короткий WAV-пример (до/после) на реальном голосе
  (developer check `Tests/RealFileCheck.cpp`, переменные `MOONTUNE_REAL_WAV/EDITS/OUT`, `MOONTUNE_HOLD_OUT`, `MOONTUNE_REAL_DRAW`).
  Реальный сухой вокал пользователя для проверок — в архиве передачи: `test-material/MoonTune_1_original_dry.wav`.
- Работает в Logic Pro (Mac) и Fender Studio Pro (Studio One); голос обычно моно.

## Продукт
MoonTune — редактор вокала в духе Melodyne. VST3 (Windows, macOS), AU (macOS), **ARA 2**.
C++20, JUCE 8.0.10, CMake, ARA SDK 2.2.0 (FetchContent). Версия сейчас **0.3.6**.
Коды AU: тип `aufx`, subtype `MnTn`, manufacturer `MnML`. Bundle id `com.moonmusiclabel.moontune`.

## Сборка и релизы
- Репозиторий: новый (см. «Перенос»). CI: `.github/workflows/build.yml`
  (windows: MSVC + Inno Setup + pluginval; macos: universal, ad-hoc подпись, .pkg внутри .dmg, auval + pluginval;
  ara-check: Celemony ARATestHost на Linux; release: тег `latest` с `MoonTune-macOS.dmg`,
  `MoonTune-macOS-plugins.zip`, `MoonTune-Windows-Setup.exe`).
- Локально на Маке: `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build`
  (тесты: `build/MoonTuneTests_artefacts/Release/MoonTuneTests`; фильтр — переменная `MOONTUNE_TEST_FILTER`).
  Тесты производительности имеют лимиты времени и падают в Debug-сборке — это нормально.
- Коммит только документации: добавляй `[skip ci]`, чтобы не пересобирать релиз.

## Архитектура (кратко)
- `Source/Analysis` — F0, ноты, вдохи/согласные (NoiseRegion: breath/sibilant/plosive, hfRatio).
- `Source/DSP/VocalRenderer` — движки: **Harmony Clean** (фазово-синхронный гармонический ресинтез + остаток через PSOLA),
  **True Voice** (фазово-синхронный PSOLA), **Hybrid**. Кэш модели голоса и кусков регионов; защита атак (б/п/д).
- `Source/DSP/Resampler.h` — SincResampler (Kaiser, 48 нулей), без задержки.
- `Source/DSP/RenderManager` — фоновый рендер; стерео сохраняется: `out_ch = base_ch + (rendered − originalMono)`.
- `Source/PluginProcessor` — параметры, прослушивание (audition/preview), **ARA**: `pollAra()` по таймеру 5 Гц
  собирает регионы хоста, `AraImportJob` читает аудио в фоне на временную шкалу песни, управление транспортом хоста
  (`requestHostLocate/Play/Stop`).
- `Source/ARA/MoonTuneARA.*` — DocumentController и фабрика ARA.
- `Source/UI/NoteGridView` — сетка нот, инструменты EDIT/SPLIT/GAIN, BREATH, волна, линейка/локатор.

## Диагностика ARA (0.3.4)
Плагин пишет лог `MoonTune-ARA.log` (macOS `~/Library/Logs/MoonTune/`, Windows `%APPDATA%\MoonTune\`):
запрос ARA-фабрики хостом, создание document controller и ролей, тип обёртки и хост, привязку экземпляра,
число регионов по ролям, доступ к аудио. Та же строка показывается в пустом окне нот. Код: `Source/ARA/AraLog.h`.
В 0.3.4 MoonTune также заявляет хосту анализ нот (`ARA_ANALYSIS_TYPES kARAContentTypeNotes`, сами ноты
как ARA-контент пока не отдаются) — гипотеза: Fender Studio Pro показывает в «Edit with» только такие
ARA-редакторы (в его Plugins-en.settings MoonTune записан так же, как Auto-Tune: EventEditor=1 + ARAModule,
но в меню «Edit with» его нет). Лог показывает и запросы контента от хоста.
Следующий шаг: собрать 0.3.4, пользователь запускает в Logic и Fender Studio Pro (там нет пункта
«Edit with MoonTune», работает только как инсерт) и присылает лог + фото окна; по логу чинить ARA.

## Что вошло в 0.3.5
- Анализатор: «ш»/«с» больше не считаются дыханием (доля энергии выше 1.5 кГц + громкость), analyzerVersion 4.
- Клик по пустому месту в любом режиме (ножницы, gain, карандаш, breath) возвращает EDIT.
- Референс (меню REF): ноты MoonTune с другой дорожки видны голубыми контурами за своими нотами,
  только для чтения (`Source/Model/ReferenceRegistry.h`, общий список экземпляров в процессе хоста).

## Что вошло в 0.3.6 (сверка с Melodyne по голосу, EXP-002)
- Материал: два дубля пользователя (девушка, Гагик) сырые + обработанные в Melodyne; MoonTune рендерит ту же
  кривую высоты (`MOONTUNE_REAL_TARGET`), сравнение по голосу без MIDI: огибающая (тембр), HNR, «воздух», полосы.
- True Voice: дробные метки периодов в PSOLA — ушла шероховатость (межгармонический шум был 16–34 дБ, стал 63–71).
- Harmony Clean: шумовой остаток через PSOLA нормируется по мощности (sqrt Σw²), поправка амплитуды гармоник
  при интерполяции, выравнивание громкости в 4 полосах (2/6/11 кГц) по оригиналу — верх и дыхание как у певца.
- Hybrid: в PSOLA идёт гармоника + половина остатка (шум не считается дважды).
- «Хруст пррр»: подложка PSOLA и вклейка атак следуют фазовому сдвигу после сдвинутой ноты (не было гребёнки).
- Анализатор (analyzerVersion 5): тихий гул в паузах (50–75 Гц) больше не ноты — тональный кусок на октаву ниже
  диапазона певца и на 12+ дБ тише его медианы считается фоном (как у Melodyne/Auto-Tune).
- Итог (тембр / ΔHNR, девушка): Melodyne 0.99/+0.01, Clean 0.98/+0.44, True Voice 1.09/−0.03, Hybrid 1.13/+0.33.
  В слепом тесте пользователь назвал Hybrid (Гагик) «естественнее» и принял его за Melodyne.
- Идеи дальше: на спадах в конце ноты сдвигать меньше (Melodyne оставляет ~20 % ухода); слабый призвук
  True Voice (−48 дБ) на почти несдвинутых высоких нотах.
- Инструменты: `Tests/Experiments/` (EXP-001, опция MOONTUNE_BUILD_EXPERIMENTS), RealFileCheck: `MOONTUNE_REAL_DUMP`,
  `MOONTUNE_REAL_TARGET`.

## Fender «Edit with» (не решено)
Лог 0.3.4 на Windows: ARA в Fender работает полностью через инсерт (все роли, регион, доступ к аудио,
хост спрашивает ноты). В «Edit with» MoonTune всё равно нет, хотя в Plugins-en.settings записан как
Auto-Tune (EventEditor=1 + ARAModule). Предложено пробовать Event FX → MoonTune; вопрос про Vovious
(другой JUCE ARA-плагин) пользователь отклонил.

## Открытая проблема (главная задача сейчас)
**Logic Pro: ARA не читает вокал.** Плагин виден в Менеджере плагинов как `MoonTune` (effect) и `MoonTune (ARA)`,
оба «successfully validated», галочки Use стоят. Окно `MoonTune (ARA)` открывается в первом слоте Audio FX
моно-аудиодорожки с вокалом (новый проект, одна дорожка), но показывает подсказку «No vocal yet / Press REC» —
то есть `araActive == false`, нот нет.

- В **0.3.1** причина предполагалась такая: код брал регионы только у `getPlaybackRenderer()`, а Logic может
  привязать экземпляр только с ролями редактора (форум JUCE: стерео-файл на моно-дорожке → нет playback renderer).
- В **0.3.2** (уже в релизе) `pollAra()` использует `isBoundToARA()` и берёт регионы у playback renderer →
  editor renderer (регионы и region sequences) → документа (если одна дорожка). **Результат в Logic ещё не проверен.**

Что проверить на этом Маке:
1. Какая версия установлена и нет ли дублей:
   `ls -la ~/Library/Audio/Plug-Ins/Components /Library/Audio/Plug-Ins/Components ~/Library/Audio/Plug-Ins/VST3 /Library/Audio/Plug-Ins/VST3 | grep -i moon`
   и `defaults read <путь>/MoonTune.component/Contents/Info.plist CFBundleShortVersionString`.
2. `auval -v aufx MnTn MnML` — проходит ли.
3. Если всё ещё нет нот: добавить временную диагностику (лог в `~/Library/Logs/MoonTune.log`: bound/роли,
   число регионов у каждой роли, isSampleAccessEnabled у источников), собрать локально, проверить в Logic.
   Возможные причины: Logic не включает sample access; регионы приходят позже; формат канала (стерео-файл на моно-дорожке).

## Другие пункты из 0.3.2 (проверить у пользователя)
- Tab / Shift+Tab и Alt+→ / Alt+← — переход к следующей/предыдущей ноте с переносом курсора.
- Клик по линейке в плагине должен двигать курсор Logic (работает только при подключённом ARA).
- След надписей на экране после закрытия окна: редактор сделан непрозрачным и прячется при закрытии.

## Что вошло в 0.3.3 (проверить у пользователя)
- Удержание ноты как в Melodyne: атака один раз, потом застывший гармонический звук (`Source/DSP/HeldTone.h`).
- Карандаш (PENCIL, клавиша P, правый клик по пустому месту → меню инструментов): рисование кривой высоты
  поверх нот, как графический режим Auto-Tune. Хранится в `Note::drawnCents` (шаг 5 мс, центы от центра ноты,
  NaN = не нарисовано), Ctrl/Cmd+протяжка стирает. Точность на тесте — 1.8 цента.
- Анализатор: исправлено запаздывание высоты тона на ~6 мс (`PitchDetector`, выравнивание по времени),
  analyzerVersion = 3. mergeNotes теперь решает по середине объекта и для старых, и для новых нот.

## Скорость (Release, 2 облачных ядра, 3 минуты вокала)
Анализ 2.7 с; правка одной ноты → звук 0.08 с; весь трек со всеми правками 5.1 с (повторно 2.5 с).
Оптимизация сейчас не нужна (пользователь согласился).

## История решений (кратко)
- Движки выбраны по прослушиванию пользователем: Harmony Clean («самый чистый»), True Voice, Hybrid.
- Ресемплинг Lagrange менял голос → заменён на Sinc. Стерео больше не сводится в моно.
- Space в плагине больше не прыгает курсором DAW на 1 такт; б/п/д не смягчаются (защита атак).
- Удержание ноты: пользователь хотел ровный «лааа» как в Melodyne, не луп — сделано и одобрено («звучит как надо»).

## Планы на потом (из разговоров)
- Отдельный плагин для подгонки даблов (как Revoice), ARA, Mac и Windows.
