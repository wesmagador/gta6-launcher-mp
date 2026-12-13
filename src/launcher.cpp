#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "protocol.h"

namespace {

constexpr wchar_t kMainClassName[] = L"ViceMPLauncherWindow";
constexpr wchar_t kAddDlgClassName[] = L"ViceMPAddServerDialog";
constexpr wchar_t kLauncherVersion[] = L"GTA 6 EDITION  •  VI:MP v3.3";

constexpr int kClientW = 1100;
constexpr int kClientH = 676;
constexpr int IDI_VICEMP_ICON = 101;
constexpr int IDB_SQUAD_ART = 102;

constexpr UINT_PTR IDT_OPAQUE_FIX = 101;

enum RunnerKind : int {
    RUNNER_DARNER = 0,
    RUNNER_LARP_AMD = 1,
    RUNNER_LARP_COMMUNITY = 2,
    RUNNER_VODKA = 3,
    RUNNER_COUNT = 4,
};

const wchar_t* kRunnerNames[RUNNER_COUNT] = {L"Darner", L"Larp-AMD", L"Larp Community", L"Vodka"};
const wchar_t* kRunnerIniKeys[RUNNER_COUNT] = {L"Darner", L"Larp-AMD", L"Larp-Community", L"Vodka"};

enum CtrlId : int {
    IDC_EDIT_NAME = 1001,
    IDC_BTN_APPLY_INI = 1002,
    IDC_BTN_ADD_SRV = 1003,
    IDC_BTN_DEL_SRV = 1004,
    IDC_BTN_REFRESH = 1005,
    IDC_LIST_SERVERS = 1006,

    // Card 1: VI:MP vimp.ini Config
    IDC_EDIT_IP = 1010,
    IDC_EDIT_PORT = 1011,
    IDC_COMBO_MOVE = 1012,
    IDC_EDIT_DELAY = 1013,
    IDC_COMBO_UISCALE = 1014,
    IDC_CHK_TAGS = 1015,
    IDC_CHK_PLAYERS = 1016,
    IDC_CHK_NOTICES = 1017,
    IDC_CHK_DEBUG = 1018,
    IDC_CHK_FREEROAM = 1019,
    IDC_EDIT_TAGRANGE = 1020,
    IDC_EDIT_MODEL = 1021,
    IDC_BTN_PING_ONE = 1023,

    // Card 2: Runner & Mods
    IDC_BTN_RUN_DARNER = 1030,
    IDC_BTN_RUN_LARP_AMD = 1031,
    IDC_BTN_RUN_LARP_COMMUNITY = 1032,
    IDC_BTN_RUN_VODKA = 1033,
    IDC_EDIT_MODS_DIR = 1035,
    IDC_BTN_BROWSE_MODS = 1036,
    IDC_LBL_MOD_STATUS = 1037,
    IDC_BTN_OPEN_MODS = 1039,

    // Footer
    IDC_LBL_STATUS = 1050,

    // Add Server Dialog
    IDC_ADD_NAME = 2001,
    IDC_ADD_IP = 2002,
    IDC_ADD_PORT = 2003,
    IDC_ADD_OK = 2004,
    IDC_ADD_CANCEL = 2005,
};

constexpr UINT WM_APP_PING_RESULT = WM_APP + 10;
constexpr UINT WM_APP_PING_DONE = WM_APP + 11;
constexpr UINT WM_APP_SINGLE_TEST_RESULT = WM_APP + 12;

// Solid Opaque Vice City Neon Sunset Palette
constexpr COLORREF kColBg = RGB(11, 15, 28);
constexpr COLORREF kColPanel = RGB(18, 24, 43);
constexpr COLORREF kColPanelAlt = RGB(24, 32, 56);
constexpr COLORREF kColInput = RGB(12, 17, 32);
constexpr COLORREF kColBorder = RGB(48, 62, 102);
constexpr COLORREF kColText = RGB(240, 244, 255);
constexpr COLORREF kColMuted = RGB(154, 168, 204);
constexpr COLORREF kColPink = RGB(236, 43, 122);
constexpr COLORREF kColPinkHot = RGB(255, 68, 146);
constexpr COLORREF kColOrange = RGB(255, 122, 69);
constexpr COLORREF kColCyan = RGB(56, 189, 248);
constexpr COLORREF kColGreen = RGB(34, 197, 94);
constexpr COLORREF kColRed = RGB(244, 63, 94);
constexpr COLORREF kColRowEven = RGB(15, 21, 38);
constexpr COLORREF kColRowOdd = RGB(19, 26, 47);
constexpr COLORREF kColRowSel = RGB(84, 24, 66);

struct ServerEntry {
    std::wstring name;
    std::wstring ip;
    uint16_t port = 7757;
    int pingMs = -1;
    uint16_t players = 0;
    uint16_t maxPlayers = 32;
    std::wstring modeText = L"-";
    bool online = false;
    bool queried = false;
};

struct PingResultMsg {
    uint64_t generation = 0;
    size_t index = 0;
    bool online = false;
    int pingMs = -1;
    uint16_t players = 0;
    uint16_t maxPlayers = 32;
    std::wstring remoteName;
    std::wstring modeText;
};

struct SingleTestMsg {
    uint64_t generation = 0;
    std::wstring ip;
    uint16_t port = 7757;
    PingResultMsg result;
};

struct RunnerConfig {
    std::wstring modsDir;
};

struct VimpIniSettings {
    std::wstring serverIp = L"cloud.kaliw.com.br";
    uint16_t port = 7757;
    std::wstring name = L"Wesley";
    bool tags = true;
    bool playersList = true;
    bool notices = true;
    bool debug = false;
    bool freeroam = false;
    std::wstring move = L"lead";
    int delayMs = 120;
    std::wstring uiScale = L"1";
    int tagRange = 150;
    std::wstring model = L"auto";
};

struct LauncherState {
    HWND hwnd = nullptr;
    HWND editName = nullptr;
    HWND btnApplyIni = nullptr;
    HWND btnAdd = nullptr;
    HWND btnDel = nullptr;
    HWND btnRefresh = nullptr;
    HWND listServers = nullptr;

    HWND editIp = nullptr;
    HWND editPort = nullptr;
    HWND comboMove = nullptr;
    HWND editDelay = nullptr;
    HWND comboUiScale = nullptr;
    HWND chkTags = nullptr;
    HWND chkPlayers = nullptr;
    HWND chkNotices = nullptr;
    HWND chkDebug = nullptr;
    HWND chkFreeroam = nullptr;
    HWND editTagRange = nullptr;
    HWND editModel = nullptr;
    HWND btnPingOne = nullptr;

    HWND btnRunner[RUNNER_COUNT]{};
    HWND editModsDir = nullptr;
    HWND btnBrowseMods = nullptr;
    HWND lblModStatus = nullptr;
    HWND btnOpenMods = nullptr;

    HWND lblStatus = nullptr;

    HFONT fontUi = nullptr;
    HFONT fontBold = nullptr;
    HFONT fontTitle = nullptr;
    HFONT fontSub = nullptr;
    HFONT fontMono = nullptr;

    HBRUSH brBg = nullptr;
    HBRUSH brPanel = nullptr;
    HBRUSH brInput = nullptr;
    HBITMAP hSquadBmp = nullptr;
    int squadBmpW = 0;
    int squadBmpH = 0;

    int dpi = 96;
    std::wstring exeDir;
    std::wstring exePath;
    std::wstring launcherIni;

    int activeRunner = RUNNER_VODKA;
    RunnerConfig runners[RUNNER_COUNT]{};
    std::vector<ServerEntry> servers;
    int selectedIdx = 0;
    std::atomic<uint64_t> pingGeneration{0};
    std::atomic<uint64_t> singleTestGeneration{0};
    std::atomic<bool> pingBusy{false};
};

LauncherState g_app;
WNDPROC g_origListProc = nullptr;

int S(int px) {
    return MulDiv(px, g_app.dpi, 96);
}

// ---------------------------------------------------------------------------
// 32-bit Opaque DIB Rendering & Anti-Transparency Helpers
// ---------------------------------------------------------------------------
void forceOpaquePixels(uint32_t* bits, int w, int h) {
    if (!bits || w <= 0 || h <= 0) return;
    size_t total = static_cast<size_t>(w) * static_cast<size_t>(h);
    for (size_t i = 0; i < total; ++i) {
        bits[i] |= 0xFF000000u;
    }
}

struct OpaqueDibSurface {
    HDC memDc = nullptr;
    HBITMAP bmp = nullptr;
    HGDIOBJ oldBmp = nullptr;
    uint32_t* bits = nullptr;
    int w = 0;
    int h = 0;

    bool create(HDC refDc, int width, int height) {
        if (!refDc || width <= 0 || height <= 0) return false;
        w = width;
        h = height;
        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = width;
        bmi.bmiHeader.biHeight = -height;  // top-down
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        memDc = CreateCompatibleDC(refDc);
        if (!memDc) return false;
        bmp = CreateDIBSection(refDc, &bmi, DIB_RGB_COLORS, reinterpret_cast<void**>(&bits), nullptr, 0);
        if (!bmp || !bits) {
            destroy();
            return false;
        }
        oldBmp = SelectObject(memDc, bmp);
        return true;
    }

    void presentTo(HDC dstDc, int dstX, int dstY) {
        if (!memDc || !bmp || !bits) return;
        GdiFlush();
        forceOpaquePixels(bits, w, h);
        BitBlt(dstDc, dstX, dstY, w, h, memDc, 0, 0, SRCCOPY);
    }

    void destroy() {
        if (memDc && oldBmp) SelectObject(memDc, oldBmp);
        oldBmp = nullptr;
        if (bmp) DeleteObject(bmp);
        bmp = nullptr;
        bits = nullptr;
        if (memDc) DeleteDC(memDc);
        memDc = nullptr;
    }

    ~OpaqueDibSurface() { destroy(); }
};

std::wstring trimW(const std::wstring& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) --b;
    return s.substr(a, b - a);
}

std::wstring utf8ToWide(const char* s, int maxBytes = -1) {
    if (!s || (maxBytes == 0) || (maxBytes < 0 && !s[0])) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s, maxBytes, nullptr, 0);
    if (n <= 0) return L"";
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, maxBytes, &out[0], n);
    if (maxBytes < 0 && !out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

std::string wideToUtf8(const std::wstring& s) {
    if (s.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return "";
    std::string out(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring parentDir(const std::wstring& p) {
    size_t pos = p.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return L"";
    return p.substr(0, pos);
}

std::wstring joinPath(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (a.back() == L'\\' || a.back() == L'/') return a + b;
    return a + L"\\" + b;
}

bool fileExistsW(const std::wstring& p) {
    if (p.empty()) return false;
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool dirExistsW(const std::wstring& p) {
    if (p.empty()) return false;
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

bool ensureDirTreeW(const std::wstring& dir) {
    std::wstring clean = trimW(dir);
    while (!clean.empty() && (clean.back() == L'\\' || clean.back() == L'/')) clean.pop_back();
    if (clean.empty()) return false;
    if (dirExistsW(clean)) return true;
    int rc = SHCreateDirectoryExW(nullptr, clean.c_str(), nullptr);
    return rc == ERROR_SUCCESS || rc == ERROR_ALREADY_EXISTS || dirExistsW(clean);
}

std::wstring getWindowTextWStr(HWND hwnd) {
    if (!hwnd) return L"";
    int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return L"";
    std::wstring buf(static_cast<size_t>(len + 1), L'\0');
    GetWindowTextW(hwnd, &buf[0], len + 1);
    buf.resize(static_cast<size_t>(len));
    return trimW(buf);
}

void disableControlTheme(HWND hwnd) {
    using PfnSetWindowTheme = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);
    static HMODULE ux = nullptr;
    static PfnSetWindowTheme fn = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        ux = LoadLibraryW(L"uxtheme.dll");
        if (ux) fn = reinterpret_cast<PfnSetWindowTheme>(GetProcAddress(ux, "SetWindowTheme"));
    }
    if (fn && hwnd) fn(hwnd, L"", L"");
}

void enableOpaqueDarkWindow(HWND hwnd) {
    if (!hwnd) return;
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (ex & (WS_EX_LAYERED | WS_EX_TRANSPARENT)) {
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex & ~(WS_EX_LAYERED | WS_EX_TRANSPARENT));
    }

    // 1. Disable DWM Accent / BlurBehind via SetWindowCompositionAttribute (defeats Windows/Windhawk blur hooks)
    struct AccentPolicyLocal {
        int AccentState;
        int AccentFlags;
        DWORD GradientColor;
        int AnimationId;
    };
    struct WinCompAttrDataLocal {
        DWORD Attrib;
        PVOID pvData;
        SIZE_T cbData;
    };
    using PfnSetWca = BOOL(WINAPI*)(HWND, WinCompAttrDataLocal*);
    static HMODULE u32 = nullptr;
    static PfnSetWca fnWca = nullptr;
    static bool triedWca = false;
    if (!triedWca) {
        triedWca = true;
        u32 = GetModuleHandleW(L"user32.dll");
        if (u32) fnWca = reinterpret_cast<PfnSetWca>(GetProcAddress(u32, "SetWindowCompositionAttribute"));
    }
    if (fnWca) {
        AccentPolicyLocal pol{0, 0, 0xFF1C0F0Bu, 0};  // ACCENT_DISABLED
        WinCompAttrDataLocal data{19, &pol, sizeof(pol)};  // WCA_ACCENT_POLICY = 19
        fnWca(hwnd, &data);
    }

    // 2. Disable Windows 11 Mica / System Backdrop and force solid caption
    struct MarginsLocal {
        int left;
        int right;
        int top;
        int bottom;
    };
    using PfnDwmSetAttr = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    using PfnDwmExtend = HRESULT(WINAPI*)(HWND, const MarginsLocal*);

    static HMODULE dwm = nullptr;
    static PfnDwmSetAttr fnSet = nullptr;
    static PfnDwmExtend fnExt = nullptr;
    static bool triedDwm = false;
    if (!triedDwm) {
        triedDwm = true;
        dwm = LoadLibraryW(L"dwmapi.dll");
        if (dwm) {
            fnSet = reinterpret_cast<PfnDwmSetAttr>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
            fnExt = reinterpret_cast<PfnDwmExtend>(GetProcAddress(dwm, "DwmExtendFrameIntoClientArea"));
        }
    }

    if (fnSet) {
        BOOL dark = TRUE;
        if (FAILED(fnSet(hwnd, 20, &dark, sizeof(dark)))) {
            fnSet(hwnd, 19, &dark, sizeof(dark));
        }
        DWORD backdropNone = 1;  // DWMSBT_NONE
        fnSet(hwnd, 38, &backdropNone, sizeof(backdropNone));
        BOOL micaOff = FALSE;
        fnSet(hwnd, 1029, &micaOff, sizeof(micaOff));

        COLORREF capCol = kColBg;
        COLORREF brdCol = kColBorder;
        COLORREF txtCol = kColText;
        fnSet(hwnd, 35, &capCol, sizeof(capCol));
        fnSet(hwnd, 34, &brdCol, sizeof(brdCol));
        fnSet(hwnd, 36, &txtCol, sizeof(txtCol));
    }
    if (fnExt) {
        MarginsLocal zero{0, 0, 0, 0};
        fnExt(hwnd, &zero);
    }
}

void setStatus(const std::wstring& text) {
    if (g_app.lblStatus) SetWindowTextW(g_app.lblStatus, text.c_str());
}

LRESULT CALLBACK listViewSubProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NOTIFY) {
        auto* nm = reinterpret_cast<const NMHDR*>(lp);
        HWND hdr = ListView_GetHeader(hwnd);
        if (hdr && nm->hwndFrom == hdr && nm->code == NM_CUSTOMDRAW) {
            auto* cd = reinterpret_cast<NMCUSTOMDRAW*>(lp);
            if (cd->dwDrawStage == CDDS_PREPAINT) {
                RECT hrc{};
                GetClientRect(hdr, &hrc);
                HBRUSH br = CreateSolidBrush(RGB(24, 34, 62));
                FillRect(cd->hdc, &hrc, br);
                DeleteObject(br);
                return CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
            }
            if (cd->dwDrawStage == CDDS_ITEMPREPAINT) {
                HBRUSH br = CreateSolidBrush(RGB(24, 34, 62));
                FillRect(cd->hdc, &cd->rc, br);
                DeleteObject(br);

                HPEN pen = CreatePen(PS_SOLID, 1, kColBorder);
                HGDIOBJ op = SelectObject(cd->hdc, pen);
                MoveToEx(cd->hdc, cd->rc.right - 1, cd->rc.top + S(3), nullptr);
                LineTo(cd->hdc, cd->rc.right - 1, cd->rc.bottom - S(3));
                MoveToEx(cd->hdc, cd->rc.left, cd->rc.bottom - 1, nullptr);
                LineTo(cd->hdc, cd->rc.right, cd->rc.bottom - 1);
                SelectObject(cd->hdc, op);
                DeleteObject(pen);

                wchar_t text[128]{};
                HDITEMW hdi{};
                hdi.mask = HDI_TEXT;
                hdi.pszText = text;
                hdi.cchTextMax = 128;
                Header_GetItem(hdr, static_cast<int>(cd->dwItemSpec), &hdi);

                RECT tr = cd->rc;
                tr.left += S(8);
                tr.right -= S(4);
                SetBkMode(cd->hdc, TRANSPARENT);
                SetTextColor(cd->hdc, kColCyan);
                HGDIOBJ of = SelectObject(cd->hdc, g_app.fontBold ? g_app.fontBold : GetStockObject(DEFAULT_GUI_FONT));
                DrawTextW(cd->hdc, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
                SelectObject(cd->hdc, of);
                return CDRF_SKIPDEFAULT;
            }
            if (cd->dwDrawStage == CDDS_POSTPAINT) {
                RECT hrc{};
                GetClientRect(hdr, &hrc);
                HPEN pen = CreatePen(PS_SOLID, 1, kColBorder);
                HGDIOBJ op = SelectObject(cd->hdc, pen);
                MoveToEx(cd->hdc, hrc.left, hrc.bottom - 1, nullptr);
                LineTo(cd->hdc, hrc.right, hrc.bottom - 1);
                SelectObject(cd->hdc, op);
                DeleteObject(pen);
                return CDRF_DODEFAULT;
            }
        }
    }
    return g_origListProc ? CallWindowProcW(g_origListProc, hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// Runner Defaults & Config Persistence
// ---------------------------------------------------------------------------
std::wstring getLocalAppDataDir() {
    wchar_t buf[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH) > 0) return std::wstring(buf);
    return L"";
}

RunnerConfig detectDefaultRunner(int kind) {
    RunnerConfig rc{};
    std::wstring local = getLocalAppDataDir();
    if (local.empty()) return rc;

    if (kind == RUNNER_DARNER) {
        rc.modsDir = joinPath(joinPath(local, L"darner"), L"mods");
    } else if (kind == RUNNER_LARP_AMD) {
        rc.modsDir = joinPath(joinPath(local, L"CNF-Larp-AMD"), L"mods");
    } else if (kind == RUNNER_LARP_COMMUNITY) {
        rc.modsDir = joinPath(joinPath(local, L"CNF-Larp-Community"), L"mods");
    } else {
        rc.modsDir = joinPath(joinPath(local, L"larp"), L"mods");
    }
    return rc;
}

std::wstring readIniStr(const std::wstring& iniPath, const wchar_t* sec, const wchar_t* key, const wchar_t* defVal) {
    wchar_t buf[1024]{};
    GetPrivateProfileStringW(sec, key, defVal, buf, 1024, iniPath.c_str());
    return std::wstring(buf);
}

// ---------------------------------------------------------------------------
// VI:MP vimp.ini Persistence
// ---------------------------------------------------------------------------
void splitHostPort(const std::wstring& combined, std::wstring& outHost, uint16_t& outPort) {
    std::wstring t = trimW(combined);
    if (t.empty()) return;
    size_t colon = t.rfind(L':');
    if (colon != std::wstring::npos && colon > 0 && colon + 1 < t.size()) {
        int p = _wtoi(t.substr(colon + 1).c_str());
        if (p > 0 && p <= 65535) {
            outHost = trimW(t.substr(0, colon));
            outPort = static_cast<uint16_t>(p);
            return;
        }
    }
    outHost = t;
}

VimpIniSettings loadVimpIni(const std::wstring& modsDir) {
    VimpIniSettings s{};
    if (modsDir.empty()) return s;
    std::wstring ini = joinPath(modsDir, L"vimp.ini");
    if (!fileExistsW(ini)) return s;

    std::wstring srv = trimW(readIniStr(ini, L"vimp", L"server", L""));
    if (!srv.empty()) splitHostPort(srv, s.serverIp, s.port);

    std::wstring name = trimW(readIniStr(ini, L"vimp", L"name", L""));
    if (!name.empty()) {
        if (name.size() > 31) name.resize(31);
        s.name = name;
    }

    s.tags = GetPrivateProfileIntW(L"vimp", L"tags", 1, ini.c_str()) != 0;
    s.playersList = GetPrivateProfileIntW(L"vimp", L"players_list", 1, ini.c_str()) != 0;
    s.notices = GetPrivateProfileIntW(L"vimp", L"notices", 1, ini.c_str()) != 0;
    s.debug = GetPrivateProfileIntW(L"vimp", L"debug", 0, ini.c_str()) != 0;
    s.freeroam = GetPrivateProfileIntW(L"vimp", L"freeroam", 0, ini.c_str()) != 0;

    std::wstring move = trimW(readIniStr(ini, L"vimp", L"move", L"lead"));
    if (move == L"lead" || move == L"task" || move == L"set" || move == L"blend") s.move = move;

    int delay = GetPrivateProfileIntW(L"vimp", L"delay_ms", 120, ini.c_str());
    s.delayMs = std::clamp(delay, 0, 1000);

    std::wstring scale = trimW(readIniStr(ini, L"vimp", L"ui_scale", L"1"));
    if (!scale.empty()) s.uiScale = scale;

    int range = GetPrivateProfileIntW(L"vimp", L"tag_range", 150, ini.c_str());
    s.tagRange = std::clamp(range, 10, 2000);

    std::wstring mdl = trimW(readIniStr(ini, L"vimp", L"model", L"auto"));
    if (!mdl.empty()) s.model = mdl;
    return s;
}

bool saveVimpIni(const std::wstring& modsDir, const VimpIniSettings& s, std::wstring* errOut = nullptr) {
    if (modsDir.empty()) {
        if (errOut) *errOut = L"Informe a pasta mods do runner selecionado.";
        return false;
    }
    if (!ensureDirTreeW(modsDir)) {
        if (errOut) *errOut = L"Nao foi possivel acessar ou criar a pasta mods.";
        return false;
    }

    std::wstring ini = joinPath(modsDir, L"vimp.ini");
    if (!fileExistsW(ini)) {
        FILE* f = _wfopen(ini.c_str(), L"wb");
        if (!f) {
            if (errOut) *errOut = L"Erro ao criar vimp.ini na pasta mods.";
            return false;
        }
        static const char kTemplate[] =
            "; VI:MP 0.1.0 client settings\r\n"
            "[vimp]\r\n"
            "server=cloud.kaliw.com.br:7757\r\n"
            "name=Wesley\r\n"
            "model=auto\r\n"
            "fallback_model=32EDCFD0174003E8\r\n"
            "probe=0\r\n"
            "mirror=0\r\n"
            "mirror_delay_ms=1500\r\n"
            "mirror_offset=2,0\r\n"
            "mirror_vehicle_offset=5,0\r\n"
            "record=0\r\n"
            "move=lead\r\n"
            "tags=1\r\n"
            "tag_height=1.0\r\n"
            "delay_ms=120\r\n"
            "teleport_m=8\r\n"
            "debug=0\r\n"
            "debug_key=F11\r\n"
            "tag_range=150\r\n"
            "players_list=1\r\n"
            "players_key=F3\r\n"
            "notices=1\r\n"
            "ui_scale=1\r\n"
            "freeroam=0\r\n"
            "freeroam_spawn=\r\n"
            "freeroam_kill=\r\n"
            "freeroam_wanted=0\r\n"
            "freeroam_peds=\r\n"
            "freeroam_cars=\r\n";
        std::fwrite(kTemplate, 1, sizeof(kTemplate) - 1, f);
        std::fclose(f);
    }

    std::wstring ip = s.serverIp.empty() ? L"cloud.kaliw.com.br" : s.serverIp;
    uint16_t port = (s.port > 0) ? s.port : 7757;
    std::wstring serverVal = ip + L":" + std::to_wstring(port);

    std::wstring nameVal = s.name.empty() ? L"Wesley" : s.name;
    if (nameVal.size() > 31) nameVal.resize(31);

    std::wstring delayVal = std::to_wstring(std::clamp(s.delayMs, 0, 1000));
    std::wstring rangeVal = std::to_wstring(std::clamp(s.tagRange, 10, 2000));
    std::wstring scaleVal = s.uiScale.empty() ? L"1" : s.uiScale;
    std::wstring moveVal = (s.move == L"lead" || s.move == L"task" || s.move == L"set" || s.move == L"blend")
                               ? s.move
                               : L"lead";
    std::wstring modelVal = s.model.empty() ? L"auto" : s.model;

    bool ok = true;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"server", serverVal.c_str(), ini.c_str()) != 0;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"name", nameVal.c_str(), ini.c_str()) != 0;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"tags", s.tags ? L"1" : L"0", ini.c_str()) != 0;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"players_list", s.playersList ? L"1" : L"0", ini.c_str()) != 0;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"notices", s.notices ? L"1" : L"0", ini.c_str()) != 0;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"debug", s.debug ? L"1" : L"0", ini.c_str()) != 0;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"freeroam", s.freeroam ? L"1" : L"0", ini.c_str()) != 0;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"move", moveVal.c_str(), ini.c_str()) != 0;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"delay_ms", delayVal.c_str(), ini.c_str()) != 0;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"ui_scale", scaleVal.c_str(), ini.c_str()) != 0;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"tag_range", rangeVal.c_str(), ini.c_str()) != 0;
    ok = ok && WritePrivateProfileStringW(L"vimp", L"model", modelVal.c_str(), ini.c_str()) != 0;
    if (!ok && errOut) {
        *errOut = L"Falha ao gravar em vimp.ini (verifique permissoes da pasta mods).";
    }
    return ok;
}

void saveLauncherIni() {
    if (g_app.launcherIni.empty()) return;
    if (g_app.editModsDir) g_app.runners[g_app.activeRunner].modsDir = getWindowTextWStr(g_app.editModsDir);

    WritePrivateProfileStringW(L"Runner", L"Active", kRunnerIniKeys[g_app.activeRunner], g_app.launcherIni.c_str());
    for (int i = 0; i < RUNNER_COUNT; ++i) {
        std::wstring sec = std::wstring(L"Runner_") + kRunnerIniKeys[i];
        WritePrivateProfileStringW(sec.c_str(), L"ModsDir", g_app.runners[i].modsDir.c_str(), g_app.launcherIni.c_str());
    }

    std::wstring selStr = std::to_wstring(std::max(0, g_app.selectedIdx));
    WritePrivateProfileStringW(L"Launcher", L"SelectedServer", selStr.c_str(), g_app.launcherIni.c_str());

    WritePrivateProfileStringW(L"Servers", nullptr, nullptr, g_app.launcherIni.c_str());
    std::wstring cntStr = std::to_wstring(g_app.servers.size());
    WritePrivateProfileStringW(L"Servers", L"Count", cntStr.c_str(), g_app.launcherIni.c_str());
    for (size_t i = 0; i < g_app.servers.size(); ++i) {
        std::wstring kName = L"Name" + std::to_wstring(i);
        std::wstring kIp = L"IP" + std::to_wstring(i);
        std::wstring kPort = L"Port" + std::to_wstring(i);
        std::wstring pStr = std::to_wstring(g_app.servers[i].port);
        WritePrivateProfileStringW(L"Servers", kName.c_str(), g_app.servers[i].name.c_str(), g_app.launcherIni.c_str());
        WritePrivateProfileStringW(L"Servers", kIp.c_str(), g_app.servers[i].ip.c_str(), g_app.launcherIni.c_str());
        WritePrivateProfileStringW(L"Servers", kPort.c_str(), pStr.c_str(), g_app.launcherIni.c_str());
    }
}

void loadLauncherIni() {
    std::wstring act = trimW(readIniStr(g_app.launcherIni, L"Runner", L"Active", L"Vodka"));
    if (act == L"Darner") g_app.activeRunner = RUNNER_DARNER;
    else if (act == L"Larp-AMD" || act == L"Larp") g_app.activeRunner = RUNNER_LARP_AMD;
    else if (act == L"Larp-Community" || act == L"Larp Community") g_app.activeRunner = RUNNER_LARP_COMMUNITY;
    else g_app.activeRunner = RUNNER_VODKA;

    for (int i = 0; i < RUNNER_COUNT; ++i) {
        RunnerConfig defCfg = detectDefaultRunner(i);
        std::wstring sec = std::wstring(L"Runner_") + kRunnerIniKeys[i];
        std::wstring mods = trimW(readIniStr(g_app.launcherIni, sec.c_str(), L"ModsDir", L""));
        if (mods.empty() && i == RUNNER_LARP_AMD) {
            mods = trimW(readIniStr(g_app.launcherIni, L"Runner_Larp", L"ModsDir", L""));
        }
        g_app.runners[i].modsDir = mods.empty() ? defCfg.modsDir : mods;
    }

    g_app.servers.clear();
    int count = GetPrivateProfileIntW(L"Servers", L"Count", 0, g_app.launcherIni.c_str());
    count = std::clamp(count, 0, 64);
    for (int i = 0; i < count; ++i) {
        std::wstring kName = L"Name" + std::to_wstring(i);
        std::wstring kIp = L"IP" + std::to_wstring(i);
        std::wstring kPort = L"Port" + std::to_wstring(i);
        std::wstring ip = trimW(readIniStr(g_app.launcherIni, L"Servers", kIp.c_str(), L""));
        if (ip.empty()) continue;
        ServerEntry e{};
        e.name = trimW(readIniStr(g_app.launcherIni, L"Servers", kName.c_str(), ip.c_str()));
        if (e.name.empty()) e.name = ip;
        e.ip = ip;
        int p = GetPrivateProfileIntW(L"Servers", kPort.c_str(), 7757, g_app.launcherIni.c_str());
        e.port = (p > 0 && p <= 65535) ? static_cast<uint16_t>(p) : 7757;
        g_app.servers.push_back(e);
    }

    if (g_app.servers.empty()) {
        g_app.servers.push_back({L"VI:MP GTA 6 (cloud.kaliw.com.br)", L"cloud.kaliw.com.br", 7757});
        g_app.servers.push_back({L"Servidor LAN Debian (10.70.100.54)", L"10.70.100.54", 7757});
        g_app.servers.push_back({L"Servidor Local (127.0.0.1)", L"127.0.0.1", 7788});
    }

    g_app.selectedIdx = GetPrivateProfileIntW(L"Launcher", L"SelectedServer", 0, g_app.launcherIni.c_str());
    if (g_app.selectedIdx < 0 || g_app.selectedIdx >= static_cast<int>(g_app.servers.size())) {
        g_app.selectedIdx = 0;
    }
}

// ---------------------------------------------------------------------------
// Network UDP Query (VI:MP Protocol 2 INFO + Legacy DMP6 Fallback)
// ---------------------------------------------------------------------------
PingResultMsg queryServerSync(const std::wstring& hostW, uint16_t port, size_t index, uint64_t gen) {
    PingResultMsg res{};
    res.generation = gen;
    res.index = index;
    res.maxPlayers = 32;

    std::string host = wideToUtf8(hostW);
    if (host.empty() || port == 0) return res;

    char portBuf[16]{};
    std::snprintf(portBuf, sizeof(portBuf), "%u", port);

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;

    addrinfo* resolved = nullptr;
    if (getaddrinfo(host.c_str(), portBuf, &hints, &resolved) != 0 || !resolved) {
        return res;
    }

    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET) {
        freeaddrinfo(resolved);
        return res;
    }

    u_long nb = 1;
    ioctlsocket(sock, FIONBIO, &nb);

    LARGE_INTEGER freq{}, t0{}, t1{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);

    uint8_t vimpInfoReq[11]{};
    vimpInfoReq[0] = 'V';
    vimpInfoReq[1] = 'M';
    vimpInfoReq[2] = 6;
    uint64_t tsVal = GetTickCount64();
    std::memcpy(vimpInfoReq + 3, &tsVal, sizeof(tsVal));
    sendto(sock, reinterpret_cast<const char*>(vimpInfoReq), sizeof(vimpInfoReq), 0,
           resolved->ai_addr, static_cast<int>(resolved->ai_addrlen));

    dmp::PktQuery query{};
    query.timestampMs = tsVal;
    sendto(sock, reinterpret_cast<const char*>(&query), sizeof(query), 0,
           resolved->ai_addr, static_cast<int>(resolved->ai_addrlen));
    freeaddrinfo(resolved);

    uint64_t deadline = GetTickCount64() + 1000;
    uint8_t buf[1024]{};

    while (true) {
        uint64_t now = GetTickCount64();
        if (now >= deadline) break;
        DWORD remMs = static_cast<DWORD>(deadline - now);

        fd_set rfds{};
        FD_ZERO(&rfds);
        FD_SET(sock, &rfds);
        timeval tv{};
        tv.tv_sec = static_cast<long>(remMs / 1000);
        tv.tv_usec = static_cast<long>((remMs % 1000) * 1000);

        int sel = select(0, &rfds, nullptr, nullptr, &tv);
        if (sel <= 0) break;

        sockaddr_in from{};
        int fromLen = sizeof(from);
        int n = recvfrom(sock, reinterpret_cast<char*>(buf), sizeof(buf), 0,
                         reinterpret_cast<sockaddr*>(&from), &fromLen);
        if (n <= 0) continue;

        QueryPerformanceCounter(&t1);
        int rtt = static_cast<int>(((t1.QuadPart - t0.QuadPart) * 1000LL) / std::max<LONGLONG>(1, freq.QuadPart));
        if (rtt < 1) rtt = 1;

        if (n >= 17 && buf[0] == 'V' && buf[1] == 'M' && buf[2] == 13) {
            uint16_t ver = 0;
            std::memcpy(&ver, buf + 11, sizeof(ver));
            uint8_t nameLen = buf[13];
            int pos = 14;
            if (nameLen <= 32 && pos + nameLen + 3 <= n) {
                std::wstring srvName = utf8ToWide(reinterpret_cast<const char*>(buf + pos), nameLen);
                pos += nameLen;
                uint8_t players = buf[pos];
                uint8_t maxP = buf[pos + 1];
                uint8_t hasSpawn = buf[pos + 2];

                res.online = true;
                res.pingMs = rtt;
                res.players = players;
                res.maxPlayers = maxP > 0 ? maxP : 32;
                res.remoteName = srvName;
                res.modeText = L"VI:MP v" + std::to_wstring(ver) + (hasSpawn ? L" (Freeroam)" : L"");
                closesocket(sock);
                return res;
            }
        }

        dmp::PacketHeader hdr{};
        if (dmp::validHeader(buf, n, &hdr) && hdr.type == dmp::PKT_QUERY_REPLY &&
            n >= static_cast<int>(sizeof(dmp::PktQueryReply))) {
            dmp::PktQueryReply rep{};
            std::memcpy(&rep, buf, sizeof(rep));
            rep.serverName[47] = '\0';
            rep.activeEvent[47] = '\0';
            res.online = true;
            res.pingMs = rtt;
            res.players = rep.playerCount;
            res.maxPlayers = rep.maxPlayers > 0 ? rep.maxPlayers : 32;
            res.remoteName = utf8ToWide(rep.serverName);
            res.modeText = rep.activeEvent[0] ? utf8ToWide(rep.activeEvent) : L"ViceMP";
            closesocket(sock);
            return res;
        }
    }

    closesocket(sock);
    return res;
}

// ---------------------------------------------------------------------------
// UI Synchronization & Server List Helpers
// ---------------------------------------------------------------------------
void updateServerRowUI(size_t idx) {
    if (!g_app.listServers || idx >= g_app.servers.size()) return;
    const ServerEntry& e = g_app.servers[idx];
    int row = static_cast<int>(idx);

    std::wstring addr = e.ip + L":" + std::to_wstring(e.port);
    std::wstring playersStr = e.queried ? (e.online ? (std::to_wstring(e.players) + L"/" + std::to_wstring(e.maxPlayers)) : L"-") : L"...";
    std::wstring pingStr = e.queried ? (e.online ? (std::to_wstring(e.pingMs) + L" ms") : L"-") : L"...";
    std::wstring modeStr = e.queried ? (e.online ? e.modeText : L"Sem resposta") : L"Consultando...";
    std::wstring statusStr = e.queried ? (e.online ? L"ONLINE" : L"OFFLINE") : L"VERIFICANDO";

    LVITEMW it{};
    it.mask = LVIF_TEXT;
    it.iItem = row;
    it.iSubItem = 0;
    it.pszText = const_cast<wchar_t*>(e.name.c_str());
    ListView_SetItem(g_app.listServers, &it);
    ListView_SetItemText(g_app.listServers, row, 1, const_cast<wchar_t*>(addr.c_str()));
    ListView_SetItemText(g_app.listServers, row, 2, const_cast<wchar_t*>(playersStr.c_str()));
    ListView_SetItemText(g_app.listServers, row, 3, const_cast<wchar_t*>(pingStr.c_str()));
    ListView_SetItemText(g_app.listServers, row, 4, const_cast<wchar_t*>(modeStr.c_str()));
    ListView_SetItemText(g_app.listServers, row, 5, const_cast<wchar_t*>(statusStr.c_str()));
}

void rebuildServerListUI() {
    if (!g_app.listServers) return;
    SendMessageW(g_app.listServers, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g_app.listServers);
    for (size_t i = 0; i < g_app.servers.size(); ++i) {
        LVITEMW it{};
        it.mask = LVIF_TEXT;
        it.iItem = static_cast<int>(i);
        it.iSubItem = 0;
        it.pszText = const_cast<wchar_t*>(g_app.servers[i].name.c_str());
        ListView_InsertItem(g_app.listServers, &it);
        updateServerRowUI(i);
    }
    if (g_app.selectedIdx >= 0 && g_app.selectedIdx < static_cast<int>(g_app.servers.size())) {
        ListView_SetItemState(g_app.listServers, g_app.selectedIdx, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(g_app.listServers, g_app.selectedIdx, FALSE);
    }
    SendMessageW(g_app.listServers, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_app.listServers, nullptr, TRUE);
}

void syncFieldsFromSelectedServer() {
    if (g_app.selectedIdx < 0 || g_app.selectedIdx >= static_cast<int>(g_app.servers.size())) return;
    const ServerEntry& e = g_app.servers[static_cast<size_t>(g_app.selectedIdx)];
    SetWindowTextW(g_app.editIp, e.ip.c_str());
    SetWindowTextW(g_app.editPort, std::to_wstring(e.port).c_str());
}

void applyVimpSettingsToUi(const VimpIniSettings& s, bool applyServerAddress) {
    if (applyServerAddress) {
        SetWindowTextW(g_app.editIp, s.serverIp.c_str());
        SetWindowTextW(g_app.editPort, std::to_wstring(s.port).c_str());
    }
    SetWindowTextW(g_app.editName, s.name.c_str());
    SetWindowTextW(g_app.editDelay, std::to_wstring(s.delayMs).c_str());
    SetWindowTextW(g_app.editTagRange, std::to_wstring(s.tagRange).c_str());
    SetWindowTextW(g_app.editModel, s.model.c_str());

    SendMessageW(g_app.chkTags, BM_SETCHECK, s.tags ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_app.chkPlayers, BM_SETCHECK, s.playersList ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_app.chkNotices, BM_SETCHECK, s.notices ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_app.chkDebug, BM_SETCHECK, s.debug ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_app.chkFreeroam, BM_SETCHECK, s.freeroam ? BST_CHECKED : BST_UNCHECKED, 0);

    int mvIdx = 0;
    if (s.move == L"task") mvIdx = 1;
    else if (s.move == L"set") mvIdx = 2;
    else if (s.move == L"blend") mvIdx = 3;
    SendMessageW(g_app.comboMove, CB_SETCURSEL, mvIdx, 0);

    int scIdx = 1;
    if (s.uiScale == L"0.75") scIdx = 0;
    else if (s.uiScale == L"1.25") scIdx = 2;
    else if (s.uiScale == L"1.5") scIdx = 3;
    else if (s.uiScale == L"2") scIdx = 4;
    SendMessageW(g_app.comboUiScale, CB_SETCURSEL, scIdx, 0);
}

VimpIniSettings collectVimpSettingsFromUi() {
    VimpIniSettings s{};
    s.serverIp = getWindowTextWStr(g_app.editIp);
    if (s.serverIp.empty()) s.serverIp = L"cloud.kaliw.com.br";

    int p = _wtoi(getWindowTextWStr(g_app.editPort).c_str());
    s.port = (p > 0 && p <= 65535) ? static_cast<uint16_t>(p) : 7757;

    s.name = getWindowTextWStr(g_app.editName);
    if (s.name.empty()) s.name = L"Wesley";
    if (s.name.size() > 31) s.name.resize(31);

    s.tags = (SendMessageW(g_app.chkTags, BM_GETCHECK, 0, 0) == BST_CHECKED);
    s.playersList = (SendMessageW(g_app.chkPlayers, BM_GETCHECK, 0, 0) == BST_CHECKED);
    s.notices = (SendMessageW(g_app.chkNotices, BM_GETCHECK, 0, 0) == BST_CHECKED);
    s.debug = (SendMessageW(g_app.chkDebug, BM_GETCHECK, 0, 0) == BST_CHECKED);
    s.freeroam = (SendMessageW(g_app.chkFreeroam, BM_GETCHECK, 0, 0) == BST_CHECKED);

    const wchar_t* moves[] = {L"lead", L"task", L"set", L"blend"};
    int mvSel = static_cast<int>(SendMessageW(g_app.comboMove, CB_GETCURSEL, 0, 0));
    s.move = (mvSel >= 0 && mvSel < 4) ? moves[mvSel] : L"lead";

    int d = _wtoi(getWindowTextWStr(g_app.editDelay).c_str());
    s.delayMs = std::clamp(d, 0, 1000);

    const wchar_t* scales[] = {L"0.75", L"1", L"1.25", L"1.5", L"2"};
    int scSel = static_cast<int>(SendMessageW(g_app.comboUiScale, CB_GETCURSEL, 0, 0));
    s.uiScale = (scSel >= 0 && scSel < 5) ? scales[scSel] : L"1";

    int tr = _wtoi(getWindowTextWStr(g_app.editTagRange).c_str());
    s.tagRange = std::clamp(tr > 0 ? tr : 150, 10, 2000);

    s.model = getWindowTextWStr(g_app.editModel);
    if (s.model.empty()) s.model = L"auto";
    return s;
}

void refreshModStatusLabel() {
    std::wstring modsDir = getWindowTextWStr(g_app.editModsDir);
    if (modsDir.empty()) {
        SetWindowTextW(g_app.lblModStatus, L"Selecione a pasta mods do runner.");
        return;
    }

    std::wstring asiPath = joinPath(modsDir, L"vimp.asi");
    std::wstring hookPath = joinPath(modsDir, L"ViceHook.dll");
    std::wstring iniPath = joinPath(modsDir, L"vimp.ini");

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    std::wstring asiStatus = L"AUSENTE";
    if (GetFileAttributesExW(asiPath.c_str(), GetFileExInfoStandard, &fad) && !(fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        uint64_t bytes = (static_cast<uint64_t>(fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
        asiStatus = L"OK (" + std::to_wstring(bytes / 1024) + L" KB)";
    }

    std::wstring hookStatus = fileExistsW(hookPath) ? L"OK" : L"AUSENTE";
    std::wstring iniStatus = fileExistsW(iniPath) ? L"OK" : L"Sera criado ao aplicar";

    std::wstring summary = std::wstring(L"[") + kRunnerNames[g_app.activeRunner] + L"]  vimp.asi: " + asiStatus +
                           L"   |   ViceHook.dll: " + hookStatus + L"\r\nvimp.ini: " + iniStatus;
    SetWindowTextW(g_app.lblModStatus, summary.c_str());
}

void selectRunner(int kind, bool savePrevious = true) {
    if (kind < 0 || kind >= RUNNER_COUNT) return;
    if (savePrevious) {
        g_app.runners[g_app.activeRunner].modsDir = getWindowTextWStr(g_app.editModsDir);
    }
    g_app.activeRunner = kind;
    SetWindowTextW(g_app.editModsDir, g_app.runners[kind].modsDir.c_str());

    std::wstring iniPath = joinPath(g_app.runners[kind].modsDir, L"vimp.ini");
    if (fileExistsW(iniPath)) {
        VimpIniSettings loaded = loadVimpIni(g_app.runners[kind].modsDir);
        applyVimpSettingsToUi(loaded, false);
    }

    for (int i = 0; i < RUNNER_COUNT; ++i) {
        InvalidateRect(g_app.btnRunner[i], nullptr, TRUE);
    }
    refreshModStatusLabel();
    saveLauncherIni();
    setStatus(std::wstring(L"Runner selecionado: ") + kRunnerNames[kind] + L" (" + g_app.runners[kind].modsDir + L")");
}

void startPingAllServers() {
    if (g_app.servers.empty()) return;
    uint64_t gen = ++g_app.pingGeneration;
    g_app.pingBusy.store(true);

    struct Target {
        size_t index;
        std::wstring ip;
        uint16_t port;
    };
    std::vector<Target> targets;
    targets.reserve(g_app.servers.size());
    for (size_t i = 0; i < g_app.servers.size(); ++i) {
        g_app.servers[i].queried = false;
        updateServerRowUI(i);
        targets.push_back({i, g_app.servers[i].ip, g_app.servers[i].port});
    }
    setStatus(L"Atualizando lista de servidores...");

    HWND targetHwnd = g_app.hwnd;
    std::thread([targets = std::move(targets), gen, targetHwnd]() {
        for (const auto& t : targets) {
            if (g_app.pingGeneration.load() != gen) break;
            PingResultMsg res = queryServerSync(t.ip, t.port, t.index, gen);
            auto* payload = new PingResultMsg(std::move(res));
            if (!PostMessageW(targetHwnd, WM_APP_PING_RESULT, 0, reinterpret_cast<LPARAM>(payload))) {
                delete payload;
                break;
            }
        }
        PostMessageW(targetHwnd, WM_APP_PING_DONE, static_cast<WPARAM>(gen), 0);
    }).detach();
}

void testServerOnlineOnce() {
    std::wstring ip = getWindowTextWStr(g_app.editIp);
    int p = _wtoi(getWindowTextWStr(g_app.editPort).c_str());
    uint16_t port = (p > 0 && p <= 65535) ? static_cast<uint16_t>(p) : 7757;
    if (ip.empty()) {
        setStatus(L"Informe o IP/Host do servidor para testar.");
        return;
    }

    uint64_t gen = ++g_app.singleTestGeneration;
    setStatus(L"Testando servidor " + ip + L":" + std::to_wstring(port) + L"...");

    HWND targetHwnd = g_app.hwnd;
    std::thread([ip, port, gen, targetHwnd]() {
        PingResultMsg res = queryServerSync(ip, port, 0, gen);
        auto* payload = new SingleTestMsg{gen, ip, port, std::move(res)};
        if (!PostMessageW(targetHwnd, WM_APP_SINGLE_TEST_RESULT, 0, reinterpret_cast<LPARAM>(payload))) {
            delete payload;
        }
    }).detach();
}

// ---------------------------------------------------------------------------
// Folder Picker & Mod File Management
// ---------------------------------------------------------------------------
int CALLBACK browseFolderCb(HWND hwnd, UINT uMsg, LPARAM, LPARAM lpData) {
    if (uMsg == BFFM_INITIALIZED && lpData != 0) {
        SendMessageW(hwnd, BFFM_SETSELECTIONW, TRUE, lpData);
    }
    return 0;
}

void browseModsFolder() {
    std::wstring cur = getWindowTextWStr(g_app.editModsDir);
    if (cur.empty()) cur = getLocalAppDataDir();

    BROWSEINFOW bi{};
    bi.hwndOwner = g_app.hwnd;
    bi.lpszTitle = L"Selecione a pasta 'mods' para este runner:";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;
    bi.lpfn = browseFolderCb;
    bi.lParam = cur.empty() ? 0 : reinterpret_cast<LPARAM>(cur.c_str());

    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (pidl) {
        wchar_t path[MAX_PATH]{};
        if (SHGetPathFromIDListW(pidl, path)) {
            SetWindowTextW(g_app.editModsDir, path);
            g_app.runners[g_app.activeRunner].modsDir = path;
            refreshModStatusLabel();
            saveLauncherIni();
            setStatus(std::wstring(L"Pasta mods do ") + kRunnerNames[g_app.activeRunner] + L" salva.");
        }
        CoTaskMemFree(pidl);
    }
}

bool saveCurrentVimpConfig(bool silentSuccess = false) {
    std::wstring modsDir = getWindowTextWStr(g_app.editModsDir);
    VimpIniSettings s = collectVimpSettingsFromUi();
    std::wstring err;
    if (!saveVimpIni(modsDir, s, &err)) {
        setStatus(err);
        MessageBoxW(g_app.hwnd, err.c_str(), L"ViceMP Launcher", MB_ICONERROR);
        return false;
    }

    saveLauncherIni();
    refreshModStatusLabel();
    if (!silentSuccess) {
        setStatus(std::wstring(L"Aplicado no vimp.ini do ") + kRunnerNames[g_app.activeRunner] +
                  L" (" + s.serverIp + L":" + std::to_wstring(s.port) + L")!");
    }
    return true;
}

void applySelectedServerAndConfig() {
    saveCurrentVimpConfig(false);
}

void openModsFolderInExplorer() {
    std::wstring modsDir = getWindowTextWStr(g_app.editModsDir);
    if (modsDir.empty()) return;
    ensureDirTreeW(modsDir);
    ShellExecuteW(g_app.hwnd, L"open", modsDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// ---------------------------------------------------------------------------
// Add Server Modal Popup
// ---------------------------------------------------------------------------
struct AddDialogState {
    HWND hwnd = nullptr;
    HWND editName = nullptr;
    HWND editIp = nullptr;
    HWND editPort = nullptr;
    HWND btnOk = nullptr;
    HWND btnCancel = nullptr;
    bool accepted = false;
    std::wstring outName;
    std::wstring outIp;
    uint16_t outPort = 7757;
};

void paintNeonButton(const DRAWITEMSTRUCT* dis, COLORREF fillCol, COLORREF borderCol, COLORREF textCol) {
    RECT rc = dis->rcItem;
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    bool pressed = (dis->itemState & ODS_SELECTED) != 0;
    bool disabled = (dis->itemState & ODS_DISABLED) != 0;

    COLORREF bg = disabled ? RGB(35, 42, 66)
                           : (pressed ? RGB(GetRValue(fillCol) * 4 / 5, GetGValue(fillCol) * 4 / 5, GetBValue(fillCol) * 4 / 5) : fillCol);
    COLORREF bd = disabled ? RGB(52, 62, 92) : borderCol;
    COLORREF fg = disabled ? RGB(130, 140, 170) : textCol;

    OpaqueDibSurface dib;
    HDC paintDc = dib.create(dis->hDC, w, h) ? dib.memDc : dis->hDC;
    RECT localRc{0, 0, w, h};
    RECT& drawRc = (paintDc == dib.memDc) ? localRc : rc;

    HBRUSH br = CreateSolidBrush(bg);
    FillRect(paintDc, &drawRc, br);
    DeleteObject(br);

    HPEN pen = CreatePen(PS_SOLID, 1, bd);
    HGDIOBJ oldPen = SelectObject(paintDc, pen);
    HGDIOBJ oldBr = SelectObject(paintDc, GetStockObject(NULL_BRUSH));
    Rectangle(paintDc, drawRc.left, drawRc.top, drawRc.right, drawRc.bottom);
    SelectObject(paintDc, oldBr);
    SelectObject(paintDc, oldPen);
    DeleteObject(pen);

    if (pressed) OffsetRect(&drawRc, 1, 1);

    wchar_t txt[128]{};
    GetWindowTextW(dis->hwndItem, txt, 128);
    SetBkMode(paintDc, TRANSPARENT);
    SetTextColor(paintDc, fg);
    HGDIOBJ oldFont = SelectObject(paintDc, g_app.fontBold ? g_app.fontBold : GetStockObject(DEFAULT_GUI_FONT));
    DrawTextW(paintDc, txt, -1, &drawRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(paintDc, oldFont);

    if (paintDc == dib.memDc) {
        dib.presentTo(dis->hDC, rc.left, rc.top);
    }
}

LRESULT CALLBACK addDlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* st = reinterpret_cast<AddDialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            st = reinterpret_cast<AddDialogState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            st->hwnd = hwnd;

            auto makeLabel = [&](const wchar_t* text, int x, int y, int w, int h) {
                HWND hCtrl = CreateWindowW(L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE,
                                           S(x), S(y), S(w), S(h), hwnd, nullptr, cs->hInstance, nullptr);
                SendMessageW(hCtrl, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontUi), TRUE);
            };
            auto makeEdit = [&](int id, const wchar_t* val, int x, int y, int w, int h, DWORD extra = 0) {
                HWND hCtrl = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", val,
                                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | extra,
                                             S(x), S(y), S(w), S(h), hwnd,
                                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), cs->hInstance, nullptr);
                SendMessageW(hCtrl, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontUi), TRUE);
                return hCtrl;
            };

            makeLabel(L"Nome do Servidor:", 18, 16, 240, 20);
            st->editName = makeEdit(IDC_ADD_NAME, L"VI:MP Amigos", 18, 38, 344, 24);

            makeLabel(L"IP ou Host (cloud.kaliw.com.br / LAN / VPN):", 18, 72, 344, 20);
            st->editIp = makeEdit(IDC_ADD_IP, L"cloud.kaliw.com.br", 18, 94, 240, 24);

            makeLabel(L"Porta UDP:", 270, 72, 92, 20);
            st->editPort = makeEdit(IDC_ADD_PORT, L"7757", 270, 94, 92, 24, ES_NUMBER);

            st->btnOk = CreateWindowW(L"BUTTON", L"Adicionar Servidor",
                                      WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                      S(142), S(136), S(128), S(32), hwnd,
                                      reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_ADD_OK)), cs->hInstance, nullptr);
            st->btnCancel = CreateWindowW(L"BUTTON", L"Cancelar",
                                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                          S(278), S(136), S(84), S(32), hwnd,
                                          reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_ADD_CANCEL)), cs->hInstance, nullptr);
            SetFocus(st->editName);
            return 0;
        }
        case WM_ERASEBKGND: {
            RECT rc{};
            GetClientRect(hwnd, &rc);
            FillRect(reinterpret_cast<HDC>(wp), &rc, g_app.brPanel);
            return 1;
        }
        case WM_CTLCOLORSTATIC:
            SetTextColor(reinterpret_cast<HDC>(wp), kColText);
            SetBkColor(reinterpret_cast<HDC>(wp), kColPanel);
            return reinterpret_cast<LRESULT>(g_app.brPanel);
        case WM_CTLCOLOREDIT:
            SetTextColor(reinterpret_cast<HDC>(wp), kColText);
            SetBkColor(reinterpret_cast<HDC>(wp), kColInput);
            return reinterpret_cast<LRESULT>(g_app.brInput);
        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if (dis->CtlID == IDC_ADD_OK) paintNeonButton(dis, kColPink, kColPinkHot, kColText);
            else paintNeonButton(dis, kColPanelAlt, kColBorder, kColText);
            return TRUE;
        }
        case WM_COMMAND: {
            int id = LOWORD(wp);
            if (id == IDC_ADD_OK) {
                if (st) {
                    st->outName = getWindowTextWStr(st->editName);
                    st->outIp = getWindowTextWStr(st->editIp);
                    int p = _wtoi(getWindowTextWStr(st->editPort).c_str());
                    if (st->outIp.empty()) {
                        MessageBoxW(hwnd, L"Informe o IP ou host do servidor.", L"Adicionar Servidor", MB_ICONWARNING);
                        return 0;
                    }
                    if (st->outName.empty()) st->outName = st->outIp;
                    st->outPort = (p > 0 && p <= 65535) ? static_cast<uint16_t>(p) : 7757;
                    st->accepted = true;
                }
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDC_ADD_CANCEL) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void openAddServerModal() {
    AddDialogState st{};
    RECT prc{};
    GetWindowRect(g_app.hwnd, &prc);
    int w = S(396);
    int h = S(222);
    int x = prc.left + ((prc.right - prc.left) - w) / 2;
    int y = prc.top + ((prc.bottom - prc.top) - h) / 2;

    EnableWindow(g_app.hwnd, FALSE);
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, kAddDlgClassName, L"Adicionar Servidor VI:MP",
                               WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE | WS_CLIPCHILDREN,
                               x, y, w, h, g_app.hwnd, nullptr, GetModuleHandleW(nullptr), &st);
    if (!dlg) {
        EnableWindow(g_app.hwnd, TRUE);
        return;
    }
    enableOpaqueDarkWindow(dlg);

    MSG msg{};
    while (IsWindow(dlg) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            DestroyWindow(dlg);
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            SendMessageW(dlg, WM_COMMAND, IDC_ADD_OK, 0);
            continue;
        }
        if (!IsDialogMessageW(dlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    EnableWindow(g_app.hwnd, TRUE);
    SetForegroundWindow(g_app.hwnd);

    if (st.accepted) {
        ServerEntry e{};
        e.name = st.outName;
        e.ip = st.outIp;
        e.port = st.outPort;
        g_app.servers.push_back(e);
        g_app.selectedIdx = static_cast<int>(g_app.servers.size() - 1);
        rebuildServerListUI();
        syncFieldsFromSelectedServer();
        saveLauncherIni();
        startPingAllServers();
        setStatus(L"Servidor adicionado: " + e.name + L" (" + e.ip + L":" + std::to_wstring(e.port) + L")");
    }
}

void removeSelectedServer() {
    if (g_app.servers.size() <= 1) {
        MessageBoxW(g_app.hwnd, L"Mantenha pelo menos 1 servidor na lista.", L"ViceMP Launcher", MB_ICONINFORMATION);
        return;
    }
    if (g_app.selectedIdx < 0 || g_app.selectedIdx >= static_cast<int>(g_app.servers.size())) return;

    std::wstring removedName = g_app.servers[static_cast<size_t>(g_app.selectedIdx)].name;
    g_app.servers.erase(g_app.servers.begin() + g_app.selectedIdx);
    if (g_app.selectedIdx >= static_cast<int>(g_app.servers.size())) {
        g_app.selectedIdx = static_cast<int>(g_app.servers.size()) - 1;
    }
    rebuildServerListUI();
    syncFieldsFromSelectedServer();
    saveLauncherIni();
    setStatus(L"Servidor removido: " + removedName);
}

// ---------------------------------------------------------------------------
// Custom Opaque 32-bit DIB Paint (Header Banner + Hero Artwork + Cards)
// ---------------------------------------------------------------------------
void paintHeaderAndCards(HDC outDc, const RECT& clientRc) {
    int cw = clientRc.right - clientRc.left;
    int ch = clientRc.bottom - clientRc.top;
    if (cw <= 0 || ch <= 0) return;

    OpaqueDibSurface dib;
    HDC hdc = dib.create(outDc, cw, ch) ? dib.memDc : outDc;

    HBRUSH bgBr = g_app.brBg ? g_app.brBg : CreateSolidBrush(kColBg);
    FillRect(hdc, &clientRc, bgBr);

    // 1. GTA VI Sunset Header Banner (0..S(84))
    int hdrH = S(84);
    for (int y = 0; y < hdrH; ++y) {
        float t = static_cast<float>(y) / static_cast<float>(std::max(1, hdrH - 1));
        int r = static_cast<int>(16.0f + t * 22.0f + (1.0f - std::fabs(t - 0.58f) * 1.6f) * 18.0f);
        int g = static_cast<int>(14.0f + (1.0f - t) * 12.0f);
        int b = static_cast<int>(42.0f + (1.0f - t) * 32.0f);
        RECT lineRc{0, y, clientRc.right, y + 1};
        HBRUSH lineBr = CreateSolidBrush(RGB(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255)));
        FillRect(hdc, &lineRc, lineBr);
        DeleteObject(lineBr);
    }

    int glowStart = clientRc.right - S(420);
    for (int x = std::max(0, glowStart); x < clientRc.right; ++x) {
        float u = static_cast<float>(x - glowStart) / static_cast<float>(std::max(1, S(420)));
        int r = static_cast<int>(38 + u * 188);
        int g = static_cast<int>(18 + u * 64 * u);
        int b = static_cast<int>(76 + (1.0f - u) * 52 + u * 24);
        RECT stripe{x, 0, x + 1, S(18)};
        HBRUSH sBr = CreateSolidBrush(RGB(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255)));
        FillRect(hdc, &stripe, sBr);
        DeleteObject(sBr);
    }

    RECT divPink{0, hdrH - S(4), clientRc.right / 2, hdrH - S(2)};
    HBRUSH pinkBr = CreateSolidBrush(kColPink);
    FillRect(hdc, &divPink, pinkBr);
    DeleteObject(pinkBr);

    RECT divCyan{clientRc.right / 2, hdrH - S(4), clientRc.right, hdrH - S(2)};
    HBRUSH cyanBr = CreateSolidBrush(kColCyan);
    FillRect(hdc, &divCyan, cyanBr);
    DeleteObject(cyanBr);

    SetBkMode(hdc, TRANSPARENT);
    HGDIOBJ oldFont = SelectObject(hdc, g_app.fontTitle);
    RECT rTitleMeasure{0, 0, S(400), S(60)};
    DrawTextW(hdc, L"VICE", -1, &rTitleMeasure, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
    int viceW = rTitleMeasure.right - rTitleMeasure.left;

    SetTextColor(hdc, kColPinkHot);
    RECT rTitleShadow{S(21), S(15), S(21) + viceW + S(8), S(56)};
    DrawTextW(hdc, L"VICE", -1, &rTitleShadow, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

    SetTextColor(hdc, kColText);
    RECT rTitleMain{S(20), S(14), S(20) + viceW + S(8), S(54)};
    DrawTextW(hdc, L"VICE", -1, &rTitleMain, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
    SetTextColor(hdc, kColCyan);
    RECT rTitleMp{S(20) + viceW + S(2), S(14), S(320), S(54)};
    DrawTextW(hdc, L"MP", -1, &rTitleMp, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

    SelectObject(hdc, g_app.fontSub);
    SetTextColor(hdc, kColOrange);
    RECT rSub{S(22), S(52), S(680), S(74)};
    DrawTextW(hdc, L"VI:MP SERVER MONITOR & CONFIG  •  DARNER / LARP-AMD / LARP COMMUNITY / VODKA", -1, &rSub, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

    RECT rBadge{clientRc.right - S(254), S(24), clientRc.right - S(18), S(54)};
    HBRUSH badgeBr = CreateSolidBrush(RGB(14, 18, 34));
    FillRect(hdc, &rBadge, badgeBr);
    DeleteObject(badgeBr);
    HPEN badgePen = CreatePen(PS_SOLID, 1, kColCyan);
    HGDIOBJ oldPen = SelectObject(hdc, badgePen);
    HGDIOBJ oldBr = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, rBadge.left, rBadge.top, rBadge.right, rBadge.bottom);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(badgePen);

    SelectObject(hdc, g_app.fontBold);
    SetTextColor(hdc, kColCyan);
    DrawTextW(hdc, kLauncherVersion, -1, &rBadge, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    // 2. Hero Squad Artwork Card (1:1 246x246)
    {
        RECT artOuter{S(16), S(95), S(16 + 246), S(95 + 246)};
        HBRUSH pinkBr2 = CreateSolidBrush(kColPinkHot);
        HBRUSH cyanBr2 = CreateSolidBrush(kColCyan);
        RECT topBorder{artOuter.left, artOuter.top, artOuter.right, (artOuter.top + artOuter.bottom) / 2};
        RECT botBorder{artOuter.left, (artOuter.top + artOuter.bottom) / 2, artOuter.right, artOuter.bottom};
        FillRect(hdc, &topBorder, pinkBr2);
        FillRect(hdc, &botBorder, cyanBr2);
        DeleteObject(pinkBr2);
        DeleteObject(cyanBr2);

        RECT artInner = artOuter;
        InflateRect(&artInner, -S(2), -S(2));
        FillRect(hdc, &artInner, g_app.brPanel);

        if (g_app.hSquadBmp && g_app.squadBmpW > 0 && g_app.squadBmpH > 0) {
            HDC memDc = CreateCompatibleDC(hdc);
            if (memDc) {
                HGDIOBJ oldBmp = SelectObject(memDc, g_app.hSquadBmp);
                int prevMode = SetStretchBltMode(hdc, HALFTONE);
                SetBrushOrgEx(hdc, 0, 0, nullptr);
                StretchBlt(hdc, artInner.left, artInner.top,
                           artInner.right - artInner.left, artInner.bottom - artInner.top,
                           memDc, 0, 0, g_app.squadBmpW, g_app.squadBmpH, SRCCOPY);
                SetStretchBltMode(hdc, prevMode);
                SelectObject(memDc, oldBmp);
                DeleteDC(memDc);
            }
        }
    }

    // 3. Config Cards (Solid Panels)
    auto drawCard = [&](int x, int y, int w, int h, const wchar_t* caption, COLORREF accent) {
        RECT card{S(x), S(y), S(x + w), S(y + h)};
        FillRect(hdc, &card, g_app.brPanel);
        HPEN pen = CreatePen(PS_SOLID, 1, kColBorder);
        HGDIOBJ op = SelectObject(hdc, pen);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, card.left, card.top, card.right, card.bottom);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(pen);

        RECT bar{card.left, card.top, card.left + S(4), card.bottom};
        HBRUSH aBr = CreateSolidBrush(accent);
        FillRect(hdc, &bar, aBr);
        DeleteObject(aBr);

        RECT capRc{card.left + S(14), card.top + S(8), card.right - S(12), card.top + S(26)};
        SelectObject(hdc, g_app.fontBold);
        SetTextColor(hdc, accent);
        DrawTextW(hdc, caption, -1, &capRc, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
    };

    drawCard(16, 350, kClientW - 32, 144, L"CONFIGURACAO DO MOD VI:MP (vimp.ini)", kColPinkHot);
    drawCard(16, 504, kClientW - 32, 128, L"RUNNER (DARNER / LARP-AMD / LARP COMMUNITY / VODKA) & PASTA MODS", kColCyan);

    SelectObject(hdc, oldFont);

    if (hdc == dib.memDc) {
        dib.presentTo(outDc, 0, 0);
    }
}

// ---------------------------------------------------------------------------
// Main Window Procedure
// ---------------------------------------------------------------------------
LRESULT CALLBACK mainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            g_app.hwnd = hwnd;
            HINSTANCE hInst = reinterpret_cast<CREATESTRUCTW*>(lp)->hInstance;

            HDC hdc = GetDC(hwnd);
            g_app.dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSY) : 96;
            if (hdc) ReleaseDC(hwnd, hdc);

            auto makeFont = [](int pt, int weight, const wchar_t* face) {
                return CreateFontW(-MulDiv(pt, g_app.dpi, 72), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
            };
            g_app.fontUi = makeFont(9, FW_NORMAL, L"Segoe UI");
            g_app.fontBold = makeFont(9, FW_SEMIBOLD, L"Segoe UI");
            g_app.fontTitle = makeFont(22, FW_HEAVY, L"Segoe UI");
            g_app.fontSub = makeFont(9, FW_BOLD, L"Segoe UI");
            g_app.fontMono = makeFont(9, FW_NORMAL, L"Consolas");

            g_app.brBg = CreateSolidBrush(kColBg);
            g_app.brPanel = CreateSolidBrush(kColPanel);
            g_app.brInput = CreateSolidBrush(kColInput);

            g_app.hSquadBmp = static_cast<HBITMAP>(
                LoadImageW(hInst, MAKEINTRESOURCEW(IDB_SQUAD_ART), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
            if (g_app.hSquadBmp) {
                BITMAP bm{};
                if (GetObjectW(g_app.hSquadBmp, sizeof(bm), &bm) > 0) {
                    g_app.squadBmpW = bm.bmWidth;
                    g_app.squadBmpH = bm.bmHeight;
                }
            }

            g_app.launcherIni = joinPath(g_app.exeDir, L"ViceMPLauncher.ini");
            loadLauncherIni();

            const RunnerConfig& curRun = g_app.runners[g_app.activeRunner];
            VimpIniSettings modCfg = loadVimpIni(curRun.modsDir);

            auto makeLabel = [&](const wchar_t* text, int x, int y, int w, int h, int id = 0,
                                 HFONT f = nullptr, DWORD extraStyle = SS_CENTERIMAGE) {
                HWND hCtrl = CreateWindowW(L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT | extraStyle,
                                           S(x), S(y), S(w), S(h), hwnd,
                                           reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
                SendMessageW(hCtrl, WM_SETFONT, reinterpret_cast<WPARAM>(f ? f : g_app.fontUi), TRUE);
                return hCtrl;
            };
            auto makeEdit = [&](int id, const wchar_t* text, int x, int y, int w, int h, DWORD extra = 0) {
                HWND hCtrl = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text,
                                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | extra,
                                             S(x), S(y), S(w), S(h), hwnd,
                                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
                SendMessageW(hCtrl, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontUi), TRUE);
                return hCtrl;
            };
            auto makeBtn = [&](int id, const wchar_t* text, int x, int y, int w, int h) {
                return CreateWindowW(L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                     S(x), S(y), S(w), S(h), hwnd,
                                     reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
            };
            auto makeCheck = [&](int id, const wchar_t* text, int x, int y, int w, bool checked) {
                HWND hCtrl = CreateWindowW(L"BUTTON", text,
                                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                           S(x), S(y), S(w), S(22), hwnd,
                                           reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInst, nullptr);
                SendMessageW(hCtrl, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontUi), TRUE);
                disableControlTheme(hCtrl);
                SendMessageW(hCtrl, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
                return hCtrl;
            };

            // Top Toolbar right of hero artwork (x = 276..1084, y = 95..127)
            makeLabel(L"Apelido:", 276, 98, 60, 26, 0, g_app.fontBold, SS_CENTERIMAGE);
            g_app.editName = makeEdit(IDC_EDIT_NAME, modCfg.name.c_str(), 340, 99, 166, 24);
            g_app.btnApplyIni = makeBtn(IDC_BTN_APPLY_INI, L"Aplicar no vimp.ini", 516, 95, 166, 32);
            g_app.btnAdd = makeBtn(IDC_BTN_ADD_SRV, L"+ Adicionar", 690, 95, 122, 32);
            g_app.btnDel = makeBtn(IDC_BTN_DEL_SRV, L"Remover", 820, 95, 104, 32);
            g_app.btnRefresh = makeBtn(IDC_BTN_REFRESH, L"Atualizar Lista", 932, 95, 152, 32);

            // Server Browser ListView (y = 136..341)
            g_app.listServers = CreateWindowExW(
                WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                S(276), S(136), S(808), S(205), hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_LIST_SERVERS)), hInst, nullptr);
            SendMessageW(g_app.listServers, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontUi), TRUE);
            ListView_SetExtendedListViewStyle(g_app.listServers,
                                              LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_GRIDLINES);
            ListView_SetBkColor(g_app.listServers, kColRowEven);
            ListView_SetTextBkColor(g_app.listServers, kColRowEven);
            ListView_SetTextColor(g_app.listServers, kColText);

            g_origListProc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(g_app.listServers, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(listViewSubProc)));
            if (HWND hdr = ListView_GetHeader(g_app.listServers)) {
                disableControlTheme(hdr);
                SendMessageW(hdr, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontBold), TRUE);
            }

            auto addCol = [&](int idx, const wchar_t* title, int width) {
                LVCOLUMNW col{};
                col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
                col.pszText = const_cast<wchar_t*>(title);
                col.cx = S(width);
                col.iSubItem = idx;
                ListView_InsertColumn(g_app.listServers, idx, &col);
            };
            addCol(0, L"Servidor", 212);
            addCol(1, L"IP : Porta", 154);
            addCol(2, L"Jogadores", 86);
            addCol(3, L"Ping", 70);
            addCol(4, L"Modo / Protocolo", 186);
            addCol(5, L"Status", 96);

            // Card 1: VI:MP vimp.ini Configuration (y = 350..494)
            makeLabel(L"IP / Host:", 30, 380, 68, 24);
            g_app.editIp = makeEdit(IDC_EDIT_IP, modCfg.serverIp.c_str(), 100, 380, 210, 24);

            makeLabel(L"Porta:", 324, 380, 44, 24);
            g_app.editPort = makeEdit(IDC_EDIT_PORT, std::to_wstring(modCfg.port).c_str(), 370, 380, 66, 24, ES_NUMBER);

            makeLabel(L"Movimento:", 452, 380, 76, 24);
            g_app.comboMove = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                            S(530), S(380), S(104), S(120), hwnd,
                                            reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_COMBO_MOVE)), hInst, nullptr);
            SendMessageW(g_app.comboMove, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontUi), TRUE);
            SendMessageW(g_app.comboMove, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"lead"));
            SendMessageW(g_app.comboMove, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"task"));
            SendMessageW(g_app.comboMove, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"set"));
            SendMessageW(g_app.comboMove, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"blend"));

            makeLabel(L"Delay ms:", 650, 380, 66, 24);
            g_app.editDelay = makeEdit(IDC_EDIT_DELAY, L"120", 718, 380, 66, 24, ES_NUMBER);

            makeLabel(L"Escala UI:", 802, 380, 66, 24);
            g_app.comboUiScale = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                               S(870), S(380), S(90), S(130), hwnd,
                                               reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_COMBO_UISCALE)), hInst, nullptr);
            SendMessageW(g_app.comboUiScale, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.fontUi), TRUE);
            SendMessageW(g_app.comboUiScale, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"0.75"));
            SendMessageW(g_app.comboUiScale, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"1"));
            SendMessageW(g_app.comboUiScale, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"1.25"));
            SendMessageW(g_app.comboUiScale, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"1.5"));
            SendMessageW(g_app.comboUiScale, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"2"));

            g_app.chkTags = makeCheck(IDC_CHK_TAGS, L"Tags (Nomes)", 30, 416, 134, true);
            g_app.chkPlayers = makeCheck(IDC_CHK_PLAYERS, L"Lista F3", 174, 416, 106, true);
            g_app.chkNotices = makeCheck(IDC_CHK_NOTICES, L"Avisos", 290, 416, 94, true);
            g_app.chkDebug = makeCheck(IDC_CHK_DEBUG, L"Debug F11", 394, 416, 114, false);
            g_app.chkFreeroam = makeCheck(IDC_CHK_FREEROAM, L"Freeroam (sem historia/policia)", 520, 416, 260, false);

            makeLabel(L"Alcance Tags (m):", 30, 450, 120, 24);
            g_app.editTagRange = makeEdit(IDC_EDIT_TAGRANGE, L"150", 152, 450, 74, 24, ES_NUMBER);

            makeLabel(L"Modelo Ped:", 244, 450, 86, 24);
            g_app.editModel = makeEdit(IDC_EDIT_MODEL, L"auto", 332, 450, 260, 24);

            g_app.btnPingOne = makeBtn(IDC_BTN_PING_ONE, L"Testar Servidor Online", 790, 447, 280, 30);

            // Card 2: Runner Selector + Mods Folder (y = 504..632)
            makeLabel(L"Runner:", 30, 534, 62, 26, 0, g_app.fontBold);
            g_app.btnRunner[RUNNER_DARNER] = makeBtn(IDC_BTN_RUN_DARNER, L"Darner", 98, 532, 100, 28);
            g_app.btnRunner[RUNNER_LARP_AMD] = makeBtn(IDC_BTN_RUN_LARP_AMD, L"Larp-AMD", 206, 532, 114, 28);
            g_app.btnRunner[RUNNER_LARP_COMMUNITY] = makeBtn(IDC_BTN_RUN_LARP_COMMUNITY, L"Larp Community", 328, 532, 146, 28);
            g_app.btnRunner[RUNNER_VODKA] = makeBtn(IDC_BTN_RUN_VODKA, L"Vodka", 482, 532, 100, 28);
            makeLabel(L"Cada runner salva sua propria pasta mods separadamente.", 596, 534, 474, 24, 0, g_app.fontUi);

            makeLabel(L"Pasta mods do Runner:", 30, 566, 146, 24);
            g_app.editModsDir = makeEdit(IDC_EDIT_MODS_DIR, curRun.modsDir.c_str(), 180, 566, 764, 24);
            g_app.btnBrowseMods = makeBtn(IDC_BTN_BROWSE_MODS, L"Procurar...", 956, 565, 114, 26);

            g_app.lblModStatus = makeLabel(L"Verificando arquivos...", 30, 594, 840, 34, IDC_LBL_MOD_STATUS, g_app.fontMono, 0);
            g_app.btnOpenMods = makeBtn(IDC_BTN_OPEN_MODS, L"Abrir Pasta Mods", 886, 596, 184, 28);

            // Footer Status (y = 644)
            g_app.lblStatus = makeLabel(L"Pronto. Selecione o servidor, o runner e clique em 'Aplicar no vimp.ini'.",
                                        18, 642, kClientW - 36, 24, IDC_LBL_STATUS, g_app.fontBold, SS_CENTERIMAGE | SS_ENDELLIPSIS);

            applyVimpSettingsToUi(modCfg, false);
            rebuildServerListUI();
            if (!fileExistsW(joinPath(curRun.modsDir, L"vimp.ini"))) {
                syncFieldsFromSelectedServer();
            }
            refreshModStatusLabel();
            startPingAllServers();

            SetTimer(hwnd, IDT_OPAQUE_FIX, 250, nullptr);
            return 0;
        }
        case WM_SHOWWINDOW:
        case WM_ACTIVATE:
        case WM_DWMCOMPOSITIONCHANGED:
            enableOpaqueDarkWindow(hwnd);
            break;
        case WM_TIMER:
            if (wp == IDT_OPAQUE_FIX) {
                KillTimer(hwnd, IDT_OPAQUE_FIX);
                enableOpaqueDarkWindow(hwnd);
                InvalidateRect(hwnd, nullptr, TRUE);
                return 0;
            }
            break;
        case WM_ERASEBKGND: {
            RECT rc{};
            GetClientRect(hwnd, &rc);
            FillRect(reinterpret_cast<HDC>(wp), &rc, g_app.brBg ? g_app.brBg : reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            return 1;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            paintHeaderAndCards(hdc, rc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HWND ctrl = reinterpret_cast<HWND>(lp);
            HDC hdc = reinterpret_cast<HDC>(wp);
            int id = GetDlgCtrlID(ctrl);
            if (id == IDC_LBL_STATUS) {
                SetTextColor(hdc, kColCyan);
                SetBkColor(hdc, kColBg);
                return reinterpret_cast<LRESULT>(g_app.brBg);
            }
            if (ctrl == g_app.lblModStatus) {
                SetTextColor(hdc, kColMuted);
                SetBkColor(hdc, kColPanel);
                return reinterpret_cast<LRESULT>(g_app.brPanel);
            }
            RECT rc{};
            GetWindowRect(ctrl, &rc);
            MapWindowPoints(nullptr, hwnd, reinterpret_cast<POINT*>(&rc), 2);
            if (rc.top < S(136) || rc.top >= S(636)) {
                SetTextColor(hdc, kColText);
                SetBkColor(hdc, kColBg);
                return reinterpret_cast<LRESULT>(g_app.brBg);
            }
            SetTextColor(hdc, kColText);
            SetBkColor(hdc, kColPanel);
            return reinterpret_cast<LRESULT>(g_app.brPanel);
        }
        case WM_CTLCOLORBTN: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            SetTextColor(hdc, kColText);
            SetBkColor(hdc, kColPanel);
            return reinterpret_cast<LRESULT>(g_app.brPanel);
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            SetTextColor(hdc, kColText);
            SetBkColor(hdc, kColInput);
            return reinterpret_cast<LRESULT>(g_app.brInput);
        }
        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            switch (dis->CtlID) {
                case IDC_BTN_APPLY_INI:
                    paintNeonButton(dis, kColPink, kColPinkHot, kColText);
                    return TRUE;
                case IDC_BTN_PING_ONE:
                    paintNeonButton(dis, RGB(14, 116, 144), kColCyan, kColText);
                    return TRUE;
                case IDC_BTN_RUN_DARNER:
                case IDC_BTN_RUN_LARP_AMD:
                case IDC_BTN_RUN_LARP_COMMUNITY:
                case IDC_BTN_RUN_VODKA: {
                    int idx = static_cast<int>(dis->CtlID) - IDC_BTN_RUN_DARNER;
                    if (idx == g_app.activeRunner) {
                        paintNeonButton(dis, kColPink, kColCyan, RGB(255, 255, 255));
                    } else {
                        paintNeonButton(dis, kColPanelAlt, kColBorder, kColMuted);
                    }
                    return TRUE;
                }
                case IDC_BTN_ADD_SRV:
                case IDC_BTN_REFRESH:
                case IDC_BTN_BROWSE_MODS:
                case IDC_BTN_OPEN_MODS:
                    paintNeonButton(dis, kColPanelAlt, kColBorder, kColText);
                    return TRUE;
                case IDC_BTN_DEL_SRV:
                    paintNeonButton(dis, RGB(76, 22, 38), kColRed, kColText);
                    return TRUE;
            }
            break;
        }
        case WM_NOTIFY: {
            auto* nm = reinterpret_cast<const NMHDR*>(lp);
            if (nm->hwndFrom == g_app.listServers) {
                if (nm->code == NM_CUSTOMDRAW) {
                    auto* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(lp);
                    if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                    if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) return CDRF_NOTIFYSUBITEMDRAW;
                    if (cd->nmcd.dwDrawStage == (CDDS_ITEMPREPAINT | CDDS_SUBITEM)) {
                        int item = static_cast<int>(cd->nmcd.dwItemSpec);
                        bool sel = (ListView_GetItemState(g_app.listServers, item, LVIS_SELECTED) & LVIS_SELECTED) != 0;
                        cd->clrTextBk = sel ? kColRowSel : ((item % 2 == 0) ? kColRowEven : kColRowOdd);
                        cd->clrText = kColText;
                        if (item >= 0 && item < static_cast<int>(g_app.servers.size())) {
                            const ServerEntry& e = g_app.servers[static_cast<size_t>(item)];
                            if (cd->iSubItem == 5 && e.queried) {
                                cd->clrText = e.online ? kColGreen : kColRed;
                            } else if (cd->iSubItem == 3 && e.queried && e.online) {
                                cd->clrText = (e.pingMs <= 80) ? kColCyan : kColOrange;
                            } else if (cd->iSubItem == 0 && e.online) {
                                cd->clrText = RGB(255, 255, 255);
                            }
                        }
                        return CDRF_NEWFONT;
                    }
                } else if (nm->code == LVN_ITEMCHANGED) {
                    auto* lv = reinterpret_cast<const NMLISTVIEW*>(lp);
                    if ((lv->uNewState & LVIS_SELECTED) && lv->iItem >= 0) {
                        g_app.selectedIdx = lv->iItem;
                        syncFieldsFromSelectedServer();
                    }
                } else if (nm->code == NM_DBLCLK) {
                    applySelectedServerAndConfig();
                }
            }
            break;
        }
        case WM_COMMAND: {
            int id = LOWORD(wp);
            int code = HIWORD(wp);
            if (id == IDC_EDIT_MODS_DIR && code == EN_CHANGE) {
                g_app.runners[g_app.activeRunner].modsDir = getWindowTextWStr(g_app.editModsDir);
                refreshModStatusLabel();
                return 0;
            }
            switch (id) {
                case IDC_BTN_APPLY_INI:
                    applySelectedServerAndConfig();
                    return 0;
                case IDC_BTN_ADD_SRV:
                    openAddServerModal();
                    return 0;
                case IDC_BTN_DEL_SRV:
                    removeSelectedServer();
                    return 0;
                case IDC_BTN_REFRESH:
                    startPingAllServers();
                    return 0;
                case IDC_BTN_PING_ONE:
                    testServerOnlineOnce();
                    return 0;
                case IDC_BTN_RUN_DARNER:
                    selectRunner(RUNNER_DARNER);
                    return 0;
                case IDC_BTN_RUN_LARP_AMD:
                    selectRunner(RUNNER_LARP_AMD);
                    return 0;
                case IDC_BTN_RUN_LARP_COMMUNITY:
                    selectRunner(RUNNER_LARP_COMMUNITY);
                    return 0;
                case IDC_BTN_RUN_VODKA:
                    selectRunner(RUNNER_VODKA);
                    return 0;
                case IDC_BTN_BROWSE_MODS:
                    browseModsFolder();
                    return 0;
                case IDC_BTN_OPEN_MODS:
                    openModsFolderInExplorer();
                    return 0;
            }
            break;
        }
        case WM_APP_PING_RESULT: {
            auto* res = reinterpret_cast<PingResultMsg*>(lp);
            if (res) {
                if (res->generation == g_app.pingGeneration.load() && res->index < g_app.servers.size()) {
                    ServerEntry& e = g_app.servers[res->index];
                    e.queried = true;
                    e.online = res->online;
                    e.pingMs = res->pingMs;
                    e.players = res->players;
                    e.maxPlayers = res->maxPlayers;
                    e.modeText = res->modeText;
                    updateServerRowUI(res->index);
                }
                delete res;
            }
            return 0;
        }
        case WM_APP_PING_DONE: {
            if (static_cast<uint64_t>(wp) == g_app.pingGeneration.load()) {
                g_app.pingBusy.store(false);
                int onCnt = 0;
                for (const auto& s : g_app.servers) {
                    if (s.online) ++onCnt;
                }
                setStatus(L"Lista de servidores atualizada (" + std::to_wstring(onCnt) + L"/" +
                          std::to_wstring(g_app.servers.size()) + L" online).");
            }
            return 0;
        }
        case WM_APP_SINGLE_TEST_RESULT: {
            auto* msg = reinterpret_cast<SingleTestMsg*>(lp);
            if (msg) {
                if (msg->generation == g_app.singleTestGeneration.load()) {
                    for (size_t i = 0; i < g_app.servers.size(); ++i) {
                        if (g_app.servers[i].ip == msg->ip && g_app.servers[i].port == msg->port) {
                            ServerEntry& e = g_app.servers[i];
                            e.queried = true;
                            e.online = msg->result.online;
                            e.pingMs = msg->result.pingMs;
                            e.players = msg->result.players;
                            e.maxPlayers = msg->result.maxPlayers;
                            e.modeText = msg->result.modeText;
                            updateServerRowUI(i);
                        }
                    }
                    if (msg->result.online) {
                        setStatus(L"Servidor ONLINE: " + msg->ip + L":" + std::to_wstring(msg->port) + L" (" +
                                  std::to_wstring(msg->result.pingMs) + L" ms | " +
                                  std::to_wstring(msg->result.players) + L"/" +
                                  std::to_wstring(msg->result.maxPlayers) + L" jogadores)");
                    } else {
                        setStatus(L"Servidor OFFLINE: " + msg->ip + L":" + std::to_wstring(msg->port) +
                                  L" (sem resposta UDP)");
                    }
                }
                delete msg;
            }
            return 0;
        }
        case WM_CLOSE:
            KillTimer(hwnd, IDT_OPAQUE_FIX);
            saveLauncherIni();
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (g_app.fontUi) DeleteObject(g_app.fontUi);
            if (g_app.fontBold) DeleteObject(g_app.fontBold);
            if (g_app.fontTitle) DeleteObject(g_app.fontTitle);
            if (g_app.fontSub) DeleteObject(g_app.fontSub);
            if (g_app.fontMono) DeleteObject(g_app.fontMono);
            if (g_app.brBg) DeleteObject(g_app.brBg);
            if (g_app.brPanel) DeleteObject(g_app.brPanel);
            if (g_app.brInput) DeleteObject(g_app.brInput);
            if (g_app.hSquadBmp) DeleteObject(g_app.hSquadBmp);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// Headless Self-Test (--selftest <tempModsDir> <ip> <port>)
// ---------------------------------------------------------------------------
int runSelfTest(const std::wstring& tempModsDir, const std::wstring& ip, uint16_t port) {
    if (!ensureDirTreeW(tempModsDir)) return 10;

    std::wstring ini = joinPath(tempModsDir, L"vimp.ini");
    {
        FILE* f = _wfopen(ini.c_str(), L"wb");
        if (!f) return 11;
        static const char kSeed[] =
            "[vimp]\r\n"
            "server=10.0.0.1:7788\r\n"
            "name=Antigo\r\n"
            "fallback_model=32EDCFD0174003E8\r\n"
            "tag_height=1.5\r\n"
            "tags=1\r\n"
            "players_list=1\r\n"
            "notices=1\r\n"
            "debug=0\r\n"
            "freeroam=0\r\n"
            "move=lead\r\n"
            "delay_ms=120\r\n"
            "ui_scale=1\r\n"
            "tag_range=150\r\n"
            "model=auto\r\n";
        std::fwrite(kSeed, 1, sizeof(kSeed) - 1, f);
        std::fclose(f);
    }

    VimpIniSettings updated{};
    updated.serverIp = ip;
    updated.port = port;
    updated.name = L"VodkaTester";
    updated.tags = false;
    updated.playersList = true;
    updated.notices = false;
    updated.debug = true;
    updated.freeroam = true;
    updated.move = L"task";
    updated.delayMs = 95;
    updated.uiScale = L"1.25";
    updated.tagRange = 220;
    updated.model = L"0x1234";

    std::wstring err;
    if (!saveVimpIni(tempModsDir, updated, &err)) return 12;

    VimpIniSettings loaded = loadVimpIni(tempModsDir);
    if (loaded.serverIp != ip) return 13;
    if (loaded.port != port) return 14;
    if (loaded.name != L"VodkaTester") return 15;
    if (loaded.tags != false || loaded.playersList != true || loaded.notices != false) return 16;
    if (loaded.debug != true || loaded.freeroam != true) return 17;
    if (loaded.move != L"task" || loaded.delayMs != 95 || loaded.uiScale != L"1.25" || loaded.tagRange != 220) return 18;
    if (readIniStr(ini, L"vimp", L"fallback_model", L"") != L"32EDCFD0174003E8") return 19;
    if (readIniStr(ini, L"vimp", L"tag_height", L"") != L"1.5") return 20;

    PingResultMsg ping = queryServerSync(ip, port, 0, 1);
    if (!ping.online || ping.maxPlayers != 32 || ping.pingMs < 1) return 21;
    return 0;
}

}  // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    SetProcessDPIAware();

    wchar_t exePath[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    g_app.exePath = exePath;
    g_app.exeDir = parentDir(exePath);

    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return 1;

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc >= 5 && std::wcscmp(argv[1], L"--selftest") == 0) {
        int port = _wtoi(argv[4]);
        int rc = runSelfTest(argv[2], argv[3], (port > 0 && port <= 65535) ? static_cast<uint16_t>(port) : 7757);
        LocalFree(argv);
        WSACleanup();
        return rc;
    }
    if (argv) LocalFree(argv);

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    HICON bigIcon = static_cast<HICON>(LoadImageW(
        hInst, MAKEINTRESOURCEW(IDI_VICEMP_ICON), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    HICON smallIcon = static_cast<HICON>(LoadImageW(
        hInst, MAKEINTRESOURCEW(IDI_VICEMP_ICON), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    if (!bigIcon) bigIcon = LoadIconW(nullptr, IDI_APPLICATION);
    if (!smallIcon) smallIcon = bigIcon;

    WNDCLASSEXW wcMain{};
    wcMain.cbSize = sizeof(wcMain);
    wcMain.style = CS_HREDRAW | CS_VREDRAW;
    wcMain.lpfnWndProc = mainWndProc;
    wcMain.hInstance = hInst;
    wcMain.hIcon = bigIcon;
    wcMain.hIconSm = smallIcon;
    wcMain.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcMain.hbrBackground = CreateSolidBrush(kColBg);
    wcMain.lpszClassName = kMainClassName;
    if (!RegisterClassExW(&wcMain)) {
        CoUninitialize();
        WSACleanup();
        return 1;
    }

    WNDCLASSEXW wcDlg{};
    wcDlg.cbSize = sizeof(wcDlg);
    wcDlg.style = CS_HREDRAW | CS_VREDRAW;
    wcDlg.lpfnWndProc = addDlgProc;
    wcDlg.hInstance = hInst;
    wcDlg.hIcon = bigIcon;
    wcDlg.hIconSm = smallIcon;
    wcDlg.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcDlg.hbrBackground = CreateSolidBrush(kColPanel);
    wcDlg.lpszClassName = kAddDlgClassName;
    RegisterClassExW(&wcDlg);

    HDC screenDc = GetDC(nullptr);
    g_app.dpi = screenDc ? GetDeviceCaps(screenDc, LOGPIXELSY) : 96;
    if (screenDc) ReleaseDC(nullptr, screenDc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
    RECT wr{0, 0, S(kClientW), S(kClientH)};
    AdjustWindowRectEx(&wr, style, FALSE, 0);
    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int winX = std::max(0, (screenW - winW) / 2);
    int winY = std::max(0, (screenH - winH) / 2);

    HWND hwnd = CreateWindowExW(
        0, kMainClassName, L"ViceMP Monitor & Config — VI:MP",
        style, winX, winY, winW, winH, nullptr, nullptr, hInst, nullptr);
    if (!hwnd) {
        CoUninitialize();
        WSACleanup();
        return 1;
    }

    SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(bigIcon));
    SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(smallIcon));
    enableOpaqueDarkWindow(hwnd);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    CoUninitialize();
    WSACleanup();
    return static_cast<int>(msg.wParam);
}
