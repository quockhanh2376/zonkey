// Test dùng chung Windows + macOS: engine Telex, từ điển gõ kỹ thuật, khôi phục từ tiếng Anh,
// tự sửa lỗi gõ, dấu câu. Không dùng API riêng của hệ điều hành.
// Dùng: zonkey-core-tests <zonkey-dict.txt> <english-words.txt>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#include "CayEngine.h"
#include "SpellFix.h"
#include "TechDictionary.h"

static std::wstring g_screen;
static int g_failures = 0;

static std::string Utf8(const std::wstring& w) {
    std::string s;
    for (wchar_t c : w) {
        unsigned long u = (unsigned long)c;
        if (u < 0x80) s += (char)u;
        else if (u < 0x800) { s += (char)(0xC0 | (u >> 6)); s += (char)(0x80 | (u & 0x3F)); }
        else if (u < 0x10000) { s += (char)(0xE0 | (u >> 12)); s += (char)(0x80 | ((u >> 6) & 0x3F)); s += (char)(0x80 | (u & 0x3F)); }
        else { s += (char)(0xF0 | (u >> 18)); s += (char)(0x80 | ((u >> 12) & 0x3F)); s += (char)(0x80 | ((u >> 6) & 0x3F)); s += (char)(0x80 | (u & 0x3F)); }
    }
    return s;
}

static void CheckEq(const std::wstring& actual, const std::wstring& expected, const char* expr, int line) {
    if (actual == expected) return;
    g_failures++;
    printf("FAIL line %d: %s\n  got      \"%s\"\n  expected \"%s\"\n", line, expr, Utf8(actual).c_str(), Utf8(expected).c_str());
}
static void CheckTrue(bool ok, const char* expr, int line) {
    if (ok) return;
    g_failures++;
    printf("FAIL line %d: %s\n", line, expr);
}
#define CHECK_EQ(actual, expected) CheckEq((actual), (expected), #actual, __LINE__)
#define CHECK(cond) CheckTrue((cond), #cond, __LINE__)

static void Inject(int backspaceCount, const wchar_t* text, int len) {
    while (backspaceCount-- > 0 && !g_screen.empty()) g_screen.pop_back();
    g_screen.append(text, (size_t)len);
}

// Gõ `keys` vào engine mới reset và trả về màn hình mô phỏng. Phím dấu câu đi vào đúng như trong app:
// không có ký tự, chỉ có cờ "kết thúc từ" (1), riêng dấu nháy đơn là 2.
static std::wstring Type(Cay::TelexEngine& eng, const char* keys) {
    eng.OnInjectText = Inject;
    eng.ResetFull();
    g_screen.clear();
    for (const char* p = keys; *p; ++p) {
        char c = *p;
        Cay::KeyEvent e;
        e.character = (c == '\b' || c == '\x01') ? 0 : (wchar_t)c;   // \x01 = phím Shift
        if (c == '\'') { e.character = 0; e.boundary = 2; }
        else if (c && strchr(".,;:!?()[]{}<>\"/\\|-_=+`~@#$%^&*", c)) { e.character = 0; e.boundary = 1; }
        if (c == ' ') e.keyCode = Cay::KeyCode::Space;
        else if (c == '\b') e.keyCode = Cay::KeyCode::Backspace;
        else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) e.keyCode = (Cay::KeyCode)(c & ~0x20);
        else if (c == '\x01') e.keyCode = Cay::KeyCode::Shift;
        else e.keyCode = Cay::KeyCode::Unknown;
        eng.OnKeyDown(e);
        if (!e.handled && c != '\x01') {
            if (c == '\b') { if (!g_screen.empty()) g_screen.pop_back(); }
            else g_screen.push_back((wchar_t)c);
        }
    }
    return g_screen;
}

// Màn hình sau từng phím (gõ lại từ đầu cho mỗi đoạn đầu), nối bằng |.
static std::wstring TypeTrace(Cay::TelexEngine& eng, const char* keys) {
    std::wstring out;
    std::string prefix;
    for (const char* p = keys; *p; ++p) {
        prefix += *p;
        if (!out.empty()) out += L'|';
        out += Type(eng, prefix.c_str());
    }
    return out;
}

static std::wstring W(const char* ascii) { return std::wstring(ascii, ascii + strlen(ascii)); }

static std::string ReadFile(const char* path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static void WireApp(Cay::TelexEngine& e) {            // giống cách app nối engine
    e.OnDictLookup = TechDictionary::Contains;
    e.OnSpellFix = SpellFix::Lookup;
    e.OnEnglishWord = SpellFix::IsWordLookup;
    e.OnContextLookup = TechDictionary::ContainsPair;
    e.OnMeaninglessLookup = TechDictionary::IsMeaningless;
}

static void TestData() {
    CHECK(TechDictionary::Count() > 1500);
    CHECK(SpellFix::Count() > 60000);
    CHECK(TechDictionary::Contains(L"google", 6));
    CHECK(!TechDictionary::Contains(L"barn", 4));       // "barn" gõ ra chữ Việt "bản"
}

static void TestEnglish() {
    Cay::TelexEngine e; WireApp(e);
    CHECK_EQ(Type(e, "sure "), L"sure ");                // trước đây ra "sủe"
    CHECK_EQ(Type(e, "sure."), L"sure.");                // dấu câu cũng kết thúc từ
    CHECK_EQ(Type(e, "saw "), L"saw ");                  // trước đây ra "să"
    CHECK_EQ(Type(e, "Saw, SAW, Sure "), L"Saw, SAW, Sure ");
    CHECK_EQ(Type(e, "need keep book week "), L"need keep book week ");
    CHECK_EQ(Type(e, "affair arrest assess "), L"affair arrest assess ");
    CHECK_EQ(Type(e, "(sure) \"saw\" "), L"(sure) \"saw\" ");
    CHECK_EQ(Type(e, "best this there "), L"best this there ");   // tiếng Anh thắng theo từ điển
    CHECK_EQ(Type(e, "meeting meetings Meeting. "), L"meeting meetings Meeting. ");
    CHECK_EQ(Type(e, "Meeting "), L"Meeting ");
    // Cách B: nhận từ ngay khi đang gõ, chưa cần dấu cách
    CHECK_EQ(Type(e, "meeting"), L"meeting");
    CHECK_EQ(Type(e, "Meeting"), L"Meeting");
    CHECK_EQ(Type(e, "sure"), L"sure");
    CHECK_EQ(Type(e, "kubectl"), L"kubectl");
    CHECK_EQ(Type(e, "meeting"), L"meetin");                 // Backspace xoá đúng một phím gốc
    CHECK_EQ(Type(e, "meetingg "), L"meeting ");
    CHECK_EQ(Type(e, "meetings "), L"meetings ");
    CHECK_EQ(Type(e, "meetin"), L"meetin");             // nguyên âm sau phụ âm cuối t: không thể là chữ Việt
    CHECK_EQ(Type(e, "barn"), L"bản");                    // chữ Việt hợp lệ không bị đổi
    CHECK_EQ(Type(e, "vieetj"), L"việt");
    CHECK_EQ(Type(e, "MEETING "), L"MEETING ");
    e.allowExtraInitials = true;                                 // cấu hình thật của người dùng
    CHECK_EQ(Type(e, "meeting "), L"meeting ");
    CHECK_EQ(Type(e, "cuoocj hopj meeting "), L"cuộc họp meeting ");
    e.allowExtraInitials = false;
    CHECK_EQ(Type(e, "been "), L"bên ");                          // trả lại chữ Việt "bên"
    CHECK_EQ(Type(e, "phair, been. "), L"phải, bên. ");
    CHECK_EQ(Type(e, "anh sex ddi "), L"anh sẽ đi ");                // trả lại chữ Việt "sẽ"
    CHECK_EQ(Type(e, "Sex."), L"Sẽ.");
    // 119 từ trùng phím đã duyệt: ra chữ Việt
    CHECK_EQ(Type(e, "mays bans toots queen its car "), L"máy bán tốt quên ít cả ");
    CHECK_EQ(Type(e, "tows coo boos seeps own six "), L"tớ cô bố sếp ơn sĩ ");
    CHECK_EQ(Type(e, "chair chef buns "), L"chải chè bún ");
    CHECK_EQ(Type(e, "keeps bus low "), L"keeps bus low ");      // từ đã duyệt giữ tiếng Anh
    // Đợt 2 (bỏ dấu giữa từ): max -> mã, hast -> hát; rust, list, host giữ tiếng Anh
    CHECK_EQ(Type(e, "max hast mast "), L"mã hát mát ");
    CHECK_EQ(Type(e, "rust list host "), L"rust list host ");
    // Đợt 3: chữ Việt hiếm trả về tiếng Anh; chữ đời thường giữ chữ Việt
    CHECK_EQ(Type(e, "sees guts cheer taps "), L"sees guts cheer taps ");
    CHECK_EQ(Type(e, "buns rats nor "), L"bún rát nỏ ");
    // Bổ sung từ New.txt
    CHECK_EQ(Type(e, "assignee handover hardcode param stdout cgroup redact "),
             L"assignee handover hardcode param stdout cgroup redact ");
    CHECK_EQ(Type(e, "xero ufw as docs "), L"xero ufw á dóc ");   // đợt 4: as, docs giữ chữ Việt
    // Windows 11, macOS
    CHECK_EQ(Type(e, "taskbar esc airplay defrag iterm installer toast "),
             L"taskbar esc airplay defrag iterm installer toast ");
    CHECK_EQ(Type(e, "taskview bootcamp workgroup favourite entra intune spooler caffeinate touchid faceid lusrmgr "),
             L"taskview bootcamp workgroup favourite entra intune spooler caffeinate touchid faceid lusrmgr ");
    CHECK_EQ(Type(e, "desktop finder spotlight "), L"desktop finder spotlight ");
    CHECK_EQ(Type(e, "teens lisa teen "), L"teens lisa tên ");   // tến, lía vô nghĩa: luôn tiếng Anh; teen vẫn ra tên
    const char* contractions[] = { "couldn't", "wouldn't", "shouldn't", "doesn't", "hasn't", "wasn't", "isn't",
                                   "aren't", "didn't", "don't", "can't", "it's", "that's", "let's", "where's" };
    for (const char* w : contractions) {
        std::string keys = std::string(w) + " ";
        CHECK_EQ(Type(e, keys.c_str()), W(keys.c_str()));
    }
}

static void TestFinance() {
    Cay::TelexEngine e; WireApp(e);
    CHECK_EQ(Type(e, "accrual ledger depreciation ebitda capex cogs vat "),
             L"accrual ledger depreciation ebitda capex cogs vat ");     // đã đúng nhờ danh sách tiếng Anh
    CHECK_EQ(Type(e, "cashflow chargeback deferral gaap ifrs issuer irr "),
             L"cashflow chargeback deferral gaap ifrs issuer irr ");    // nhóm tài chính trong từ điển
    CHECK_EQ(Type(e, "payables receivables financials IFRS. "), L"payables receivables financials IFRS. ");
    CHECK_EQ(Type(e, "eps ar "), L"ép ả ");                              // anh chọn giữ chữ Việt
}

static void TestVietnamese() {
    Cay::TelexEngine e; WireApp(e);
    CHECK_EQ(Type(e, "hoom qua tooi mowis download 1 app tuwf google "), L"hôm qua tôi mới download 1 app từ google ");
    CHECK_EQ(Type(e, "tieesng vieetj "), L"tiếng việt ");
    CHECK_EQ(Type(e, "kyx thuaajt "), L"kỹ thuật ");      // dấu gõ trước phụ âm cuối
    CHECK_EQ(Type(e, "tuaafn luaajt muoosn "), L"tuần luật muốn ");
    CHECK_EQ(Type(e, "cacs barn release sau luoon cos cacs tuwf nayf "), L"các bản release sau luôn có các từ này ");
    CHECK_EQ(Type(e, "ddaay "), L"đây ");
    CHECK_EQ(Type(e, "Em dungf Python vowis FastAPI ddeer vieets backend."),
             L"Em dùng Python với FastAPI để viết backend.");
}

static void TestRequiredWords() {
    static const char* const required[] = {
        "research", "resource", "review" };
    Cay::TelexEngine e; WireApp(e);
    for (const char* w : required) {
        std::wstring ww = W(w);
        CHECK(TechDictionary::Contains(ww.c_str(), (int)ww.size()));
        CHECK_EQ(Type(e, (std::string(w) + " ").c_str()), ww + L" ");
        CHECK_EQ(Type(e, (std::string(w) + ".").c_str()), ww + L".");
        CHECK_EQ(Type(e, ("(" + std::string(w) + ")").c_str()), L"(" + ww + L")");
    }
}

static void TestSpellFix() {
    Cay::TelexEngine e; WireApp(e);
    CHECK_EQ(Type(e, "conect "), L"connect ");
    CHECK_EQ(Type(e, "Conect "), L"Connect ");
    CHECK_EQ(Type(e, "conect \b"), L"conect");            // Backspace ngay sau: hoàn tác
    CHECK_EQ(Type(e, "please conect."), L"please connect.");
    CHECK_EQ(Type(e, "myVarr "), L"myVarr ");              // camelCase để nguyên
    CHECK_EQ(Type(e, "kubectl "), L"kubectl ");            // từ điển kỹ thuật thắng
    CHECK_EQ(Type(e, "trong theo thanh nhanh "), L"trong theo thanh nhanh ");
    // Chính tả Anh–Anh không bị đổi sang Anh–Mỹ
    CHECK_EQ(Type(e, "colour honour realise recognised organisation theatre kilometres "),
             L"colour honour realise recognised organisation theatre kilometres ");
    CHECK_EQ(Type(e, "travelled cancelled marvellous judgement learnt neighbourhood defence catalogue "),
             L"travelled cancelled marvellous judgement learnt neighbourhood defence catalogue ");
    // Văn nói bỏ g: comin không thành coin
    CHECK_EQ(Type(e, "comin tryin sayin makin takin "), L"comin tryin sayin makin takin ");
    CHECK_EQ(Type(e, "recieve untill "), L"receive until ");          // lỗi gõ thật vẫn sửa
    // Viết tắt không gõ dấu nháy: wasnt không thành want
    CHECK_EQ(Type(e, "wasnt didnt arent havent hasnt theyre "), L"wasnt didnt arent havent hasnt theyre ");
    CHECK_EQ(Type(e, "dont cant isnt doesnt youre "), L"dont cant isnt doesnt youre ");
    // Từ thân mật, văn nói
    CHECK_EQ(Type(e, "anyways aunty cutie homie hubby thingy yikes gramps shoulda meself moustache fulfil "),
             L"anyways aunty cutie homie hubby thingy yikes gramps shoulda meself moustache fulfil ");
    CHECK(SpellFix::IsWord(L"colour") && !SpellFix::IsWord(L"colur"));
    e.OnSpellFix = nullptr;
    CHECK_EQ(Type(e, "conect "), L"conect ");
}

static void TestUserDictionary() {
    Cay::TelexEngine e; WireApp(e);
    TechDictionary::ApplyUserText("# mine\r\n-best\r\nmycompany\r\n");
    CHECK(!TechDictionary::Contains(L"best", 4));
    CHECK(TechDictionary::Contains(L"mycompany", 9));
    CHECK_EQ(Type(e, "mycompany "), L"mycompany ");
}

static void TestExtraInitials() {
    Cay::TelexEngine e; WireApp(e);
    CHECK(!e.allowExtraInitials);
    e.allowExtraInitials = true;
    CHECK_EQ(Type(e, "zui zer "), L"zui zẻ ");
    CHECK_EQ(Type(e, "jowf "), L"jờ ");
    // f, j, w, z chỉ là kiểu gõ tắt: thua từ tiếng Anh thật (trước đây farm -> fảm, first -> fít)
    CHECK_EQ(Type(e, "farm first just was were zero west "), L"farm first just was were zero west ");
    CHECK_EQ(Type(e, "farm"), L"farm");                                   // đúng ngay khi đang gõ
    CHECK_EQ(Type(e, "zui zer phair "), L"zui zẻ phải ");
}

// Chữ hoa sau chữ thường trong cùng một từ (camelCase) luôn là tiếng Anh: không phím nào sau đó còn là phím Telex.
static void TestCamelCase() {
    Cay::TelexEngine e; WireApp(e);
    CHECK_EQ(Type(e, "useState "), L"useState ");          // trước đây ueState: S bị coi là gõ lại dấu sắc
    CHECK_EQ(Type(e, "useEffect "), L"useEffect ");        // trước đây ueEfect
    CHECK_EQ(Type(e, "useState"), L"useState");            // đúng ngay khi đang gõ
    CHECK_EQ(Type(e, "useState(0)"), L"useState(0)");
    CHECK_EQ(Type(e, "useMemo useRef useContext useCallback "), L"useMemo useRef useContext useCallback ");
    CHECK_EQ(Type(e, "SunAndMoon sunandmoon iPhone getUser "), L"SunAndMoon sunandmoon iPhone getUser ");
    CHECK_EQ(Type(e, "khoai moon moon hojc "), L"khoai môn môn học ");
    CHECK_EQ(Type(e, "TOOI DDI HOJC Tooi "), L"TÔI ĐI HỌC Tôi ");   // viết hoa cả từ hay chữ đầu vẫn là tiếng Việt
}

// Gõ hai lần cùng một phím dấu ở cuối từ là thoát ra tiếng Anh, bỏ phím gõ đôi.
static void TestDoubleToneEscape() {
    Cay::TelexEngine e; WireApp(e);
    CHECK_EQ(Type(e, "as is us or bar car "), L"á í ú or bả cả ");                 // gõ một phím: chữ Việt (ỏ vô nghĩa nên ra or)
    CHECK_EQ(Type(e, "ass iss uss orr barr carr "), L"as is us or bar car ");      // gõ đôi: tiếng Anh
    CHECK_EQ(Type(e, "Ass "), L"As ");
    CHECK_EQ(Type(e, "ass."), L"as.");
    CHECK_EQ(Type(e, "beerr rooff deerr loopss "), L"beer roof deer loops ");      // trước đây bêr, rôf, dêr
    // Từ tiếng Anh thật tận cùng ss/ff dùng nhiều hơn bản bỏ bớt một chữ: giữ nguyên
    CHECK_EQ(Type(e, "pass boss mass moss miss less kiss staff stuff off "),
             L"pass boss mass moss miss less kiss staff stuff off ");
    CHECK_EQ(Type(e, "offer issue coffee assert assign "), L"offer issue coffee assert assign ");
    CHECK_EQ(Type(e, "oss aff iff "), L"os af if ");                               // như cũ
    CHECK_EQ(Type(e, "ass"), L"ass");                                              // chỉ đổi khi hết từ
    CHECK_EQ(Type(e, "cvss vss mrr bss "), L"cvss vss mrr bss ");                  // viết tắt không nguyên âm: để nguyên
}

// Khi phím gõ không thể còn là chữ Việt (taskb), phần còn lại của từ không bị biến đổi nữa.
static void TestImpossibleSyllable() {
    Cay::TelexEngine e; WireApp(e);
    CHECK_EQ(Type(e, "tas "), L"tá ");
    CHECK_EQ(TypeTrace(e, "taskbar"), L"t|ta|tá|task|taskb|taskba|taskbar");   // trước đây chớp "tấkb"
    CHECK_EQ(Type(e, "taskbar desktop baskets "), L"taskbar desktop baskets ");
    CHECK_EQ(Type(e, "garageband arkham doraemon "), L"garageband arkham doraemon ");   // không mất chữ
    CHECK_EQ(Type(e, "ddoola ddag "), L"đôla đag ");          // dd đầu từ là ý gõ chữ Việt: giữ như cũ
    CHECK_EQ(Type(e, "muaf tuongw nguyeenx thuowngf ddoongf "), L"mùa tương nguyễn thường đồng ");   // phím dấu, w gõ sau vẫn được
}

static void TestPreviousWord() {
    { Cay::TelexEngine d; WireApp(d);                              // Shift giữa từ không cắt từ
      CHECK_EQ(Type(d, "Dev\x01Ops "), L"DevOps ");
      CHECK_EQ(Type(d, "use\x01State "), L"useState "); }
    Cay::TelexEngine e; WireApp(e);
    CHECK_EQ(Type(e, "tuooir teen "), L"tuổi teen ");                // cặp "tuổi teen" trong từ điển
    CHECK_EQ(Type(e, "teen tuooir "), L"tên tuổi ");                 // chỉ xét chữ đứng trước
    CHECK_EQ(Type(e, "hoj teen "), L"họ tên ");
    CHECK_EQ(Type(e, "have been been "), L"have been bên ");         // chữ trước của been thứ hai là been
    CHECK_EQ(Type(e, "it is this is "), L"it is this is ");
    TechDictionary::ApplyUserText("baf teen\n");
    CHECK_EQ(Type(e, "baf teen "), L"bà teen ");                     // khớp cả phím đã gõ của chữ trước
    TechDictionary::ApplyUserText("- baf teen\n");
    CHECK_EQ(Type(e, "It \x01Is "), L"It Is ");                      // chữ hoa, Shift giữa hai từ
    CHECK_EQ(Type(e, "has been had been "), L"has been had been ");
    CHECK_EQ(Type(e, "been nayf been kia veef been been aays been anh "), L"bên này bên kia về bên bên ấy bên anh ");
    CHECK_EQ(Type(e, "as soon as "), L"á soon as ");                // chữ đã gõ không bị sửa ngược
    CHECK_EQ(Type(e, "is "), L"í ");
    CHECK_EQ(Type(e, "such as."), L"such as.");                      // từ thứ hai kết thúc bằng dấu câu
    CHECK_EQ(Type(e, "it  is "), L"it  í ");                         // hai dấu cách: mất ngữ cảnh
    CHECK_EQ(Type(e, "it, is "), L"it, í ");                         // dấu câu: mất ngữ cảnh
    CHECK_EQ(Type(e, "tuooir x\bteen "), L"tuổi tên ");               // Backspace: mất ngữ cảnh
    TechDictionary::ApplyUserText("- tuổi teen\nHọ teen\n");
    CHECK_EQ(Type(e, "tuooir teen hoj teen "), L"tuổi tên họ teen "); // người dùng bỏ/thêm cặp
    TechDictionary::ApplyUserText("tuổi teen\n- họ teen\n");
    CHECK_EQ(Type(e, "hoj teen "), L"họ tên ");
}

static void TestWildcardPair() {
    Cay::TelexEngine e; WireApp(e);
    // "the *": mọi từ đứng sau the, your, his, her, their, our, this, these, those là tiếng Anh
    CHECK_EQ(Type(e, "the last the queen his hair their own "), L"the last the queen his hair their own ");
    CHECK_EQ(Type(e, "The Moon "), L"The Moon ");
    CHECK_EQ(Type(e, "Traf My Nguyeenx "), L"Trà My Nguyễn ");          // my không có trong luật (tên Trà My)
    CHECK_EQ(Type(e, "thej car "), L"thẹ cả ");                          // chữ trước phải hiện đúng "the"
    CHECK_EQ(Type(e, "car "), L"cả ");
    TechDictionary::ApplyUserText("- the *\n");
    CHECK_EQ(Type(e, "the car "), L"the cả ");
    TechDictionary::ApplyUserText("the *\n");
    CHECK_EQ(Type(e, "gus luis doris aya "), L"gus luis doris aya ");     // gú lúi dói ây: chữ vô nghĩa
}

static void TestUppercaseHook() {
    Cay::TelexEngine e; WireApp(e);
    // Chữ hoa có dấu thanh rồi gõ w: trước đây cả chữ biến mất (ASW ra rỗng)
    CHECK_EQ(Type(e, "ASW Asw OSW USW "), L"Ắ Ắ Ớ Ứ ");
    CHECK_EQ(Type(e, "TRUOWNGF DDUWOWCJ Muwowfi "), L"TRƯỜNG ĐƯỢC Mười ");
    CHECK_EQ(Type(e, "HUWOWSNG huwowsng "), L"HƯỚNG hướng ");
}

static void TestMeaningless() {
    Cay::TelexEngine e; WireApp(e);
    CHECK_EQ(Type(e, "ops ex isn or "), L"ops ex isn or ");             // óp ẽ ín ỏ: chữ Việt vô nghĩa
    CHECK_EQ(Type(e, "ops."), L"ops.");                                  // dấu câu cũng vậy
    CHECK_EQ(Type(e, "thats rowan "), L"thats rowan ");                  // không tự sửa lỗi gõ thành that, roan
    CHECK_EQ(TypeTrace(e, "nawm "), L"n|na|nă|năm|năm ");                // chỉ xét khi hết từ: nă của năm không nháy
    CHECK_EQ(TypeTrace(e, "ops "), L"o|op|óp|ops ");
    CHECK_EQ(Type(e, "buns raj usa oops "), L"bún rạ úa ốp ");            // chữ có nghĩa: giữ tiếng Việt
    CHECK_EQ(Type(e, "Ops "), L"Ops ");                                  // chữ hoa
    TechDictionary::ApplyUserText("ốp\n- óp\n");                         // người dùng thêm/bỏ chữ vô nghĩa
    CHECK_EQ(Type(e, "oops ops "), L"oops óp ");
    TechDictionary::ApplyUserText("- ốp\nóp\n");
    CHECK_EQ(Type(e, "oops ops "), L"ốp ops ");
}

int main(int argc, char** argv) {
    if (argc < 3) { printf("usage: zonkey-core-tests <zonkey-dict.txt> <english-words.txt>\n"); return 2; }
    std::string dict = ReadFile(argv[1]), words = ReadFile(argv[2]);
    if (dict.empty() || words.empty()) { printf("FAIL: cannot read the data files\n"); return 2; }
    TechDictionary::LoadFromText(dict);
    SpellFix::LoadFromText(words);

    TestData();
    TestEnglish();
    TestVietnamese();
    TestFinance();
    TestRequiredWords();
    TestSpellFix();
    TestExtraInitials();
    TestCamelCase();
    TestDoubleToneEscape();
    TestImpossibleSyllable();
    TestPreviousWord();
    TestWildcardPair();
    TestUppercaseHook();
    TestMeaningless();
    // TestUserDictionary đổi từ điển nên chạy cuối
    TestUserDictionary();

    if (g_failures) { printf("%d check(s) failed\n", g_failures); return 1; }
    printf("all checks passed\n");
    return 0;
}
