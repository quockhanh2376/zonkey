// Zonkey tests: feed keystrokes to the engine and compare what ends up on screen.
// Plain console program, no framework. Exit code 0 = all checks passed.
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include "CayEngine.h"
#include "TechDictionary.h"
#include "Shortcut.h"
#include "ConfigManager.h"
#include "SpellFix.h"

static std::wstring g_screen;
static int g_failures = 0;

static std::string Utf8(const std::wstring& w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::string Show(const std::wstring& v) { return "\"" + Utf8(v) + "\""; }
static std::string Show(const wchar_t* v) { return Show(std::wstring(v)); }
static std::string Show(int v) { return std::to_string(v); }
static std::string Show(bool v) { return v ? "true" : "false"; }

template <class A, class B>
static void CheckEq(const A& actual, const B& expected, const char* expr, int line) {
    if (actual == expected) return;
    g_failures++;
    printf("FAIL line %d: %s\n  got      %s\n  expected %s\n", line, expr, Show(actual).c_str(), Show(expected).c_str());
}
#define CHECK_EQ(actual, expected) CheckEq((actual), (expected), #actual, __LINE__)

static void Inject(int backspaceCount, const wchar_t* text, int len) {
    while (backspaceCount-- > 0 && !g_screen.empty()) g_screen.pop_back();
    g_screen.append(text, len);
}

// Types `keys` into a freshly reset engine and returns the simulated screen.
// ' ' = Space, '\b' = Backspace, letters = letter keys, anything else = punctuation/digit.
static std::wstring Type(Cay::TelexEngine& eng, const char* keys) {
    eng.OnInjectText = Inject;
    eng.ResetFull();
    g_screen.clear();
    for (const char* p = keys; *p; ++p) {
        char c = *p;
        Cay::KeyEvent e;
        e.character = (c == '\b') ? 0 : (wchar_t)c;
        // Like the real app: punctuation keys carry no character, only a word-boundary flag.
        if (c == '\'') { e.character = 0; e.boundary = 2; }
        else if (c && strchr(".,;:!?()[]{}<>\"/\\|-_=+`~@#$%^&*", c)) { e.character = 0; e.boundary = 1; }
        if (c == ' ') e.keyCode = Cay::KeyCode::Space;
        else if (c == '\b') e.keyCode = Cay::KeyCode::Backspace;
        else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) e.keyCode = (Cay::KeyCode)(c & ~0x20);
        else e.keyCode = Cay::KeyCode::Unknown;
        eng.OnKeyDown(e);
        if (!e.handled) {
            if (c == '\b') { if (!g_screen.empty()) g_screen.pop_back(); }
            else g_screen.push_back((wchar_t)c);
        }
    }
    return g_screen;
}

// --- Task 1: dictionary hook in the core ------------------------------------

static bool FakeDict(const wchar_t* word, int len) {
    static const wchar_t* words[] = { L"test", L"host", L"max", L"download", L"google", L"server" };
    for (const wchar_t* w : words) {
        if (Cay::CayStrLen(w) == len && Cay::CayStrCmp(w, word) == 0) return true;
    }
    return false;
}

static void TestCoreHook() {
    Cay::TelexEngine e;
    e.OnDictLookup = FakeDict;

    CHECK_EQ(Type(e, "hoom qua tooi mowis download 1 app tuwf google "),
             L"hôm qua tôi mới download 1 app từ google ");
    CHECK_EQ(Type(e, "test "), L"test ");
    CHECK_EQ(Type(e, "host "), L"host ");
    CHECK_EQ(Type(e, "max "), L"max ");
    CHECK_EQ(Type(e, "Test "), L"Test ");
    CHECK_EQ(Type(e, "SERVER "), L"SERVER ");
    CHECK_EQ(Type(e, "test."), L"test.");
    CHECK_EQ(Type(e, "test, "), L"test, ");
    CHECK_EQ(Type(e, "(test) "), L"(test) ");
    CHECK_EQ(Type(e, "\"google\" "), L"\"google\" ");
    CHECK_EQ(Type(e, "tooi/test "), L"tôi/test ");
    CHECK_EQ(Type(e, "google.com "), L"google.com ");
    CHECK_EQ(Type(e, "test \b"), L"test");
    CHECK_EQ(Type(e, "hots "), L"hót ");   // different keys from "host": not a hit
    // Tone typed before the final consonant lands on the marked vowel (was "thụât", "tùân").
    CHECK_EQ(Type(e, "kyx thuaajt "), L"kỹ thuật ");
    CHECK_EQ(Type(e, "tuaafn luaajt muoosn "), L"tuần luật muốn ");
    CHECK_EQ(Type(e, "muaf cuar quas cuwar huwux "), L"mùa của quá cửa hữu ");
    CHECK_EQ(Type(e, "maxi "), L"mãi ");   // longer word: not a hit
    CHECK_EQ(Type(e, "tieesng vieetj "), L"tiếng việt ");

    Cay::TelexEngine plain; // no dictionary: behaviour unchanged
    CHECK_EQ(Type(plain, "test "), L"tét ");
    CHECK_EQ(Type(plain, "tieesng vieetj "), L"tiếng việt ");
}

// --- Task 2: dictionary file loader and the bundled word list ---------------

static void TestLoader() {
    TechDictionary::LoadFromText("\xEF\xBB\xBF" "Test\r\n# comment\r\n\r\n  google  \r\nc++\r\nnode.js\r\nmax\n");
    CHECK_EQ(TechDictionary::Count(), 3);                    // test, google, max
    CHECK_EQ(TechDictionary::Contains(L"test", 4), true);    // BOM stripped, case folded
    CHECK_EQ(TechDictionary::Contains(L"google", 6), true);  // spaces trimmed
    CHECK_EQ(TechDictionary::Contains(L"comment", 7), false);
    CHECK_EQ(TechDictionary::Contains(L"tes", 3), false);

    TechDictionary::LoadFromText(std::string(64, 'a') + "\nok\n");
    CHECK_EQ(TechDictionary::Count(), 1);                    // 64-char line skipped

    TechDictionary::LoadFromText("");
    CHECK_EQ(TechDictionary::Count(), 0);

    TechDictionary::LoadFromText("max");
    TechDictionary::LoadFromFile(L"Z:\\no\\such\\zonkey-dict.txt");
    CHECK_EQ(TechDictionary::Count(), 0);                    // missing file = feature off

    TechDictionary::LoadFromText("max\n");
    TechDictionary::ApplyUserFile(L"Z:\\no\\such\\zonkey-dict.txt");
    CHECK_EQ(TechDictionary::Count(), 1);                    // missing user file keeps the list
}

static void TestUserAddAndRemove() {
    TechDictionary::LoadFromText("max\ngoogle\n-ignored\n"); // '-' lines mean nothing in the bundled list
    CHECK_EQ(TechDictionary::Count(), 2);
    TechDictionary::ApplyUserText("# mine\r\n-max\r\nTenrieng\r\n- google \r\n-notthere\r\n");
    CHECK_EQ(TechDictionary::Contains(L"max", 3), false);    // "-max" removes a bundled word
    CHECK_EQ(TechDictionary::Contains(L"google", 6), false); // spaces around the word are fine
    CHECK_EQ(TechDictionary::Contains(L"tenrieng", 8), true);
    CHECK_EQ(TechDictionary::Count(), 1);

    Cay::TelexEngine e;
    e.OnDictLookup = TechDictionary::Contains;
    CHECK_EQ(Type(e, "max "), L"mã ");                       // removed word types Vietnamese again
}

static void TestEmbeddedList() {
    CHECK_EQ(TechDictionary::LoadBundled(), true);
    CHECK_EQ(TechDictionary::Count() > 1000, true);
    CHECK_EQ(TechDictionary::Contains(L"google", 6), true);
    CHECK_EQ(TechDictionary::Contains(L"gif", 3), false);    // commented out in the list
}

static std::wstring TempDir(const wchar_t* name) {
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    std::wstring dir = std::wstring(tmp) + name + L"\\";
    CreateDirectoryW(dir.c_str(), nullptr);
    for (const wchar_t* f : { L"zonkey-dict.txt", L"zonkey-dict.old.txt", L"zonkey-dict-user.txt", L"zonkey-dict-user.old.txt" })
        DeleteFileW((dir + f).c_str());
    return dir;
}

static void WriteText(const std::wstring& path, const char* text) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (f) { fputs(text, f); fclose(f); }
}

static bool Exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static void TestPrepareUserFile() {
    // Fresh folder: a new file with only instructions.
    std::wstring fresh = TempDir(L"zonkey-test-fresh");
    TechDictionary::PrepareUserFile(fresh);
    CHECK_EQ(Exists(fresh + L"zonkey-dict.txt"), true);
    TechDictionary::LoadFromText("");
    TechDictionary::ApplyUserFile(fresh + L"zonkey-dict.txt");
    CHECK_EQ(TechDictionary::Count(), 0);

    // Existing new-style file: never touched.
    WriteText(fresh + L"zonkey-dict.txt", "# Zonkey - từ điển của bạn\r\nmyword\r\n");
    TechDictionary::PrepareUserFile(fresh);
    TechDictionary::LoadFromText("");
    TechDictionary::ApplyUserFile(fresh + L"zonkey-dict.txt");
    CHECK_EQ(TechDictionary::Contains(L"myword", 6), true);
    CHECK_EQ(Exists(fresh + L"zonkey-dict.old.txt"), false);

    // Upgrade from <= 1.0.4: old bundled list put aside, personal words moved into the one file.
    std::wstring old = TempDir(L"zonkey-test-upgrade");
    WriteText(old + L"zonkey-dict.txt", "\xEF\xBB\xBF# Zonkey - từ điển gõ kỹ thuật (IT)\r\nadd\r\nmax\r\n");
    WriteText(old + L"zonkey-dict-user.txt", "# Zonkey - từ điển riêng của bạn\r\nmycorp\r\nTenrieng\r\n");
    TechDictionary::PrepareUserFile(old);
    CHECK_EQ(Exists(old + L"zonkey-dict.old.txt"), true);
    CHECK_EQ(Exists(old + L"zonkey-dict-user.old.txt"), true);
    CHECK_EQ(Exists(old + L"zonkey-dict-user.txt"), false);
    TechDictionary::LoadFromText("");
    TechDictionary::ApplyUserFile(old + L"zonkey-dict.txt");
    CHECK_EQ(TechDictionary::Contains(L"mycorp", 6), true);
    CHECK_EQ(TechDictionary::Contains(L"tenrieng", 8), true);
    CHECK_EQ(TechDictionary::Contains(L"max", 3), false);    // old bundled words are not copied
    CHECK_EQ(TechDictionary::Count(), 2);

    // Running again changes nothing.
    TechDictionary::PrepareUserFile(old);
    TechDictionary::LoadFromText("");
    TechDictionary::ApplyUserFile(old + L"zonkey-dict.txt");
    CHECK_EQ(TechDictionary::Count(), 2);
}

static void TestBundledFile(const wchar_t* path) {
    TechDictionary::LoadFromFile(path);
    CHECK_EQ(TechDictionary::Count() > 100, true);

    Cay::TelexEngine e;
    e.OnDictLookup = TechDictionary::Contains;
    e.OnContextLookup = TechDictionary::ContainsPair;
    CHECK_EQ(Type(e, "hoom qua tooi mowis download 1 app tuwf google "),
             L"hôm qua tôi mới download 1 app từ google ");
    CHECK_EQ(Type(e, "tieesng vieetj "), L"tiếng việt ");

    // Every word in the bundled file comes out exactly as typed.
    FILE* f = _wfopen(path, L"r");
    CHECK_EQ(f != nullptr, true);
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        std::string w(line);
        while (!w.empty() && (w.back() == '\n' || w.back() == '\r' || w.back() == ' ')) w.pop_back();
        if (w.empty() || w[0] == '#' || (unsigned char)w[0] == 0xEF) continue;
        bool ascii = true;                                   // cặp chữ có dấu (tuổi teen) không gõ thẳng được
        for (unsigned char c : w) if (c >= 0x80) ascii = false;
        if (!ascii) continue;
        std::string keys = w + " ";
        CHECK_EQ(Type(e, keys.c_str()), std::wstring(keys.begin(), keys.end()));
    }
    fclose(f);
}

static void TestShortcutIsCreated() {
    wchar_t dir[MAX_PATH], exe[MAX_PATH];
    GetTempPathW(MAX_PATH, dir);
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring lnk = std::wstring(dir) + L"zonkey-test-shortcut.lnk";
    DeleteFileW(lnk.c_str());

    CHECK_EQ(Shortcut::Create(lnk, exe), true);
    CHECK_EQ(GetFileAttributesW(lnk.c_str()) != INVALID_FILE_ATTRIBUTES, true);
    DeleteFileW(lnk.c_str());
}

static void TestSpellFix() {
    CHECK_EQ(SpellFix::LoadBundled(), true);
    CHECK_EQ(SpellFix::Count() > 60000, true);
    CHECK_EQ(SpellFix::Suggest(L"conect"), std::wstring(L"connect"));     // missing letter
    CHECK_EQ(SpellFix::Suggest(L"helllo"), std::wstring(L"hello"));       // extra letter
    CHECK_EQ(SpellFix::Suggest(L"recieve"), std::wstring(L"receive"));    // swapped letters
    CHECK_EQ(SpellFix::Suggest(L"definately"), std::wstring(L"definitely")); // wrong letter
    CHECK_EQ(SpellFix::Suggest(L"connect"), std::wstring(L""));           // already right
    CHECK_EQ(SpellFix::Suggest(L"qzxvqzxv"), std::wstring(L""));          // nothing close

    TechDictionary::LoadBundled();
    Cay::TelexEngine e;
    e.OnDictLookup = TechDictionary::Contains;
    e.OnSpellFix = SpellFix::Lookup;
    CHECK_EQ(Type(e, "conect "), L"connect ");
    CHECK_EQ(Type(e, "Conect "), L"Connect ");                   // keeps a leading capital
    CHECK_EQ(Type(e, "please conect."), L"please connect.");     // ends with punctuation
    CHECK_EQ(Type(e, "conect \b"), L"conect");                   // Backspace right after: undo
    CHECK_EQ(Type(e, "conect \b\b"), L"conec");                  // ...then a normal Backspace
    CHECK_EQ(Type(e, "conect x"), L"connect x");                 // another key: no undo
    CHECK_EQ(Type(e, "myVarr "), L"myVarr ");                    // camelCase left alone
    CHECK_EQ(Type(e, "HTTPP "), L"HTTPP ");                      // all caps left alone
    CHECK_EQ(Type(e, "teh util devs "), L"teh util devs ");      // 4 letters or fewer left alone
    CHECK_EQ(Type(e, "kubectl "), L"kubectl ");                  // tech dictionary wins
    CHECK_EQ(Type(e, "trong theo thanh nhanh "), L"trong theo thanh nhanh "); // Vietnamese without marks
    CHECK_EQ(Type(e, "tieesng vieetj "), L"tiếng việt ");
    CHECK_EQ(Type(e, "Em dungf Python vowis FastAPI ddeer vieets backend."),
             L"Em dùng Python với FastAPI để viết backend.");

    e.OnSpellFix = nullptr;                                      // switch off
    CHECK_EQ(Type(e, "conect "), L"conect ");
}

static void TestEnglishRestore() {
    CHECK_EQ(SpellFix::LoadBundled(), true);
    Cay::TelexEngine e;                          // no tech dictionary: the restore works on its own
    e.OnEnglishWord = SpellFix::IsWordLookup;

    // English words whose Vietnamese reading cannot be a real syllable come back as typed.
    CHECK_EQ(Type(e, "sure "), L"sure ");        // was "sủe"
    CHECK_EQ(Type(e, "sure."), L"sure.");        // also before punctuation
    CHECK_EQ(Type(e, "Sure, "), L"Sure, ");
    CHECK_EQ(Type(e, "need keep book "), L"need keep book ");
    CHECK_EQ(Type(e, "affair arrest assess asks "), L"affair arrest assess asks "); // doubled tone keys
    CHECK_EQ(Type(e, "arbitrary afraid answer "), L"arbitrary afraid answer ");
    CHECK_EQ(Type(e, "week question because "), L"week question because ");

    // A valid Vietnamese syllable still wins, and Vietnamese is untouched.
    CHECK_EQ(Type(e, "air "), L"ải ");
    CHECK_EQ(Type(e, "hoom qua tooi mowis "), L"hôm qua tôi mới ");
    CHECK_EQ(Type(e, "tieesng vieetj kyx thuaajt "), L"tiếng việt kỹ thuật ");
    CHECK_EQ(Type(e, "tiengs "), L"tiéng ");     // sloppy Vietnamese is not forced to English
}

// Words every release must ship in the built-in dictionary (asked for by the user), and Vietnamese words
// typed in free style (tone right after the vowel) that no English dictionary entry may hijack.
static void TestRequiredWords() {
    static const char* const required[] = {
        "research", "resource", "review" };
    static const char* const vietnamese[][2] = { { "barn", "bản" } };   // "bản" (version, edition)

    CHECK_EQ(TechDictionary::LoadBundled(), true);
    CHECK_EQ(SpellFix::LoadBundled(), true);
    Cay::TelexEngine e;
    e.OnDictLookup = TechDictionary::Contains;
    e.OnSpellFix = SpellFix::Lookup;
    e.OnEnglishWord = SpellFix::IsWordLookup;

    for (const char* w : required) {
        std::wstring ww(w, w + strlen(w));
        CHECK_EQ(TechDictionary::Contains(ww.c_str(), (int)ww.size()), true);   // shipped in the dictionary
        CHECK_EQ(Type(e, (std::string(w) + " ").c_str()), ww + L" ");
        CHECK_EQ(Type(e, (std::string(w) + ".").c_str()), ww + L".");
        CHECK_EQ(Type(e, ("(" + std::string(w) + ")").c_str()), L"(" + ww + L")");
    }
    CHECK_EQ(Type(e, "Review "), L"Review ");                    // capital letter keeps its case

    for (const auto& v : vietnamese) {
        std::string keys = std::string(v[0]) + " ";
        std::wstring want;
        {
            int n = MultiByteToWideChar(CP_UTF8, 0, v[1], -1, nullptr, 0);
            std::wstring w(n, L'\0');
            MultiByteToWideChar(CP_UTF8, 0, v[1], -1, &w[0], n);
            w.resize(n - 1);
            want = w + L" ";
        }
        CHECK_EQ(Type(e, keys.c_str()), want);
    }
}

static void TestContractions() {
    CHECK_EQ(SpellFix::LoadBundled(), true);
    TechDictionary::LoadBundled();
    Cay::TelexEngine e;
    e.OnDictLookup = TechDictionary::Contains;
    e.OnSpellFix = SpellFix::Lookup;
    e.OnEnglishWord = SpellFix::IsWordLookup;
    const char* words[] = { "couldn't", "wouldn't", "shouldn't", "doesn't", "hasn't", "wasn't", "isn't",
                            "aren't", "weren't", "didn't", "don't", "can't", "won't", "haven't", "it's", "that's",
                            "let's", "he's", "she's", "what's", "where's", "there's", "who's" };
    for (const char* w : words) {
        std::string keys = std::string(w) + " ";
        std::wstring want(keys.begin(), keys.end());
        CHECK_EQ(Type(e, keys.c_str()), want);
    }
}

static void TestExcludedTitles() {
    // Browsers are never remembered; ones remembered by older versions are dropped on load.
    CHECK_EQ(ConfigManager::IsBrowser(L"Firefox.exe"), true);
    CHECK_EQ(ConfigManager::IsBrowser(L"chrome.exe"), true);
    CHECK_EQ(ConfigManager::IsBrowser(L"notepad.exe"), false);
    ConfigData oldRemembered = ConfigManager::ParseConfig(
        L"[DisabledApps]\r\nfirefox.exe\r\nnotepad.exe\r\n\r\n[ExcludedApps]\r\nmstsc.exe\r\n");
    CHECK_EQ(ConfigManager::InList(oldRemembered.disabledApps, L"firefox.exe"), false);
    CHECK_EQ(ConfigManager::InList(oldRemembered.disabledApps, L"notepad.exe"), true);
    // Zonkey itself is never kept in the remembered list, even in a current-format config.
    ConfigData selfRemembered = ConfigManager::ParseConfig(
        L"[DisabledApps]\r\nzonkey.exe\r\nnotepad.exe\r\n\r\n[ExcludedApps]\r\nmstsc.exe\r\n\r\n[ExcludedTitles]\r\n");
    CHECK_EQ(ConfigManager::InList(selfRemembered.disabledApps, L"zonkey.exe"), false);
    CHECK_EQ((int)selfRemembered.disabledApps.size(), 1);
    CHECK_EQ(ConfigManager::IsNeverRemembered(L"Zonkey.exe"), true);

    ConfigData fresh = ConfigManager::ParseConfig(L"");           // default title rule
    CHECK_EQ(ConfigManager::IsTitleExcluded(fresh, L"Terminal - Console - VMware ESXi \x2014 Mozilla Firefox"), true);
    CHECK_EQ(ConfigManager::IsTitleExcluded(fresh, L"terminal - console - vmware esxi - Google Chrome"), true); // case-insensitive
    CHECK_EQ(ConfigManager::IsTitleExcluded(fresh, L"localhost.localdomain - VMware ESXi"), false);           // host client UI still types Vietnamese
    CHECK_EQ(ConfigManager::IsTitleExcluded(fresh, L""), false);

    // Config from 1.0.8 (has [ExcludedApps] but no titles section): default title added.
    ConfigData v108 = ConfigManager::ParseConfig(L"[ExcludedApps]\r\nmstsc.exe\r\n");
    CHECK_EQ((int)v108.excludedTitles.size(), 1);

    // User removed the default and added their own: kept as written.
    ConfigData mine = ConfigManager::ParseConfig(L"[ExcludedApps]\r\n\r\n[ExcludedTitles]\r\nnoVNC\r\n");
    CHECK_EQ(ConfigManager::IsTitleExcluded(mine, L"vm01 - noVNC"), true);
    CHECK_EQ(ConfigManager::IsTitleExcluded(mine, L"Terminal - Console - VMware ESXi"), false);
}

static void TestExtraInitials() {
    Cay::TelexEngine e;                                      // default: off, English wins
    CHECK_EQ(e.allowExtraInitials, false);
    CHECK_EQ(Type(e, "was "), L"was ");
    CHECK_EQ(Type(e, "fast "), L"fast ");
    CHECK_EQ(Type(e, "zoo "), L"zoo ");

    e.allowExtraInitials = true;                             // on: f, j, w, z are initials
    CHECK_EQ(Type(e, "zui zer "), L"zui zẻ ");
    CHECK_EQ(Type(e, "fair "), L"fải ");
    CHECK_EQ(Type(e, "jowf "), L"jờ ");
    CHECK_EQ(Type(e, "was "), L"wá ");
    CHECK_EQ(Type(e, "ddi zoo "), L"đi zô ");
    CHECK_EQ(Type(e, "tieesng vieetj "), L"tiếng việt ");   // normal Vietnamese unchanged

    ConfigData cfg = ConfigManager::ParseConfig(L"[General]\r\nExtraInitials=1\r\n");
    CHECK_EQ(cfg.extraInitials, true);
    CHECK_EQ(ConfigManager::ParseConfig(L"").extraInitials, false);
}

static void TestExcludedApps() {
    ConfigData cfg;
    cfg.excludedApps = { L"mRemoteNG.exe" };   // added by hand: every key passes through
    cfg.disabledApps = { L"notepad.exe" };     // remembered via hotkey: hotkey still works
    CHECK_EQ(ConfigManager::IsAppExcluded(cfg, L"MREMOTENG.EXE"), true);  // case-insensitive
    CHECK_EQ(ConfigManager::IsAppDisabled(cfg, L"mRemoteNG.exe"), true);
    CHECK_EQ(ConfigManager::IsAppDisabled(cfg, L"notepad.exe"), true);
    CHECK_EQ(ConfigManager::IsAppExcluded(cfg, L"notepad.exe"), false);   // hotkey must keep working there
    CHECK_EQ(ConfigManager::IsAppDisabled(cfg, L"code.exe"), false);
    CHECK_EQ(ConfigManager::IsAppDisabled(cfg, L""), false);

    // New machine (no zonkey.dat): default excluded apps.
    ConfigData fresh = ConfigManager::ParseConfig(L"");
    CHECK_EQ((int)fresh.excludedApps.size(), 2);
    CHECK_EQ(ConfigManager::IsAppExcluded(fresh, L"mstsc.exe"), true);
    CHECK_EQ(ConfigManager::IsAppExcluded(fresh, L"mremoteng.exe"), true);
    CHECK_EQ((int)fresh.disabledApps.size(), 0);

    // Config from <= 1.0.6 (one list): defaults added once, no duplicates, Zonkey itself is dropped.
    ConfigData old = ConfigManager::ParseConfig(
        L"[General]\r\nAutoRememberApp=1\r\n\r\n[DisabledApps]\r\nmstsc.exe\r\nmRemoteNG.exe\r\nzonkey.exe\r\nnotepad.exe\r\n");
    CHECK_EQ((int)old.excludedApps.size(), 2);
    CHECK_EQ(ConfigManager::IsAppExcluded(old, L"mstsc.exe"), true);
    CHECK_EQ(ConfigManager::IsAppExcluded(old, L"mRemoteNG.exe"), true);
    CHECK_EQ(ConfigManager::IsAppDisabled(old, L"zonkey.exe"), false);
    CHECK_EQ(ConfigManager::InList(old.disabledApps, L"notepad.exe"), true);
    CHECK_EQ((int)old.disabledApps.size(), 1);

    // Config from 1.0.7+: lists are kept as written, even if the user removed a default app.
    ConfigData now = ConfigManager::ParseConfig(
        L"[DisabledApps]\r\nmstsc.exe\r\n\r\n[ExcludedApps]\r\nfoo.exe\r\n");
    CHECK_EQ(ConfigManager::InList(now.disabledApps, L"mstsc.exe"), true);
    CHECK_EQ(ConfigManager::IsAppExcluded(now, L"mstsc.exe"), false);
    CHECK_EQ(ConfigManager::IsAppExcluded(now, L"foo.exe"), true);
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    TestCoreHook();
    TestLoader();
    TestUserAddAndRemove();
    TestEmbeddedList();
    TestPrepareUserFile();
    TestShortcutIsCreated();
    TestExcludedApps();
    TestExtraInitials();
    TestExcludedTitles();
    TestSpellFix();
    TestEnglishRestore();
    TestContractions();
    TestRequiredWords();
    if (argc > 1) TestBundledFile(argv[1]);
    else { printf("FAIL: pass the path of zonkey-dict.txt as the first argument\n"); g_failures++; }
    if (g_failures) { printf("%d check(s) failed\n", g_failures); return 1; }
    printf("all checks passed\n");
    return 0;
}
