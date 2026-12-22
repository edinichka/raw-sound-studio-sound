[English](README.md) | **Українська**

# RSR

Зведення в Studio One, як на консолі.

![RSR Hub: шість канальних смуг і два шинні компресори в одному вікні консолі](docs/images/rsr-hub.png)

**Встановлення:** завантажте `RSR-Setup-0.1.2.exe` зі сторінки [Releases](../../releases) і запустіть (Windows 10/11 x64).
Інсталятор не має цифрового підпису, тому Windows SmartScreen може показати попередження.

## Складові
- RSR Hub (`hub/`): вікно консолі; керує всіма відкритими плагінами RSR, транспортом через Mackie Control і працює з MIDI-контролером
- RSR Strip (`plugins/OwnStrip/`): канальна смуга, VST3
- RSR Bus (`plugins/OwnBus/`): шинний компресор, VST3

| RSR Strip | RSR Bus |
|---|---|
| ![RSR Strip: компресор, гейт, фільтри, чотирисмуговий еквалайзер та індикатори](docs/images/rsr-strip.png) | ![RSR Bus: індикатор компресії, ручки компресора та каскад TUBE](docs/images/rsr-bus.png) |

Спільний код лежить у `shared/`, обробка звуку — у `dsp/`.

Внутрішні назви (цілі CMake, папки, простір імен `our360`, папка налаштувань) навмисно зберігають стару назву проєкту:
від деяких із них залежать збережені проєкти Studio One і налаштування хаба.

## Підключення до Studio One (loopMIDI)
Кнопки транспорту, індикатор часу та кнопки BANK, ORDER і LINK у хабі працюють через Mackie Control по віртуальних MIDI-портах.
У Windows для них потрібна окрема програма: [loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html) Тобіаса Еріксена (Tobias Erichsen).
Назви треків, кольори, фейдери й панораму передають самі плагіни RSR, і для цього loopMIDI не потрібна.

1. Встановіть loopMIDI і створіть порти точно з такими назвами (хаб шукає їх за назвою; вони зберігають стару назву проєкту):

   | Пристрій у Studio One | Receive From | Send To |
   |---|---|---|
   | Mackie Control | `Our360 to S1` | `Our360 from S1` |
   | Control Extender 1 (необов'язково) | `Our360 X1 to S1` | `Our360 X1 from S1` |
   | Control Extender 2 (необов'язково) | `Our360 X2 to S1` | `Our360 X2 from S1` |
   | Control Extender 3 (необов'язково) | `Our360 X3 to S1` | `Our360 X3 from S1` |

   Для транспорту й часу досить першого рядка. Кожен екстендер додає ще 8 каналів Mackie.
2. У Studio One відкрийте Options > External Devices > Add, виберіть Mackie > Control (і Control Extender для кожної додаткової пари)
   та призначте порти, як у таблиці.
3. Запустіть RSR Hub і перевірте поля портів: MCU IN = `Our360 from S1`, MCU OUT = `Our360 to S1`, а не порт `X1`.
   Хаб запам'ятовує вибір. Для портів екстендерів полів немає: хаб відкриває їх за назвою.

loopMIDI має працювати ще до запуску Studio One і хаба; увімкніть у ній автозапуск.
Хаб читає список портів під час запуску, тому після додавання портів перезапустіть його.

## Збірка
Windows 10/11 x64, MSVC Build Tools 18 (toolset 14.51) з CMake і Ninja. JUCE підключено як підмодуль.

```
git clone --recursive https://github.com/edinichka/raw-sound-studio-sound.git
cd raw-sound-studio-sound
build_all.bat
```

Перед збіркою закрийте Studio One і хаб. Щоб зібрати щось одне:

```
plugins\OwnStrip\build_ownstrip.bat
plugins\OwnBus\build_ownbus.bat
hub\build_hub.bat
```

## Інсталятор
Потрібен [Inno Setup 6](https://jrsoftware.org/isdl.php). Після `build_all.bat`:

```
build_installer.bat
```

Результат: `installer\Output\RSR-Setup-<version>.exe`. Версію задано в `CMakeLists.txt` (`project(... VERSION ...)`).

Інсталятор запитує дві папки: для хаба (типово `C:\Program Files\RSR`) і для плагінів (типово
`C:\Program Files\Common Files\VST3\RSR`). Тихе встановлення: `/SILENT /DIR="..." /VSTDIR="..."`.

## Автори
Навайбкоджено: [edinichka](https://github.com/edinichka) разом із Claude (Anthropic), співавтором коду.

## Ліцензія
[AGPL-3.0](LICENSE). Copyright (C) 2026 edinichka.
RSR використовує фреймворк [JUCE](https://juce.com) на умовах AGPLv3.
