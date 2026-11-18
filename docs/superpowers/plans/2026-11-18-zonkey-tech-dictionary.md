# Zonkey Tech Dictionary Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Words listed in a user-editable dictionary file always come out exactly as typed, in an app named Zonkey for Windows 11.

**Architecture:** The core engine gets one lookup hook, called when a word ends (Space/Enter/Tab/punctuation). On a hit the engine puts the typed keys back on screen. The Windows Full app loads `zonkey-dict.txt` at startup, plugs its lookup into the hook, and is renamed to Zonkey. The tone-marking pipeline is not changed.

**Tech Stack:** C++17, Win32 API, CMake, MSVC (Visual Studio 2022 Build Tools). No new dependencies. Tests are a plain console program, no framework.

**Spec:** `docs/superpowers/specs/2026-11-18-zonkey-tech-dictionary-design.md`

## Global Constraints

- Windows 11 only. Do not touch `src/platform/{android,macos,fcitx5,pkey}`, `src/platform/windows/{minimal,classic,helper}`, or the `cay` / `cay-classic` CMake targets.
- `src/core` stays free of dynamic allocation, STL and CRT calls (the `cay` target links without the CRT).
- Words not in the dictionary must behave exactly as before.
- Matching is on the keys typed, case-insensitive; output keeps the case typed.
- Order at word end: macro, then dictionary, then the existing auto-restore.
- Dictionary file: `zonkey-dict.txt` next to `zonkey.exe`, UTF-8, one word per line, `#` starts a comment line, blank lines ignored, loaded once at startup, missing file = feature off.
- Licence stays GPL-3.0; credit Cay (github.com/tctvn/cay) in the UI and README.
- Build: `cmake -S . -B build -G "Visual Studio 17 2022" -A x64` then `cmake --build build --config Release --target <name>`. `build/` is git-ignored.
- Commits need `git config user.name` / `user.email`; they are not set on this machine yet. If still unset, stop and ask.

## Review Focus

1. Dictionary word wrapped in punctuation: `(test)` and `"google"` must come out unchanged, not `(tét)`. Test in Task 1.
2. Dictionary word glued to a Vietnamese word by punctuation: `tooi/test ` must give `tôi/test `, keeping the tone on the first word. Test in Task 1.
3. Backspace right after a dictionary word and its Space: the Space is removed and `test` stays on screen intact. Test in Task 1.
4. File saved by Notepad: UTF-8 BOM, CRLF line ends, trailing spaces, capital letters. The first word must still load. Test in Task 2.
5. Unusable lines: words with digits or symbols (`c++`, `node.js`), lines of 64+ characters, empty file. They are skipped; nothing crashes. Test in Task 2.

---

### Task 1: Dictionary hook in the core engine

**Files:**
- Modify: `src/core/CayEngine.h` (public hook next to `OnMacroLookup`; private helper)
- Modify: `src/core/CayEngine.cpp` (`OnKeyDown`: Space/Enter/Tab branch near line 1226, non-alpha branch near line 1297)
- Create: `tests/zonkey_tests.cpp`
- Modify: `CMakeLists.txt` (new test target inside the `if(WIN32)` block)

**Interfaces:**
- Produces, in `Cay::TelexEngine`:
  - `typedef bool (*DictLookupFunc)(const wchar_t* word, int len);` where `word` is null-terminated, lower-case ASCII letters only.
  - `DictLookupFunc OnDictLookup = nullptr;`
  - private `bool ApplyDictionary();`
- Produces, in `tests/zonkey_tests.cpp`: `std::wstring Type(Cay::TelexEngine& eng, const char* keys)` and the `CHECK_EQ(actual, expected)` macro, reused by Task 2.

- [ ] **Step 1: Add the test target and harness**

In `CMakeLists.txt`, inside `if(WIN32)`:

```cmake
add_executable(zonkey-tests ${CORE_SOURCES} tests/zonkey_tests.cpp)
target_include_directories(zonkey-tests PRIVATE src/core src/platform/windows/full)
target_compile_options(zonkey-tests PRIVATE /W3 /EHsc /utf-8 /DUNICODE /D_UNICODE)
enable_testing()
add_test(NAME zonkey-tests COMMAND zonkey-tests)
```

`tests/zonkey_tests.cpp` harness: `Type` feeds each char of `keys` to `eng.OnKeyDown` and returns the simulated screen. Key mapping: space → `KeyCode::Space`; `\b` → `KeyCode::Backspace`; letters → `(KeyCode)(c & ~0x20)`; anything else → `KeyCode::Unknown`. `character` is the char. The inject callback removes `backspaceCount` chars from the screen then appends the text. When `e.handled` is false the test applies the key itself (append the char; for `\b` remove one char). `main` returns non-zero if any `CHECK_EQ` failed and prints each failure with its line.

- [ ] **Step 2: Write the failing tests**

Test dictionary for this task: a lookup function that returns true for `test`, `host`, `max`, `download`, `google`, `server`.

```cpp
// with OnDictLookup set
CHECK_EQ(Type(e, "hoom qua tooi mowis download 1 app tuwf google "),
         L"hôm qua tôi mới download 1 app từ google ");
CHECK_EQ(Type(e, "test "),      L"test ");
CHECK_EQ(Type(e, "host "),      L"host ");
CHECK_EQ(Type(e, "max "),       L"max ");
CHECK_EQ(Type(e, "Test "),      L"Test ");
CHECK_EQ(Type(e, "SERVER "),    L"SERVER ");
CHECK_EQ(Type(e, "test."),      L"test.");
CHECK_EQ(Type(e, "test, "),     L"test, ");
CHECK_EQ(Type(e, "(test) "),    L"(test) ");
CHECK_EQ(Type(e, "\"google\" "),L"\"google\" ");
CHECK_EQ(Type(e, "tooi/test "), L"tôi/test ");
CHECK_EQ(Type(e, "google.com "),L"google.com ");
CHECK_EQ(Type(e, "test \b"),    L"test");
CHECK_EQ(Type(e, "hots "),      L"hót ");   // keys differ from "host": not a hit
CHECK_EQ(Type(e, "maxi "),      L"mãi ");   // longer word: not a hit
CHECK_EQ(Type(e, "tieesng vieetj "), L"tiếng việt ");
// with OnDictLookup == nullptr: behaviour unchanged
CHECK_EQ(Type(plain, "test "),  L"tét ");
CHECK_EQ(Type(plain, "tieesng vieetj "), L"tiếng việt ");
```

Each `Type` call starts from `eng.ResetFull()`.

- [ ] **Step 3: Run the tests, confirm they fail**

Run: `cmake --build build --config Release --target zonkey-tests` then `build\Release\zonkey-tests.exe`
Expected: build fails first on `OnDictLookup` (not declared). After declaring it with no behaviour, the dictionary lines fail (`tét ` instead of `test `) and the two `plain` lines and `tiếng việt` pass.

- [ ] **Step 4: Implement `bool TelexEngine::ApplyDictionary()`**

Returns false and changes nothing unless `OnDictLookup` is set, `inputMethod == InputMethod::Telex`, and the last run of ASCII letters at the end of `_buffer[].raw` is 1 to `MAX_BUFFER - 1` long and `OnDictLookup(lowercased run, len)` returns true. On a hit:

1. Copy `_buffer` and `_lastOutput`/`_lastOutputLen` aside (same pattern as the Backspace branch).
2. `ResetState()`, then `ReplayKey` every raw key before the run. This rebuilds the Vietnamese text of anything in front, such as `tôi/`.
3. Append the run's raw chars to `_text` unchanged, and put the copied raw keys back into `_buffer` so `_bufferCount` covers the whole word.
4. Set `_toneIndex = -1`, restore `_lastOutput`, call `UpdateScreen(_text, _textLen)`, return true.

- [ ] **Step 5: Call it at the two word ends in `OnKeyDown`**

- Space/Enter/Tab branch: after the macro block and before `if (autoRestoreEnabled)`: `if (ApplyDictionary()) { CommitWord(); return; }`
- Non-alpha branch, inside `if (_bufferCount > 0)`, after the macro block: `if (ApplyDictionary()) CommitWord();` and then fall through as today, so the punctuation key starts a fresh word.

- [ ] **Step 6: Run the tests, confirm they pass**

Run: `cmake --build build --config Release --target zonkey-tests` then `build\Release\zonkey-tests.exe`
Expected: exit code 0, no failure lines.

- [ ] **Step 7: Confirm the no-CRT target still links**

Run: `cmake --build build --config Release --target cay`
Expected: build succeeds (proves the core change added no CRT/STL use).

- [ ] **Step 8: Commit**

```bash
git add CMakeLists.txt src/core/CayEngine.h src/core/CayEngine.cpp tests/zonkey_tests.cpp
git commit -m "feat(core): dictionary hook that keeps listed words as typed"
```

---

### Task 2: Dictionary file loader and the bundled word list

**Files:**
- Create: `src/platform/windows/full/TechDictionary.h`
- Create: `src/platform/windows/full/TechDictionary.cpp`
- Create: `src/platform/windows/full/zonkey-dict.txt`
- Modify: `tests/zonkey_tests.cpp`
- Modify: `CMakeLists.txt` (add `TechDictionary.cpp` to `zonkey-tests`)

**Interfaces:**
- Consumes: `Cay::TelexEngine::DictLookupFunc`, `Type`, `CHECK_EQ` from Task 1.
- Produces, in namespace `TechDictionary`:
  - `void LoadFromText(const std::string& utf8);` replaces the current word set.
  - `void LoadFromFile(const std::wstring& path);` missing or unreadable file leaves the set empty.
  - `std::wstring DefaultPath();` `zonkey-dict.txt` in the folder of the running exe.
  - `bool Contains(const wchar_t* word, int len);` signature matches `DictLookupFunc`.
  - `int Count();`

- [ ] **Step 1: Write the failing tests**

```cpp
TechDictionary::LoadFromText("\xEF\xBB\xBF" "Test\r\n# comment\r\n\r\n  google  \r\nc++\r\nnode.js\r\nmax\n");
CHECK_EQ(TechDictionary::Count(), 3);                       // test, google, max
CHECK_EQ(TechDictionary::Contains(L"test", 4), true);       // BOM stripped, case folded
CHECK_EQ(TechDictionary::Contains(L"google", 6), true);     // spaces trimmed
CHECK_EQ(TechDictionary::Contains(L"comment", 7), false);
CHECK_EQ(TechDictionary::Contains(L"tes", 3), false);
TechDictionary::LoadFromText(std::string(64, 'a') + "\nok\n");
CHECK_EQ(TechDictionary::Count(), 1);                       // 64-char line skipped
TechDictionary::LoadFromText("");
CHECK_EQ(TechDictionary::Count(), 0);
TechDictionary::LoadFromFile(L"Z:\\no\\such\\zonkey-dict.txt");
CHECK_EQ(TechDictionary::Count(), 0);
// end to end with the bundled file (path passed as argv[1] by add_test)
TechDictionary::LoadFromFile(bundledPath);
eng.OnDictLookup = TechDictionary::Contains;
CHECK_EQ(Type(eng, "hoom qua tooi mowis download 1 app tuwf google "),
         L"hôm qua tôi mới download 1 app từ google ");
// every word in the bundled file comes out as typed
for (each word w in the bundled file) CHECK_EQ(Type(eng, (w + " ").c_str()), widen(w) + L" ");
```

Change the `add_test` line to pass the file: `add_test(NAME zonkey-tests COMMAND zonkey-tests ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/full/zonkey-dict.txt)`.

- [ ] **Step 2: Run the tests, confirm they fail**

Run: `cmake --build build --config Release --target zonkey-tests`
Expected: build fails, `TechDictionary.h` not found.

- [ ] **Step 3: Implement `TechDictionary`**

Store words in a `std::unordered_set<std::wstring>` (this app already uses the STL). Parsing rules: strip a leading UTF-8 BOM; split on `\n`; trim spaces, tabs and `\r`; skip empty lines and lines starting with `#`; lower-case ASCII; keep a line only if it is 1 to 63 characters, all `a`-`z`. `LoadFromFile` reads the whole file with `CreateFileW`/`ReadFile`, as `ConfigManager::LoadConfig` does.

- [ ] **Step 4: Create `zonkey-dict.txt`**

UTF-8 without BOM, one word per line, with this header and exactly these words:

```
# Zonkey - từ điển gõ kỹ thuật
# Mỗi dòng một từ. Từ có trong file này luôn hiện đúng như đã gõ.
# Dòng bắt đầu bằng # là ghi chú. Sửa xong hãy khởi động lại Zonkey.
# Lưu ý: các từ sau trùng phím với từ tiếng Việt, có ở đây thì không gõ được
# từ tiếng Việt đó: max (mã), of (ò), if (ì), now (nơ), see (sê), test (tét),
# host (hót), how (hơ), row (rơ). Muốn gõ lại từ tiếng Việt thì xoá dòng tương ứng.
```

Words: add address admin answer api app array backup book boot box branch browser buffer bug build call chat class click client clone close code commit console cookie copy cpu css data deadline debug default deploy dns docker done down download draw driver else email error expert export feed feedback few file fix flow footer for fork forward free git google gpu header hex home host how html if import index info issue java json keep know laptop law link linux log login logout look loop mail max meeting merge mouse need network new news next now odd of off offer offline offset online open order password paste pdf port post power proxy pull push python queue ram raw react refresh release repo restore review root router row run save screen script see server show software source speed sprint sql ssd ssh staff start stop task team test text throw ticket todo token tool update url user view warning web widget wifi window windows word zoom

- [ ] **Step 5: Run the tests, confirm they pass**

Run: `cmake --build build --config Release --target zonkey-tests` then `ctest --test-dir build -C Release --output-on-failure`
Expected: `100% tests passed`.

If a bundled word fails the "comes out as typed" loop, that is a bug in Task 1's `ApplyDictionary`, not a reason to drop the word.

- [ ] **Step 6: Commit**

```bash
git add CMakeLists.txt tests/zonkey_tests.cpp src/platform/windows/full/TechDictionary.h src/platform/windows/full/TechDictionary.cpp src/platform/windows/full/zonkey-dict.txt
git commit -m "feat(zonkey): dictionary file loader and bundled IT word list"
```

---

### Task 3: The Zonkey app

**Files:**
- Modify: `CMakeLists.txt` (Full target)
- Modify: `src/platform/windows/full/main_full.cpp`
- Modify: `src/platform/windows/full/ConfigManager.cpp:11-13`
- Modify: `src/platform/windows/full/cayy.rc:8,11,22`
- Modify: `.github/workflows/release.yml:32`
- Modify: `README.md`

**Interfaces:**
- Consumes: `TechDictionary::LoadFromFile`, `TechDictionary::DefaultPath`, `TechDictionary::Contains` (Task 2); `g_engine.OnDictLookup` (Task 1).

- [ ] **Step 1: Rename the CMake target**

Target `cayy` becomes `zonkey` (output `zonkey.exe`); add `TechDictionary.cpp` to its sources. Source file names stay as they are. Add a post-build step that copies `src/platform/windows/full/zonkey-dict.txt` to `$<TARGET_FILE_DIR:zonkey>` with `copy_if_different`.

- [ ] **Step 2: Wire the dictionary in `wWinMain`**

Next to `g_engine.OnMacroLookup = MacroLookupCallback;` add: `TechDictionary::LoadFromFile(TechDictionary::DefaultPath());` and `g_engine.OnDictLookup = TechDictionary::Contains;`.

- [ ] **Step 3: Rename user-visible and stored names**

| Where | From | To |
| --- | --- | --- |
| `main_full.cpp` tray tip (line 348) | `Cay - Bật (` / `Cay - Tắt (` | `Zonkey - Bật (` / `Zonkey - Tắt (` |
| `main_full.cpp` already-running box (696) | `Cay đang chạy!` | `Zonkey đang chạy!` |
| `main_full.cpp` first-launch box (730) | `...muốn Cay tự động chạy...`, title `Cay - Lần chạy đầu tiên` | same text with `Zonkey` |
| `main_full.cpp` autostart value (321, 337, 339) | `L"Cay"` | `L"Zonkey"` |
| `main_full.cpp` first-launch key (729, 734) | `SOFTWARE\\CayIME` | `SOFTWARE\\Zonkey` |
| `main_full.cpp` mutex (692) | `Global\\CayVN_%s` | `Global\\Zonkey_%s` |
| `ConfigManager.cpp` | `cayy.dat` | `zonkey.dat` |
| `cayy.rc` line 8 | `CayIME (Full) - Cấu hình` | `Zonkey - Cấu hình` |
| `cayy.rc` line 11 | `CayIME - Bộ gõ tiếng Việt siêu nhẹ` | `Zonkey - Bộ gõ tiếng Việt cho dân kỹ thuật` |
| `cayy.rc` line 22 | `Tải bản mới nhất: github.com/tctvn/cay` | `Dựa trên Cay (github.com/tctvn/cay), GPL-3.0` |

- [ ] **Step 4: Remove the upstream updater**

In `main_full.cpp` delete `#define IDM_UPDATE 1007`, the `AppendMenuW(... IDM_UPDATE, L"Cập nhật cayy")` line, and the whole `case IDM_UPDATE:` block (line 507 onward). It downloads the original Cay build over this app.

- [ ] **Step 5: Release workflow and README**

`release.yml` line 32: `build/Release/cayy.exe` → `build/Release/zonkey.exe`, and add `build/Release/zonkey-dict.txt` to the same list. In `README.md` add a short "Zonkey" section: what the dictionary does, the example sentence, how to edit `zonkey-dict.txt`, the colliding-word caveat, "do not run Cay and Zonkey at the same time", and the credit/licence line.

- [ ] **Step 6: Build everything and run the tests**

Run: `cmake --build build --config Release --target zonkey zonkey-tests cay` then `ctest --test-dir build -C Release --output-on-failure`
Expected: all three build; `100% tests passed`; `build\Release\zonkey.exe` and `build\Release\zonkey-dict.txt` exist.

Run: `git grep -n "IDM_UPDATE\|cayy.dat\|Cập nhật cayy" -- src/platform/windows/full`
Expected: no output.

- [ ] **Step 7: Manual check in the real app (a person does this)**

Start `build\Release\zonkey.exe`, open Notepad, type `hoom qua tooi mowis download 1 app tuwf google `. Expected on screen: `hôm qua tôi mới download 1 app từ google `. Repeat in a browser address bar. Then delete the `host` line from `zonkey-dict.txt`, restart Zonkey, type `host `: expected `hót `.

- [ ] **Step 8: Commit**

```bash
git add CMakeLists.txt src/platform/windows/full/main_full.cpp src/platform/windows/full/ConfigManager.cpp src/platform/windows/full/cayy.rc .github/workflows/release.yml README.md
git commit -m "feat: Zonkey app with tech dictionary, renamed from Cay Full"
```

---

## Not in this plan

- Install/uninstall scripts under `scripts/` still point at upstream Cay; Zonkey is run from the built exe.
- No in-app dictionary editor and no reload without restart (spec: out of scope).
- Recognising a word while it is being typed (spec approach B).
