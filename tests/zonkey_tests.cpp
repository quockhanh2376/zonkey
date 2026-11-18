// Zonkey tests: feed keystrokes to the engine and compare what ends up on screen.
// Plain console program, no framework. Exit code 0 = all checks passed.
#include <windows.h>
#include <cstdio>
#include <string>
#include "CayEngine.h"
#include "TechDictionary.h"
#include "Shortcut.h"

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
    TechDictionary::AddFromFile(L"Z:\\no\\such\\zonkey-dict-user.txt");
    CHECK_EQ(TechDictionary::Count(), 1);                    // missing user file keeps the list
}

static void TestUserFileIsAdded(const wchar_t* bundledPath) {
    wchar_t dir[MAX_PATH], userPath[MAX_PATH];
    GetTempPathW(MAX_PATH, dir);
    GetTempFileNameW(dir, L"zk", 0, userPath);
    FILE* f = _wfopen(userPath, L"wb");
    CHECK_EQ(f != nullptr, true);
    if (!f) return;
    fputs("# personal words\r\nTenrieng\r\n", f);
    fclose(f);

    TechDictionary::LoadFromFile(bundledPath);
    int bundled = TechDictionary::Count();
    TechDictionary::AddFromFile(userPath);
    DeleteFileW(userPath);

    CHECK_EQ(TechDictionary::Count(), bundled + 1);
    CHECK_EQ(TechDictionary::Contains(L"tenrieng", 8), true);
    CHECK_EQ(TechDictionary::Contains(L"google", 6), true);   // bundled words still there
}

static void TestBundledFile(const wchar_t* path) {
    TechDictionary::LoadFromFile(path);
    CHECK_EQ(TechDictionary::Count() > 100, true);

    Cay::TelexEngine e;
    e.OnDictLookup = TechDictionary::Contains;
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
        std::string keys = w + " ";
        CHECK_EQ(Type(e, keys.c_str()), std::wstring(keys.begin(), keys.end()));
    }
    fclose(f);
}

static void TestUserFileIsCreatedOnce() {
    wchar_t dir[MAX_PATH];
    GetTempPathW(MAX_PATH, dir);
    std::wstring path = std::wstring(dir) + L"zonkey-test-user-dict.txt";
    DeleteFileW(path.c_str());

    TechDictionary::CreateUserFileIfMissing(path);
    CHECK_EQ(GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES, true);
    TechDictionary::LoadFromFile(path);
    CHECK_EQ(TechDictionary::Count(), 0);                    // only comments inside

    FILE* f = _wfopen(path.c_str(), L"ab");
    CHECK_EQ(f != nullptr, true);
    if (f) { fputs("myword\r\n", f); fclose(f); }
    TechDictionary::CreateUserFileIfMissing(path);           // must not overwrite
    TechDictionary::LoadFromFile(path);
    CHECK_EQ(TechDictionary::Contains(L"myword", 6), true);
    DeleteFileW(path.c_str());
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

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    TestCoreHook();
    TestLoader();
    TestUserFileIsCreatedOnce();
    TestShortcutIsCreated();
    if (argc > 1) { TestBundledFile(argv[1]); TestUserFileIsAdded(argv[1]); }
    else { printf("FAIL: pass the path of zonkey-dict.txt as the first argument\n"); g_failures++; }
    if (g_failures) { printf("%d check(s) failed\n", g_failures); return 1; }
    printf("all checks passed\n");
    return 0;
}
