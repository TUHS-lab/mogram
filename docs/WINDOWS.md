# Mogram on Windows / Mogram на Windows

[English](#english) · [Русский](#русский)

## English

There is no ready-made Windows build of the latest version in the releases, so you build it once on your own machine. This is the same procedure as for Telegram Desktop, only the repository is Mogram. Full details of the toolchain: [building-win.md](building-win.md).

### What you need

- Windows 10 or 11, x64
- Visual Studio 2026 (or Build Tools) with the C++ workload and the Windows SDK 10.0.26100.0
- [Python 3.10](https://www.python.org/downloads/) and [git](https://git-scm.com/download/win), both in `PATH`
- about 60 GB of free disk space
- your own Telegram API credentials (`api_id` and `api_hash`), get them at <https://core.telegram.org/api/obtaining_api_id>. Do not publish them and do not commit them.

### Build

1. Create an empty folder, for example `D:\TBuild`, with the folders `ThirdParty` and `Libraries` inside.
2. Open the terminal prepared by Visual Studio for x64 (see [building-win.md](building-win.md), section "Choose architecture and initialize terminal").
3. Run:

```bat
cd /d D:\TBuild
git clone --recursive https://github.com/TUHS-lab/mogram.git
mogram\Telegram\build\prepare\win.bat
cd mogram\Telegram
configure.bat x64 -D TDESKTOP_API_ID=YOUR_API_ID -D TDESKTOP_API_HASH=YOUR_API_HASH
```

4. Open `D:\TBuild\mogram\out\Telegram.slnx` (or `Telegram.sln`) in Visual Studio, choose the `Release` configuration and build the `Telegram` project.

The first build takes a few hours, because the libraries (Qt, ffmpeg and others) are built once. Later builds are much faster.

### Run

Run `D:\TBuild\mogram\out\Release\Mogram.exe`. Your own build is not signed, so Windows may warn you on first launch: choose "More info", then "Run anyway".

To close it properly use `Mogram.exe -quit` and wait for it to exit, otherwise settings can be lost.

## Русский

Готовой сборки последней версии для Windows в релизах нет, поэтому её собирают один раз у себя. Порядок такой же, как у Telegram Desktop, только репозиторий Mogram. Подробности про инструменты: [building-win.md](building-win.md).

### Что нужно

- Windows 10 или 11, x64
- Visual Studio 2026 (или Build Tools) с набором для C++ и Windows SDK 10.0.26100.0
- [Python 3.10](https://www.python.org/downloads/) и [git](https://git-scm.com/download/win), оба в `PATH`
- около 60 ГБ свободного места
- свои ключи Telegram API (`api_id` и `api_hash`), получить их можно на <https://core.telegram.org/api/obtaining_api_id>. Не публикуйте их и не коммитьте.

### Сборка

1. Создайте пустую папку, например `D:\TBuild`, а в ней папки `ThirdParty` и `Libraries`.
2. Откройте терминал, подготовленный Visual Studio для x64 (см. [building-win.md](building-win.md), раздел "Choose architecture and initialize terminal").
3. Выполните:

```bat
cd /d D:\TBuild
git clone --recursive https://github.com/TUHS-lab/mogram.git
mogram\Telegram\build\prepare\win.bat
cd mogram\Telegram
configure.bat x64 -D TDESKTOP_API_ID=ВАШ_API_ID -D TDESKTOP_API_HASH=ВАШ_API_HASH
```

4. Откройте `D:\TBuild\mogram\out\Telegram.slnx` (или `Telegram.sln`) в Visual Studio, выберите конфигурацию `Release` и соберите проект `Telegram`.

Первая сборка занимает несколько часов: библиотеки (Qt, ffmpeg и другие) собираются один раз. Следующие сборки намного быстрее.

### Запуск

Запустите `D:\TBuild\mogram\out\Release\Mogram.exe`. Своя сборка не подписана, поэтому Windows может предупредить при первом запуске: нажмите «Подробнее», затем «Выполнить в любом случае».

Закрывать клиент лучше командой `Mogram.exe -quit` и дождаться выхода, иначе настройки могут потеряться.
