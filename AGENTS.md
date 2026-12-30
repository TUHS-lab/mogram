# Mogram

Десктопный клиент Telegram: форк tdesktop (C++/Qt) с системой Python-плагинов. Лицензия GPL-3 с условием атрибуции из `MOGRAM_NOTICE.md`. Наш код лежит в `Telegram/SourceFiles/mogram/`, правки в коде tdesktop держать минимальными и помечать комментарием `// Mogram:`.

Внешний вид и сборка экранов: [`design.md`](design.md). Его читать до любой визуальной правки.

# Project build

- macOS: `.agents/skills/mogram-build/SKILL.md` (только Release, установка в /Applications).
- Linux: существующая Release-сборка через ninja в отдельной папке сборки, пересобирать только изменённые цели. Готовый AppImage для проверки текущих правок не годится.
- Поменял заголовок с классом или структурой: пересобрать все файлы, которые его подключают (`ninja -t deps`), иначе размер класса разойдётся и клиент падает.
- Правка style-констант (`*.style`) пересобирает почти всё: все такие правки делать одним заходом.
- `Telegram/lib_ui` это сабмодуль на форк `TUHS-lab/lib_ui`: правки коммитить в форк, пушить и поднимать указатель сабмодуля здесь. `patches/lib_ui.patch` в релизе больше не накладывается.
- Новый `.cpp`/`.h` добавлять в `Telegram/CMakeLists.txt`.

# Запуск и проверка

- Закрывать клиент штатно (`Telegram -quit`) и ждать выхода. `pkill` теряет настройки.
- Отладочные команды включаются переменной `MOGRAM_DEBUG_CMD=1`, команда пишется в файл `mogram_cmd` в `$XDG_RUNTIME_DIR` (`settings`, `close`, `customize`, `pluginsbox`, `sclogin`, `click:x,y` и др., полный список в `settings/mogram_settings_box.cpp`). Клики попадают в живой клиент: по одному, после каждого скриншот.
- Тестовые сообщения только в тестовой группе mogChat. В чужих чатах и чатах владельца ничего не писать и не удалять.
- Интерфейс пользователь проверяет вручную. Агент не запускает визуальные проверки, не меняет масштаб и не делает скриншоты без отдельного запроса пользователя.

# Код

- Любой пиксель через `style::ConvertScale(n)`.
- Строки интерфейса через `Mogram::Lang::Tr("...")` и английский перевод в `mogram/lang/mogram_lang_table.inc`.
- Значки только из пака iOSTelegram, логотипы сервисов настоящие (см. `design.md`). Свои не рисовать.
- Личные абсолютные пути (`/home/...`, `/Users/...`) в код не писать.
- Длинных тире нет ни в коде, ни в комментариях, ни в коммитах, ни в текстах.
- Бот и бэкенд клиента живут отдельно; новая серверная функция клиента = новая ветка inline-запроса бота, клиент ходит через `messages.getInlineBotResults`.

# Безопасность и данные

- Ключи, `api_hash`, токены и содержимое сессий не копировать в код, коммиты и логи. Токены пользователя (например, SoundCloud) хранятся только локально и не печатаются.
- Файлы сессий не открывать параллельно с запущенным клиентом и не использовать с другого IP (AUTH_KEY_DUPLICATED, FLOOD_WAIT). Вход в аккаунты (номер, код, пароль) делает только человек.
- Сеть, порты, прокси и системные настройки не трогать.

<<<<<<< HEAD
# Ветки и пуш

- Рабочая ветка `mogram`, remote `origin` = github.com/TUHS-lab/mogram.
- После каждого коммита сразу `git push origin mogram:mogram`. Без `--force`.
- Перед работой `git fetch` и фаст-форвард: второй разработчик пушит в ту же ветку.

# Commits

Commit messages follow the repo history: `Область: что сделано` (e.g. `Музыка: панель очереди`, `CI Windows: сборка`), no trailing period, subject ≤ ~72 chars, plus a short body explaining *why* when the change isn't obvious. Hooks live in `.githooks/` (enabled with `git config core.hooksPath .githooks`); `commit-msg` prints bilingual (ru/en) hints and never blocks.
=======
Build Telegram in Debug with `python3 .agents/shared/scripts/build.py`.
Allow up to 20 minutes for the build reservation. Run
`python3 .agents/skills/process-inbox/scripts/workspace.py build-wait`
immediately before any direct configure, build or compile.
>>>>>>> c4c94fb41222954423f140ef9cc6828bab029cba

# Commit cadence (for agents)

<<<<<<< HEAD
Commit each individual change per iteration: one logical change per commit, one file at a time when the changes are independent, instead of batching everything into one big commit at the end. After finishing an edit to a file (or a coherent slice of it), stage just that change (`git add <path>`, `git add -p` for partial hunks) and commit it immediately. Never stage unrelated work that is already in the tree (`git add -A` / `git commit -a`). Follow the message format above for every commit.

Русский: каждая отдельная правка-итерация коммитится сразу, один логический шаг на коммит, при независимых правках по файлу; не сваливать всё в один коммит в конце и не захватывать чужое из рабочего дерева.
=======
**Test changes with Debug builds.** Build Release only to measure
performance, and only without link-time optimization: `out/CMakeCache.txt`
must read `DESKTOP_APP_ENABLE_LTO:BOOL=OFF` before the build, and nothing may
configure it ON. Run `cmake --build out --config Release --target Telegram`
after `build-wait`. The app lands in `out/Release`. For `-testagent`, follow
"Release builds with the harness" in `Telegram/SourceFiles/test/docs/launch.md`.
On macOS reconfigure with
`env -u QT cmake -S . -B out -DTDESKTOP_RELEASE_TEST_HARNESS=ON`, and switch
it back OFF the same way when the measurement is done. A Release build never
replaces the Debug build that proves a change compiles.

**On macOS, never run an Xcode clean against `out/`**: not `--target clean`,
not `--clean-first` with any target, not `xcodebuild ... clean` and not a
Clean in the Xcode app. Xcode's products folder for `Telegram` is
`out/Debug`, which also holds the portable account folders, and a clean can
delete it whole; ending `** CLEAN FAILED **` (exit 65) does not prove that it
survived. Never mark `out/Debug` deletable with
`xattr -w com.apple.xcode.CreatedByBuildSystem true`, as Xcode's refusal
suggests, and never move, rename or remove any `out/Debug` entry to make a
clean succeed. To force a full recompile, follow "## Procedure" in
`.agents/shared/macos-full-recompile.md` exactly as written, its precondition
and its checks before and after the rebuild included.

If a macOS Debug launch dies twice right after the log line
`Lang Info: Loaded cached, keys: ...`, with a `SIGABRT` under
`Lang::Instance::applyValue()` in the `.ips` report, stale objects are the
cause: do not change the implementation, test overlay or portable account,
and follow "## Stale language-pack objects" in
`.agents/shared/macos-full-recompile.md`.

### Build output locks

For builds owned by the autonomous `continue` / `perform-task` workflow, read
and follow `.agents/shared/build-lock-recovery.md`. PDB, EXE, OBJ and other
build-output lock errors are recoverable: stop only the exact checkout
executable or verified build-tree holders, delete only exact named artifacts
inside that checkout's build tree, and retry within the bounded recovery
budget. Never stop an installed Telegram client, another checkout, an IDE or
an unknown process.

Outside that workflow, an exact checkout executable may be running because
the user is testing it. Do not terminate it or delete locked build outputs
without explicit permission. Report the exact locked path and ask the user to
close that checkout's Telegram or debugger before rebuilding.

### WSL checkout opened from Windows

A checkout opened through a `\\wsl.localhost\{distro}\home\{user}\...` UNC
path (Codex Desktop) is a WSL/Linux checkout, not a native Windows one.
Before working in it, or starting its build from Windows, read
`.agents/shared/wsl-checkout.md`: commands and Git go through `wsl.exe`, text
files stay LF-only, native Windows `cmake --build out` never runs against its
Linux/Docker tree, and the wait and the build run in a login shell.

## Dependency backports

For an explicitly requested dependency update or backport, follow
`.agents/shared/dependency-backports.md`. Use the dependency repositories'
`master` branches directly: no `codex/*` or other topic branches in
`Libraries/patches`, `Libraries/tg_owt` or `Libraries/tg_angle`. Do not
rebuild dependencies unless the user explicitly requests it.

## Remote CI Build Validation (private-ci)

Fast Debug build checks on Depot.dev (`.github/workflows/private-ci.yml`) run
on `private-ci/<slug>` branches. Strictly on demand: never push or babysit CI
unless the user explicitly asks. Track with `gh run watch`, inspect with
`gh run view --log-failed`. Amend your commit on your own build error; make a
separate commit if upstream broke it. Delete the remote branch when green.

## Debug-Only Code

Production translation units stay free of debug machinery. The permanent test
harness lives in `Telegram/SourceFiles/test/`, the disposable `-testagent`
overlay owns per-task instrumentation, and production code carries at most a
thin single-call seam (a `Test::Fire()`-style waitpoint or a live-object
publication at a construction seam).

- Do not add `#ifdef _DEBUG` blocks, debug-only types, debug state, mutexes,
  counters or observation structs to production headers or sources. A
  behavior that cannot be observed without them is a harness gap: extend the
  `test/` helpers or the overlay instead.
- Never commit debugging machinery interleaved with working code in one
  translation unit: a permanent helper belongs under `test/`, a temporary one
  in the overlay, never retained.
- The few `#ifdef _DEBUG` hooks deliberately kept in production files are
  exceptions; each new one needs a solid, stated reason, and "the test needed
  it" is not one.

## Harness documentation

Keep `Telegram/SourceFiles/test/README.md` a short mandatory guide, under
8 KiB, and follow `Telegram/SourceFiles/test/docs/adding-helpers.md` when
adding or changing a harness helper: it says where the index row, the
on-demand reference and the header contract go. Overlay work reads that
guide, the references the task selects and their headers; never require
reading every helper page.

## Text File Format

Preserve existing line endings. Default to CRLF on native Windows
and LF on WSL/Linux. Use UTF-8 without BOM.

## Commits

- Subject: one concise plain-language line summarizing the change, about
  50-60 characters, in the style of recent `git log` subjects. It is usually
  the entire message. For work not owned by an AI task, add a body of a line
  or two only when the subject cannot carry what was done (not the technical
  how).
- A commit owned by an `ai-tdesktop` task has exactly three lines: the
  subject, a blank line and `Task: <task-id>`. No body, rationale or
  implementation notes: put a short durable note under `tasks/<task-id>.md`
  only when useful, and never copy commit hashes into that note or any AI
  task artifact, since the task id is the cross-repository link.
- Never add a `Co-Authored-By:` line or any tool or assistant attribution
  trailer, nor `Autotask:`, attempt or other internal run markers.
- Decide the `[ai] ` prefix per commit. Use it only when every retained
  change in the commit, and the commit's purpose, are exclusively about the
  AI workflow: the agent harness, skills, prompts, custom commands, agent
  documentation or AI testing infrastructure. Typical qualifying paths are
  `Telegram/SourceFiles/test/`, `.agents/`, `.claude/`, `.grok/`,
  `AGENTS.md`, `CLAUDE.md` and `GROK.md`, but paths alone do not decide it:
  product-specific test seams, app code and build-system integration do not
  qualify merely because agents use them for verification. Split mixed
  workflow and product work into separate commits when practical; otherwise
  the mixed commit takes no prefix. The disposable test overlay and external
  AI task artifacts do not count. No other commit may contain `[ai]`
  anywhere.
- The prefix marks scope, never authorship: an AI-authored product fix takes
  a plain subject, and a workflow-only commit takes the prefix whoever wrote
  it.
- Never create backup branches or tags before a rebase, reorder, squash or
  other history rewrite: the branch reflog keeps the old tip, so report its
  sha as the undo path.

## Local Storage Serialization

App-level `Core::Settings` and session-level `Main::SessionSettings` are
serialized sequentially through `QDataStream`:

- Always append new fields at the **end** of the stream. A field inserted in
  the middle breaks reading data saved by older versions: its read consumes
  bytes that belong to the fields after it.
- Guard the read of each new field with `!stream.atEnd()` and give it a
  meaningful default.
- For simple flags and values prefer the generic KV prefs facility
  (`writePref<Type>` / `readPref<Type>`), which has no ordering problem.

# Development Guidelines

## Keep it simple

**DON'T OVERENGINEER.**
- Do the simplest thing that fully does what was asked, as good and fast as
  possible on the normal path.
- Add no abstraction, option, generality, defensive check or guarantee that
  nothing requires, and reuse what the codebase already has.
- Keep rare cases correct in principle with the simplest handling that heals
  by the next use, retry or restart.
- Go further only to prevent a crash, a logout, irreversible data loss, a
  security failure, wrong data presented as right, or a state that never
  recovers.
- Match the closest shipped feature.

The owner's rule, with examples and how each role applies it, is in
`.agents/shared/keep-it-simple.md`.

## Area maps

`Telegram/SourceFiles/AGENTS.md` is the source atlas: every area of the tree
with its paths and responsibility. A directory may also have its own
`AGENTS.md`: the map of that area's modules, placement rules, invariants and
things to leave alone. Before adding code, read the atlas entry of the area
you touch and the nearest map, and put new code where they say. A change that
needs a different shape amends the map in the same task. How the atlas and
maps are written and how changes are checked against them is in
`.agents/skills/code-health/SKILL.md`.

## Coding Style

Mechanical style and formatting rules (the empty line before a class's
closing brace, operators leading continuation lines, if-with-initializer and
others) are in `REVIEW.md`.

**Comments.** Add no comments. A one-line comment carrying a reason, such as
`_limit = kDefaultLimit; // the server rejects anything larger`, is
acceptable, at most two such lines per commit; anything longer only to carry
a reference URL. `Telegram/SourceFiles/test/` is exempt.

Do not remove existing comments to satisfy this rule: keep them unless your
change makes them incorrect or truly obsolete, and move a useful comment with
its code. Inline comments that label positional arguments of generated or
schema-driven APIs (TL/MTP constructors) are useful, because the field names
are not visible in the call.

**Never cite line numbers** in comments, `README.md` files or other
checked-in text, for submodule, Qt and other third-party sources too: they
drift with every edit. Name the function, member, constant or type, and its
file when that helps: `Runner::finish()` in `test_runner.cpp`, not
`test_runner.cpp:NNN`. Quoted log or crash text stays verbatim.

**Prefer `auto`** (or `const auto`, `const auto &`) to explicit types:
`auto title = tr::lng_settings_title(tr::now);`, not `QString title = ...`.

CMake LINUX covers all non-Windows, non-Apple platforms.
Use if (WIN32) / elseif (APPLE) / else() for platform splits.

Before writing GLib, GObject, GIO or D-Bus code, read
`.agents/shared/glib-dbus.md`.

## API Usage

The schemes are [TL](https://core.telegram.org/mtproto/TL) files in
`Telegram/SourceFiles/mtproto/scheme/`: `mtproto.tl` (the MTProto protocol)
and `api.tl` (the Telegram API). Always take method signatures and return
types from `api.tl`. It comes from the in-development scheme endpoint:
refresh it with the `update-scheme` skill, and move the `layerN` branches
onto a new base, and the project branches with them, with the `update-layer`
skill (`.agents/skills/<name>/SKILL.md`).

Follow existing request patterns in `Telegram/SourceFiles/api/`.

- A result with a single constructor is read through `result.data()`. Instead
  of `.match()` you can check `result.type() == mtpc_user` and then call
  `result.c_user()`, which asserts on a type mismatch.
- To handle flood errors yourself, which is rare, add `.handleFloodErrors()`
  before `.send()` and test `MTP::IsFloodError(error)` in `.fail()`.
- HTTP 406 means "show nothing to the user": silently ignore it in UI. Guard
  toasts with `MTP::IgnoreError(error)`, or use
  `MTP::ShowErrorFallback(show, error)`, which shows `error.type()` as a toast
  unless the error should be ignored (both in `mtproto/mtproto_response.h`).

### API Request Callback Lifetime

Session-owned API callbacks can outlive captured objects.
For captures that may die before the session, choose one of
the following three lifetime strategies.

1. **Guard the callback with `crl::guard`** when the server must see the
   request and only the local reaction is optional. The request is always
   sent; the handler is skipped once the context is gone:
   `.done(crl::guard(this, [=](const MTPResult &result) { ... }))`.
   See `crl::guard_traits` for supported guard types.
2. Store the `mtpRequestId` from `.send()`, reset it in both handlers,
   and cancel when obsolete or on destruction with
   `api().request(base::take(_requestId)).cancel();`.
   Never cancel requests that must reach the server.
3. Prefer an `MTP::Sender _api` member initialized with `&session->mtp()`
   for requests relevant only during the owner's lifetime. Its destructor
   cancels pending requests. Use (2) for a single request when a separate
   sender is unnecessary.

## UI Styling

UI styles are defined in `.style` files, each generating a
`styles/style_<name>.h` header whose values are read as `st::name.field`.
Follow existing examples in `Telegram/SourceFiles/boxes/boxes.style`.

- Multi-part icon layers are ordered bottom-up.
- Use separate `border` and `borderFg` fields for width and color.
- Never hardcode UI dimensions. Define them in `.style` files
  and access them through `st::` for runtime scaling.
- Define animation durations in the `.cpp` file's anonymous namespace
  as `constexpr auto kName = crl::time(N);`, outside `.style` files.

## Input Method Hints

When creating input fields, follow `.agents/shared/input-method-hints.md`.
Set hints immediately after creation. Free text gets none.

## Localization

Define strings in `Telegram/Resources/langs/lang.strings`.
Follow existing examples for placeholders and plural forms.

- Immediate `QString`: `tr::lng_key(tr::now, lt_tag, value)`.
- Reactive `rpl::producer<QString>`: omit `tr::now` and pass
  `lt_tag, std::move(producer)` pairs.

- `{count}` takes an `int` in the immediate form and an
  `rpl::producer<float64>`, made with `| tr::to_count()`, in the reactive one.
- Keep `{count}` in every plural form, including `#one`.
  Use a separate non-plural key for exactly 1.
- Use `tr::` helpers for placeholder values and final projections.
  See `REVIEW.md` for mappings. Use `tr::url(link)` for URL
  projections and `tr::link` for clickable text.

## RPL (Reactive Programming Library)

An `rpl::producer<Type, Error = rpl::no_error>` is a stream of values over
time, and an `rpl::lifetime` owns subscriptions to it.

- `rpl::combine` emits the latest values of all input producers.
- `rpl::single(value)` emits one value; `rpl::map` and `rpl::filter`
  transform a producer; `rpl::merge(std::move(sourceA), std::move(sourceB))`
  merges producers of the same type.
- For `rpl::on_*` and `rpl::start`, pass a lifetime or store the returned one.
- Explicitly `std::move` producers into pipelines; use
  `rpl::duplicate(producer)` to use one more than once.
- Combined values are unpacked into lambda arguments by `rpl::map` and
  `rpl::filter` as well as by `rpl::on_next`.

### Per-subscription state

`rpl::on_next` invokes a fresh handler copy per emission.
Mutations of by-value captures do not persist.

Store persistent state in `lifetime.make_state<T>()`, a `shared_ptr`,
or the subscription owner. One-shot callbacks, including `rpl::take(1)`,
may safely mutate captures.
>>>>>>> c4c94fb41222954423f140ef9cc6828bab029cba
