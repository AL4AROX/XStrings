// =============================================================================
//  XStrings - fork mejorado de bstrings (Eric Zimmerman) | SS - Roxii
//  https://github.com/al4arox
//
//  Compilar (MSVC):   cl /O2 /std:c++17 /EHsc /utf-8 XStrings.cpp /Fe:XStrings.exe
//  Compilar (MinGW):  g++ -O2 -std=c++17 -static XStrings.cpp -o XStrings.exe
// =============================================================================
#define _CRT_SECURE_NO_WARNINGS
#include <algorithm>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <regex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
  #define WIN32_LEAN_AND_MEAN
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
  #include <shellapi.h>
  #ifdef _MSC_VER
    #pragma comment(lib, "shell32.lib")
  #endif
#else
  #include <unistd.h>
#endif

namespace fs = std::filesystem;

static const char*  VERSION     = "1.0.0";
static const size_t CAP_STR     = 1u << 20;  // strings > 1 MB se parten en trozos
static const size_t MAX_RX_LEN  = 4096;      // regex solo sobre los primeros 4096 chars (evita stack overflow de std::regex)

// ============================ COLORES (editables) ============================
enum class Color { Gray, White, Green, Cyan, Yellow, Red, Magenta, DarkGray };

static const Color C_TITLE  = Color::Green;     // "XStrings version x.y.z"
static const Color C_LABEL  = Color::Cyan;      // "Author:", "Command line:", ...
static const Color C_HIT    = Color::Yellow;    // parte de la string que coincide con el filtro
static const Color C_OFFSET = Color::DarkGray;  // offset (--off)
static const Color C_FILE   = Color::Cyan;      // cabecera de archivo (-d)
static const Color C_OK     = Color::Green;     // resumen final
static const Color C_ERR    = Color::Red;       // errores
static const Color C_STAT   = Color::Magenta;   // estadisticas (-s)

static bool g_color = false;
#ifdef _WIN32
static HANDLE g_hOut = nullptr;
static WORD   g_origAttr = 7;
static WORD winAttr(Color c) {
    const WORD R = FOREGROUND_RED, G = FOREGROUND_GREEN, B = FOREGROUND_BLUE, I = FOREGROUND_INTENSITY;
    WORD f = R | G | B;
    switch (c) {
        case Color::Gray:     f = R | G | B; break;
        case Color::White:    f = R | G | B | I; break;
        case Color::Green:    f = G | I; break;
        case Color::Cyan:     f = G | B | I; break;
        case Color::Yellow:   f = R | G | I; break;
        case Color::Red:      f = R | I; break;
        case Color::Magenta:  f = R | B | I; break;
        case Color::DarkGray: f = I; break;
    }
    return (WORD)((g_origAttr & 0xF0) | f);
}
#else
static const char* ansi(Color c) {
    switch (c) {
        case Color::Gray: return "37";   case Color::White: return "97";
        case Color::Green: return "92";  case Color::Cyan: return "96";
        case Color::Yellow: return "93"; case Color::Red: return "91";
        case Color::Magenta: return "95"; case Color::DarkGray: return "90";
    }
    return "37";
}
#endif

static void initConsole(bool noColor) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    g_hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO i;
    if (GetConsoleScreenBufferInfo(g_hOut, &i)) { g_origAttr = i.wAttributes; g_color = !noColor; }
#else
    g_color = !noColor && isatty(1);
#endif
}
static void cset(Color c) {
    if (!g_color) return;
    fflush(stdout);
#ifdef _WIN32
    SetConsoleTextAttribute(g_hOut, winAttr(c));
#else
    printf("\033[%sm", ansi(c));
#endif
}
static void creset() {
    if (!g_color) return;
    fflush(stdout);
#ifdef _WIN32
    SetConsoleTextAttribute(g_hOut, g_origAttr);
#else
    fputs("\033[0m", stdout);
#endif
}
static void cprint(Color c, const std::string& s) { cset(c); fputs(s.c_str(), stdout); creset(); }
static void kv(const std::string& label, const std::string& value) { cprint(C_LABEL, label); fputs((value + "\n").c_str(), stdout); }

static std::string fmt(const char* f, ...) {
    char b[512]; va_list ap; va_start(ap, f); vsnprintf(b, sizeof b, f, ap); va_end(ap); return b;
}

// ============================ utilidades ============================
static std::string lowerA(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32); return s; }

static std::string toUtf8(const fs::path& p) {
#ifdef _WIN32
    const std::wstring w = p.wstring();
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
#else
    return p.string();
#endif
}
static fs::path fromUtf8(const std::string& s) {
#ifdef _WIN32
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return fs::path(w);
#else
    return fs::path(s);
#endif
}

static std::vector<std::string> getArgs(int argc, char** argv) {
    std::vector<std::string> v;
#ifdef _WIN32
    (void)argc; (void)argv;
    int n = 0;
    LPWSTR* w = CommandLineToArgvW(GetCommandLineW(), &n);
    for (int i = 0; i < n; ++i) v.push_back(toUtf8(fs::path(std::wstring(w[i]))));
    LocalFree(w);
#else
    for (int i = 0; i < argc; ++i) v.push_back(argv[i]);
#endif
    return v;
}

static bool parseU64(const std::string& s, uint64_t& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    int base = (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) ? 16 : 10;
    unsigned long long v = strtoull(s.c_str(), &end, base);
    if (!end || *end) return false;
    out = v; return true;
}

static bool readLines(const std::string& path, std::vector<std::string>& out) {
    std::ifstream in(fromUtf8(path));
    if (!in) return false;
    std::string l;
    while (std::getline(in, l)) {
        while (!l.empty() && (l.back() == '\r' || l.back() == '\n')) l.pop_back();
        if (l.empty() || l[0] == '#') continue;   // vacias y comentarios
        out.push_back(l);
    }
    return true;
}

static bool wild(const char* p, const char* s) {   // * y ? (sin distinguir mayusculas)
    const char *star = nullptr, *ss = s;
    auto lc = [](char c) { return (char)((c >= 'A' && c <= 'Z') ? c + 32 : c); };
    while (*s) {
        if (*p == '?' || lc(*p) == lc(*s)) { ++p; ++s; }
        else if (*p == '*') { star = p++; ss = s; }
        else if (star) { p = star + 1; s = ++ss; }
        else return false;
    }
    while (*p == '*') ++p;
    return !*p;
}
static bool maskMatch(const std::string& name, const std::string& masks) {
    size_t i = 0;
    while (i <= masks.size()) {
        size_t j = masks.find_first_of(";,", i);
        if (j == std::string::npos) j = masks.size();
        std::string m = masks.substr(i, j - i);
        if (!m.empty() && wild(m.c_str(), name.c_str())) return true;
        i = j + 1;
    }
    return false;
}

// ============================ patrones integrados (-p) ============================
struct BuiltIn { const char* name; const char* desc; const char* rx; bool cs; };
static const BuiltIn BUILTINS[] = {
    {"ipv4",      "IPv4 addresses",
     R"RX(\b(?:(?:25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9]?[0-9])\.){3}(?:25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9]?[0-9])\b)RX", false},
    {"ipv6",      "IPv6 addresses",
     R"RX(\b(?:[0-9A-Fa-f]{1,4}:){7}[0-9A-Fa-f]{1,4}\b|\b(?:[0-9A-Fa-f]{1,4}:){1,6}:(?:[0-9A-Fa-f]{1,4}(?::[0-9A-Fa-f]{1,4}){0,5})?)RX", false},
    {"mac",       "MAC addresses",
     R"RX(\b(?:[0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}\b)RX", false},
    {"email",     "Email addresses",
     R"RX(\b[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}\b)RX", false},
    {"url",       "URLs (http, https, ftp, ws, wss)",
     R"RX(\b(?:https?|ftp|wss?)://[^\s"'<>\\]+)RX", false},
    {"domain",    "Domain names (common TLDs)",
     R"RX(\b(?:[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?\.)+(?:com|net|org|io|gg|xyz|ru|cn|es|de|me|co|info|biz|club|top|site|online|dev|app|cc|tv|to|ly|cloud|shop|store)\b)RX", false},
    {"discord",   "Discord webhooks and invites",
     R"RX(discord(?:app)?\.com/api/webhooks/[0-9]+/[A-Za-z0-9_-]+|discord\.gg/[A-Za-z0-9-]+)RX", false},
    {"guid",      "GUIDs",
     R"RX(\b[0-9A-Fa-f]{8}-(?:[0-9A-Fa-f]{4}-){3}[0-9A-Fa-f]{12}\b)RX", false},
    {"hash",      "MD5 / SHA1 / SHA256 hex hashes",
     R"RX(\b(?:[0-9A-Fa-f]{64}|[0-9A-Fa-f]{40}|[0-9A-Fa-f]{32})\b)RX", false},
    {"path",      "Windows paths (C:\\... and \\\\server\\...)",
     R"RX((?:\b[A-Za-z]:|\\\\[A-Za-z0-9_.$-]+)\\[^:*?"<>|\r\n]+)RX", false},
    {"ntpath",    "NT device paths (\\Device\\HarddiskVolumeN\\...), also .reg-escaped (\\\\Device\\\\...)",
     R"RX(\\{1,2}Device\\{1,2}HarddiskVolume[0-9]+\\{1,2}[^:*?"<>|\r\n]+)RX", false},
    {"registry",  "Registry keys (HKLM\\..., HKEY_..., \\REGISTRY\\...)",
     R"RX((?:\bHKEY_[A-Za-z_]+|\bHK(?:LM|CU|CR|U|CC)|\\REGISTRY\\(?:MACHINE|USER))\\[^\r\n]+)RX", false},
    {"exe",       "Executable/script names and paths (exe, dll, sys, bat, cmd, ps1, vbs, jar, scr, msi, lnk, pf)",
     R"RX([A-Za-z0-9_.\\:$-]+\.(?:exe|dll|sys|bat|cmd|ps1|vbs|jar|scr|msi|lnk|pf)\b)RX", false},
    {"timestamp", "ISO timestamps (YYYY-MM-DD HH:MM:SS)",
     R"RX(\b[0-9]{4}-[0-9]{2}-[0-9]{2}[T ][0-9]{2}:[0-9]{2}:[0-9]{2})RX", false},
    {"base64",    "Base64 blobs (32+ chars)",
     R"RX((?:[A-Za-z0-9+/]{4}){8,}(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=)?)RX", true},
    {"btc",       "Bitcoin addresses",
     R"RX(\b(?:[13][a-km-zA-HJ-NP-Z1-9]{25,34}|bc1[a-z0-9]{25,59})\b)RX", true},
};
static const BuiltIn* findBuiltin(const std::string& n) {
    const std::string l = lowerA(n);
    for (const auto& b : BUILTINS) if (l == b.name) return &b;
    return nullptr;
}

// ============================ opciones ============================
struct Opts {
    std::string file, dir, outTxt, csvPath, mask = "*";
    int  minLen = 3, maxLen = 0, chunkMB = 16;
    bool onlyAscii = false, onlyUni = false, quiet = false, stats = false, listPatterns = false, help = false;
    bool showOff = false, ro = false, cs = false, andMode = false, clean = false, unique = false;
    bool sortAlpha = false, sortLen = false, noColor = false, csvRaw = false, version = false;
    uint64_t from = 0, to = UINT64_MAX, top = 0;
    std::vector<std::string> ls, lr, fsFiles, frFiles, xs, xr;
};

static bool parseArgs(const std::vector<std::string>& a, Opts& o, std::string& err) {
    for (size_t i = 1; i < a.size(); ++i) {
        std::string k = a[i], v;
        bool inl = false;
        if (k.size() > 2 && k[0] == '-' && k[1] == '-') {
            auto eq = k.find('=');
            if (eq != std::string::npos) { v = k.substr(eq + 1); k = k.substr(0, eq); inl = true; }
        }
        auto needStr = [&](std::string& out) -> bool {
            if (inl) { out = v; return true; }
            if (i + 1 >= a.size()) { err = "Missing value for " + k; return false; }
            out = a[++i]; return true;
        };
        auto needNum = [&](uint64_t& out) -> bool {
            std::string s;
            if (!needStr(s)) return false;
            if (!parseU64(s, out)) { err = "Invalid number for " + k + ": " + s; return false; }
            return true;
        };
        auto addStr = [&](std::vector<std::string>& vec) -> bool {
            std::string s;
            if (!needStr(s)) return false;
            vec.push_back(s); return true;
        };
        uint64_t n = 0;
        if      (k == "-f")  { if (!needStr(o.file)) return false; }
        else if (k == "-d")  { if (!needStr(o.dir)) return false; }
        else if (k == "-o")  { if (!needStr(o.outTxt)) return false; }
        else if (k == "--csv") { if (!needStr(o.csvPath)) return false; }
        else if (k == "-m")  { if (!needNum(n)) return false; o.minLen = (int)n; }
        else if (k == "-x")  { if (!needNum(n)) return false; o.maxLen = (int)n; }
        else if (k == "-b")  { if (!needNum(n)) return false; o.chunkMB = (int)n; }
        else if (k == "--from") { if (!needNum(o.from)) return false; }
        else if (k == "--to")   { if (!needNum(o.to)) return false; }
        else if (k == "--top")  { if (!needNum(o.top)) return false; }
        else if (k == "--mask") { if (!needStr(o.mask)) return false; }
        else if (k == "--ls") { if (!addStr(o.ls)) return false; }
        else if (k == "--lr") { if (!addStr(o.lr)) return false; }
        else if (k == "--fs") { if (!addStr(o.fsFiles)) return false; }
        else if (k == "--fr") { if (!addStr(o.frFiles)) return false; }
        else if (k == "--xs") { if (!addStr(o.xs)) return false; }
        else if (k == "--xr") { if (!addStr(o.xr)) return false; }
        else if (k == "-a")  o.onlyAscii = true;
        else if (k == "-u")  o.onlyUni = true;
        else if (k == "-q")  o.quiet = true;
        else if (k == "-s")  o.stats = true;
        else if (k == "-p")  o.listPatterns = true;
        else if (k == "-U" || k == "--unique") o.unique = true;
        else if (k == "--ro")    o.ro = true;
        else if (k == "--off")   o.showOff = true;
        else if (k == "--cs")    o.cs = true;
        else if (k == "--and")   o.andMode = true;
        else if (k == "--clean") o.clean = true;
        else if (k == "--sa")    o.sortAlpha = true;
        else if (k == "--sl")    o.sortLen = true;
        else if (k == "--nocolor") o.noColor = true;
        else if (k == "--csv-raw") o.csvRaw = true;
        else if (k == "--version") o.version = true;
        else if (k == "-h" || k == "-?" || k == "--help") o.help = true;
        else { err = "Unknown option: " + a[i]; return false; }
    }
    if (o.minLen < 1)                       { err = "-m must be >= 1"; return false; }
    if (o.maxLen < 0)                       { err = "-x must be >= 0"; return false; }
    if (o.maxLen && o.maxLen < o.minLen)    { err = "-x must be >= -m"; return false; }
    if (o.chunkMB < 1 || o.chunkMB > 1024)  { err = "-b must be between 1 and 1024"; return false; }
    if (o.onlyAscii && o.onlyUni)           { err = "-a and -u cannot be used together"; return false; }
    if (o.from > o.to)                      { err = "--from must be <= --to"; return false; }
    return true;
}

static void printHelp() {
    cprint(C_TITLE, std::string("XStrings version ") + VERSION + "\n\n");
    kv("Author: ", "roxii (https://github.com/al4arox)");
    kv("Server: ", "SS - Roxii");
    kv("Based on: ", "bstrings by Eric Zimmerman (https://github.com/EricZimmerman/bstrings)\n");
    fputs(
"Usage: XStrings [options]\n\n"
"  -f            File to search. Either this or -d is required\n"
"  -d            Directory to recursively process. Either this or -f is required\n"
"  -o            File to save results to (plain text)\n"
"  --csv         File to save results to (CSV: File,Offset,OffsetHex,Encoding,Length,Match,String)\n"
"  --csv-raw     Do not prefix strings starting with = + - @ in CSV (default adds ' to stop Excel formulas)\n"
"  -m            Minimum string length. Default is 3\n"
"  -x            Maximum string length. Default is unlimited\n"
"  -a            Only ASCII strings\n"
"  -u            Only Unicode (UTF-16LE) strings\n"
"  -b            Read buffer size in MB (1-1024). Default is 16\n"
"  -p            Display list of built in regular expressions\n"
"  -q            Quiet mode (do not show header or total number of hits)\n"
"  -s            Show string statistics\n\n"
"Include filters (a string must match at least one, unless --and):\n"
"  --ls          String to look for (repeatable). Case-insensitive unless --cs\n"
"  --lr          Regex or built in pattern name to look for (repeatable, see -p)\n"
"  --fs          File with strings to look for, one per line (# = comment)\n"
"  --fr          File with regexes to look for, one per line (# = comment)\n"
"  --and         All --ls/--fs strings must be present in the same string\n"
"  --cs          Case-sensitive matching\n"
"  --ro          With --lr: output only the matched part (and its exact offset)\n\n"
"Exclude filters:\n"
"  --xs          Drop strings containing this text (repeatable)\n"
"  --xr          Drop strings matching this regex or built in name (repeatable)\n"
"  --clean       Drop junk: repeated chars, mostly symbols\n\n"
"Range / output control:\n"
"  --from        Start offset (decimal or 0x hex)\n"
"  --to          End offset (decimal or 0x hex)\n"
"  -U, --unique  Show each distinct string only once\n"
"  --sa          Sort alphabetically\n"
"  --sl          Sort by length (longest first)\n"
"  --top         Only output the first N results\n"
"  --off         Show offset after each string\n"
"  --mask        File mask(s) when using -d. Default is *. Separate with ;  e.g. *.exe;*.dll\n"
"  --nocolor     Disable colors\n\n"
"Examples:\n"
"  XStrings -f \"C:\\Temp\\sample.exe\" --ls cheat --off\n"
"  XStrings -f \"C:\\Temp\\mem.dmp\" --lr ipv4 --lr url --ro --csv out.csv\n"
"  XStrings -d \"C:\\Users\\Pc\\Downloads\" --mask *.exe;*.dll --fs cheats.txt --csv hits.csv -q\n"
"  XStrings -f dump.bin -u -m 6 --lr exe --xs windows --clean -U --sa\n", stdout);
}

static void printPatterns() {
    cprint(C_TITLE, "Built in regular expressions (use with --lr / --xr)\n\n");
    for (const auto& b : BUILTINS) {
        cset(C_LABEL); printf("  %-10s", b.name); creset();
        printf(" %s\n", b.desc);
    }
}

// ============================ motor ============================
struct Span { size_t s, e; };
struct Term { std::string raw, cmp; };
struct Pattern { std::string label; std::regex re; };
struct Hit { std::string file; uint64_t off = 0; char enc = 'A'; std::string text, tag; std::vector<Span> spans; };

static bool isNoise(const std::string& s) {
    const size_t n = s.size();
    if (n < 4) return false;
    size_t freq[256] = {0}, alnum = 0, distinct = 0, maxf = 0;
    for (unsigned char c : s) {
        if (!freq[c]++) ++distinct;
        if (freq[c] > maxf) maxf = freq[c];
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) ++alnum;
    }
    if (n >= 6 && distinct <= 2) return true;      // AAAAAA / ababab
    if (n >= 8 && maxf * 10 > n * 8) return true;  // >80% el mismo caracter
    if (alnum * 3 < n) return true;                // casi todo simbolos
    return false;
}

static std::vector<Span> mergeSpans(std::vector<Span> v) {
    std::sort(v.begin(), v.end(), [](const Span& a, const Span& b) { return a.s < b.s; });
    std::vector<Span> r;
    for (auto& s : v) {
        if (!r.empty() && s.s <= r.back().e) r.back().e = std::max(r.back().e, s.e);
        else r.push_back(s);
    }
    return r;
}

static void csvField(std::string& out, const std::string& s, bool guard) {
    std::string v = s;
    if (guard && !v.empty() && (v[0] == '=' || v[0] == '+' || v[0] == '-' || v[0] == '@')) v.insert(v.begin(), '\'');
    bool q = false;
    for (char c : v) if (c == ',' || c == '"' || c == '\n' || c == '\r') { q = true; break; }
    if (!q) { out += v; return; }
    out += '"';
    for (char c : v) { if (c == '"') out += '"'; out += c; }
    out += '"';
}

struct Engine {
    Opts o;
    std::vector<Term> terms, xterms;
    std::vector<Pattern> pats, xpats;
    std::vector<Hit> stored;
    std::unordered_set<std::string> seen;
    std::unordered_map<std::string, uint64_t> freq;
    uint64_t scanned = 0, matched = 0, printed = 0, nAscii = 0, nUni = 0, longest = 0, totalLen = 0, bytesRead = 0;
    bool done = false, multi = false;
    std::string lastFile;
    std::ofstream txt, csv;

    bool sorting() const { return o.sortAlpha || o.sortLen; }
    bool fileHeaders() const { return multi && !sorting() && !o.quiet; }

    // ---------- salida ----------
    void printHit(const Hit& h) {
        const std::string& t = h.text;
        bool colored = false;
        if (h.spans.empty() || !g_color) {
            fwrite(t.data(), 1, t.size(), stdout);
        } else {
            size_t pos = 0;
            for (const Span& s : mergeSpans(h.spans)) {
                if (s.s > pos) fwrite(t.data() + pos, 1, s.s - pos, stdout);
                cset(C_HIT); colored = true;
                fwrite(t.data() + s.s, 1, s.e - s.s, stdout);
                creset();
                pos = s.e;
            }
            if (pos < t.size()) fwrite(t.data() + pos, 1, t.size() - pos, stdout);
        }
        if (o.showOff) { cset(C_OFFSET); printf("\t0x%llX", (unsigned long long)h.off); creset(); }
        (void)colored;
        fputc('\n', stdout);
    }

    void output(const Hit& h) {
        if (fileHeaders() && h.file != lastFile) {
            lastFile = h.file;
            fputc('\n', stdout);
            cprint(C_FILE, "File: " + h.file + "\n");
            if (txt.is_open()) txt << "\nFile: " << h.file << "\n";
        }
        printHit(h);
        if (txt.is_open()) {
            txt << h.text;
            if (o.showOff) { char b[32]; snprintf(b, sizeof b, "\t0x%llX", (unsigned long long)h.off); txt << b; }
            txt << '\n';
        }
        if (csv.is_open()) {
            std::string r;
            csvField(r, h.file, false); r += ',';
            r += std::to_string(h.off); r += ',';
            char hx[40]; snprintf(hx, sizeof hx, "0x%llX", (unsigned long long)h.off); r += hx; r += ',';
            r += (h.enc == 'A') ? "ASCII" : "Unicode"; r += ',';
            r += std::to_string(h.text.size()); r += ',';
            csvField(r, h.tag, false); r += ',';
            csvField(r, h.text, !o.csvRaw);
            r += "\r\n";
            csv << r;
        }
        ++printed;
    }

    void emit(Hit&& h) {
        if (o.unique && !seen.insert(h.text).second) return;
        ++matched;
        if (h.enc == 'A') ++nAscii; else ++nUni;
        if (h.text.size() > longest) longest = h.text.size();
        totalLen += h.text.size();
        if (o.stats) ++freq[h.text];
        if (sorting()) { stored.push_back(std::move(h)); return; }
        output(h);
        if (o.top && printed >= o.top) done = true;
    }

    void finishSorted() {
        if (!sorting()) return;
        if (o.sortLen)
            std::stable_sort(stored.begin(), stored.end(), [&](const Hit& a, const Hit& b) {
                if (a.text.size() != b.text.size()) return a.text.size() > b.text.size();
                return a.text < b.text; });
        else
            std::stable_sort(stored.begin(), stored.end(), [](const Hit& a, const Hit& b) {
                return a.text < b.text; });
        size_t n = stored.size();
        if (o.top && o.top < n) n = (size_t)o.top;
        for (size_t i = 0; i < n; ++i) output(stored[i]);
    }

    // ---------- filtros ----------
    void handle(const std::string& file, uint64_t off, char enc, const std::string& text) {
        if (done) return;
        const size_t len = text.size();
        if (len < (size_t)o.minLen) return;
        if (o.maxLen && len > (size_t)o.maxLen) return;
        ++scanned;
        if (o.clean && isNoise(text)) return;

        std::string low;
        const std::string* hay = &text;
        if (!o.cs && (!terms.empty() || !xterms.empty())) { low = lowerA(text); hay = &low; }

        for (const auto& x : xterms) if (hay->find(x.cmp) != std::string::npos) return;
        const size_t rxLen = std::min(len, MAX_RX_LEN);
        for (const auto& p : xpats)
            if (std::regex_search(text.begin(), text.begin() + rxLen, p.re)) return;

        std::vector<Span> spans;
        std::vector<std::string> labels;
        auto addLabel = [&](const std::string& l) {
            if (std::find(labels.begin(), labels.end(), l) == labels.end()) labels.push_back(l);
        };
        struct RM { size_t pos, len; };
        std::vector<RM> rms;

        size_t termHits = 0;
        for (const auto& t : terms) {
            size_t p = 0; bool f = false;
            while ((p = hay->find(t.cmp, p)) != std::string::npos) {
                spans.push_back({p, p + t.cmp.size()});
                f = true; p += t.cmp.size();
            }
            if (f) { ++termHits; addLabel("ls:" + t.raw); }
        }
        bool anyR = false;
        for (const auto& p : pats) {
            bool f = false;
            for (std::sregex_iterator it(text.begin(), text.begin() + rxLen, p.re), end; it != end; ++it) {
                if (it->length() == 0) continue;
                rms.push_back({(size_t)it->position(), (size_t)it->length()});
                spans.push_back({(size_t)it->position(), (size_t)it->position() + (size_t)it->length()});
                f = true;
            }
            if (f) { anyR = true; addLabel("lr:" + p.label); }
        }

        const bool hasT = !terms.empty(), hasR = !pats.empty();
        if (hasT || hasR) {
            const bool anyT = termHits > 0, allT = termHits == terms.size();
            bool pass;
            if (o.andMode) pass = (!hasT || allT) && (!hasR || anyR);
            else           pass = (hasT && anyT) || (hasR && anyR);
            if (!pass) return;
        }

        std::string tag;
        for (size_t i = 0; i < labels.size(); ++i) { if (i) tag += ';'; tag += labels[i]; }

        if (o.ro && !rms.empty()) {
            for (const auto& m : rms) {
                Hit h; h.file = file; h.enc = enc; h.tag = tag;
                h.off = off + (enc == 'U' ? m.pos * 2 : m.pos);
                h.text = text.substr(m.pos, m.len);
                h.spans.push_back({0, h.text.size()});
                emit(std::move(h));
                if (done) break;
            }
            return;
        }
        Hit h; h.file = file; h.off = off; h.enc = enc; h.text = text; h.tag = tag; h.spans = std::move(spans);
        emit(std::move(h));
    }

    // ---------- escaneo ----------
    struct Scanner {
        Engine& E; const std::string& file; const bool wantA, wantU;
        std::string a, u; uint64_t aStart = 0, uStart = 0; int uPhase = 0;
        Scanner(Engine& e, const std::string& f)
            : E(e), file(f), wantA(!e.o.onlyUni), wantU(!e.o.onlyAscii) {}

        void flushA() { if (!a.empty()) E.handle(file, aStart, 'A', a); a.clear(); }
        void flushU() { if (!u.empty()) E.handle(file, uStart, 'U', u); u.clear(); uPhase = 0; }

        void feed(const uint8_t* p, size_t n, uint64_t base) {
            for (size_t i = 0; i < n; ++i) {
                if (E.done) return;
                const uint8_t b = p[i];
                const uint64_t abs = base + i;
                const bool pr = (b >= 0x20 && b <= 0x7E);
                if (wantA) {
                    if (pr) {
                        if (a.empty()) aStart = abs;
                        else if (a.size() >= CAP_STR) { flushA(); aStart = abs; }
                        a.push_back((char)b);
                    } else if (!a.empty()) flushA();
                }
                if (wantU) {
                    switch (uPhase) {
                    case 0:
                        if (pr) { u.assign(1, (char)b); uStart = abs; uPhase = 1; }
                        break;
                    case 1:  // esperamos el byte 0x00 del caracter UTF-16LE
                        if (b == 0) uPhase = 2;
                        else {
                            u.pop_back();
                            flushU();
                            if (pr) { u.assign(1, (char)b); uStart = abs; uPhase = 1; }
                        }
                        break;
                    case 2:  // esperamos el siguiente caracter imprimible
                        if (pr) {
                            if (u.size() >= CAP_STR) { flushU(); u.assign(1, (char)b); uStart = abs; }
                            else u.push_back((char)b);
                            uPhase = 1;
                        } else flushU();
                        break;
                    }
                }
            }
        }
        void finish() {
            if (wantA) flushA();
            if (wantU) { if (uPhase == 1 && !u.empty()) u.pop_back(); flushU(); }
        }
    };

    bool scanFile(const fs::path& p, const std::string& name) {
        std::ifstream in(p, std::ios::binary);
        if (!in) return false;
        in.seekg(0, std::ios::end);
        const uint64_t size = (uint64_t)in.tellg();
        const uint64_t start = std::min(o.from, size);
        const uint64_t end = (o.to == UINT64_MAX) ? size : std::min<uint64_t>(o.to, size);
        if (start >= end) return true;
        in.seekg((std::streamoff)start);
        const uint64_t want = std::min<uint64_t>((uint64_t)o.chunkMB * 1024 * 1024, end - start);
        std::vector<uint8_t> buf((size_t)std::max<uint64_t>(want, 4096));
        Scanner sc(*this, name);
        uint64_t pos = start;
        while (pos < end && !done) {
            const size_t n = (size_t)std::min<uint64_t>(buf.size(), end - pos);
            in.read(reinterpret_cast<char*>(buf.data()), (std::streamsize)n);
            const size_t got = (size_t)in.gcount();
            if (!got) break;
            sc.feed(buf.data(), got, pos);
            pos += got;
        }
        sc.finish();
        bytesRead += pos - start;
        return true;
    }
};

static Pattern makePattern(const std::string& spec, bool cs) {
    const BuiltIn* b = findBuiltin(spec);
    Pattern p;
    p.label = b ? b->name : "regex";
    auto flags = std::regex::ECMAScript | std::regex::optimize;
    const bool ci = b ? !b->cs : !cs;
    if (ci) flags |= std::regex::icase;
    p.re = std::regex(b ? std::string(b->rx) : spec, flags);
    return p;
}

static std::string humanSize(uint64_t b) {
    const char* u[] = {"B", "KB", "MB", "GB", "TB"};
    double v = (double)b; int i = 0;
    while (v >= 1024 && i < 4) { v /= 1024; ++i; }
    return fmt(i ? "%.2f %s" : "%.0f %s", v, u[i]);
}

static std::string withCommas(uint64_t n) {
    std::string s = std::to_string(n), r;
    for (size_t i = 0; i < s.size(); ++i) { if (i && (s.size() - i) % 3 == 0) r += ','; r += s[i]; }
    return r;
}

// ============================ main ============================
int main(int argc, char** argv) {
    const std::vector<std::string> args = getArgs(argc, argv);
    Engine E;
    Opts& o = E.o;
    std::string err;
    if (!parseArgs(args, o, err)) {
        fprintf(stderr, "XStrings: %s\nUse -h for help.\n", err.c_str());
        return 1;
    }
    initConsole(o.noColor);
    if (o.version) { printf("XStrings version %s\n", VERSION); return 0; }
    if (o.help || args.size() < 2) { printHelp(); return 0; }
    if (o.listPatterns) { printPatterns(); return 0; }
    if (o.file.empty() && o.dir.empty()) {
        cprint(C_ERR, "Either -f or -d is required. Use -h for help.\n");
        return 1;
    }

    // ---- preparar filtros ----
    try {
        std::vector<std::string> lsAll = o.ls, lrAll = o.lr;
        for (const auto& f : o.fsFiles) if (!readLines(f, lsAll)) { cprint(C_ERR, "Cannot read --fs file: " + f + "\n"); return 1; }
        for (const auto& f : o.frFiles) if (!readLines(f, lrAll)) { cprint(C_ERR, "Cannot read --fr file: " + f + "\n"); return 1; }
        for (const auto& s : lsAll) if (!s.empty()) E.terms.push_back({s, o.cs ? s : lowerA(s)});
        for (const auto& s : o.xs)  if (!s.empty()) E.xterms.push_back({s, o.cs ? s : lowerA(s)});
        for (const auto& s : lrAll) E.pats.push_back(makePattern(s, o.cs));
        for (const auto& s : o.xr)  E.xpats.push_back(makePattern(s, o.cs));
    } catch (const std::regex_error& e) {
        cprint(C_ERR, std::string("Invalid regular expression: ") + e.what() + "\n");
        return 1;
    }

    // ---- lista de archivos ----
    std::vector<std::pair<fs::path, std::string>> files;
    if (!o.file.empty()) {
        std::error_code ec;
        fs::path p = fromUtf8(o.file);
        if (!fs::is_regular_file(p, ec)) { cprint(C_ERR, "File not found: " + o.file + "\n"); return 1; }
        files.push_back({p, o.file});
    }
    if (!o.dir.empty()) {
        std::error_code ec;
        fs::path root = fromUtf8(o.dir);
        if (!fs::is_directory(root, ec)) { cprint(C_ERR, "Directory not found: " + o.dir + "\n"); return 1; }
        fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), endIt;
        while (!ec && it != endIt) {
            std::error_code e2;
            if (it->is_regular_file(e2) && !e2) {
                const std::string name = toUtf8(it->path().filename());
                if (maskMatch(name, o.mask)) files.push_back({it->path(), toUtf8(it->path())});
            }
            it.increment(ec);
        }
    }
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    E.multi = files.size() > 1 || !o.dir.empty();

    // ---- salidas ----
    if (!o.outTxt.empty()) {
        E.txt.open(fromUtf8(o.outTxt), std::ios::binary);
        if (!E.txt) { cprint(C_ERR, "Cannot write: " + o.outTxt + "\n"); return 1; }
    }
    if (!o.csvPath.empty()) {
        E.csv.open(fromUtf8(o.csvPath), std::ios::binary);
        if (!E.csv) { cprint(C_ERR, "Cannot write: " + o.csvPath + "\n"); return 1; }
        E.csv << "\xEF\xBB\xBF" << "File,Offset,OffsetHex,Encoding,Length,Match,String\r\n";
    }

    // ---- banner ----
    if (!o.quiet) {
        cprint(C_TITLE, std::string("XStrings version ") + VERSION + "\n\n");
        kv("Author: ", "roxii (https://github.com/al4arox)");
        kv("Server: ", "SS - Roxii");
        kv("Based on: ", "bstrings by Eric Zimmerman (https://github.com/EricZimmerman/bstrings)\n");
        std::string cl;
        for (size_t i = 1; i < args.size(); ++i) {
            if (i > 1) cl += ' ';
            if (args[i].empty() || args[i].find_first_of(" \t") != std::string::npos) cl += "\"" + args[i] + "\"";
            else cl += args[i];
        }
        kv("Command line: ", cl + "\n");
        printf("Searching %zu file%s for strings...\n", files.size(), files.size() == 1 ? "" : "s");
    }

    // ---- escaneo ----
    const auto t0 = std::chrono::steady_clock::now();
    size_t failed = 0;
    for (const auto& f : files) {
        if (E.done) break;
        if (!E.scanFile(f.first, f.second)) {
            ++failed;
            if (!o.quiet) cprint(C_ERR, "Could not open: " + f.second + "\n");
        }
    }
    E.finishSorted();
    fflush(stdout);
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    // ---- estadisticas / resumen ----
    if (o.stats) {
        cprint(C_STAT, "\nString statistics\n");
        printf("  Strings scanned : %s\n", withCommas(E.scanned).c_str());
        printf("  Strings matched : %s (ASCII %s / Unicode %s)\n", withCommas(E.matched).c_str(),
               withCommas(E.nAscii).c_str(), withCommas(E.nUni).c_str());
        printf("  Longest         : %s chars\n", withCommas(E.longest).c_str());
        printf("  Average length  : %.1f chars\n", E.matched ? (double)E.totalLen / (double)E.matched : 0.0);
        std::vector<std::pair<std::string, uint64_t>> top(E.freq.begin(), E.freq.end());
        std::sort(top.begin(), top.end(), [](const auto& a, const auto& b) {
            return a.second != b.second ? a.second > b.second : a.first < b.first; });
        if (top.size() > 10) top.resize(10);
        if (!top.empty()) {
            printf("  Most frequent (top %zu):\n", top.size());
            for (const auto& t : top) {
                std::string s = t.first.size() > 80 ? t.first.substr(0, 77) + "..." : t.first;
                printf("    %8s x  %s\n", withCommas(t.second).c_str(), s.c_str());
            }
        }
    }
    if (!o.quiet) {
        fputc('\n', stdout);
        std::string line = "Found " + withCommas(E.matched) + " string match" + (E.matched == 1 ? "" : "es") +
                           " in " + fmt("%.3f", secs) + " seconds";
        if (o.top && E.done) line += " (stopped at --top " + std::to_string(o.top) + ")";
        cprint(C_OK, line + "\n");
        printf("Processed %zu file%s (%s)", files.size() - failed, (files.size() - failed) == 1 ? "" : "s",
               humanSize(E.bytesRead).c_str());
        if (failed) printf(", %zu could not be opened", failed);
        fputc('\n', stdout);
        if (E.txt.is_open()) printf("Text saved to: %s\n", o.outTxt.c_str());
        if (E.csv.is_open()) printf("CSV saved to:  %s (%s rows)\n", o.csvPath.c_str(), withCommas(E.printed).c_str());
    }
    return 0;
}
