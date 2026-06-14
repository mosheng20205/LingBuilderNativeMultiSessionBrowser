#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <shellapi.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "cnbrowser.h"
#include "resource.h"

namespace fs = std::filesystem;

namespace {
constexpr int kDesignDpi = 96;
constexpr int kSidebarWidthDip = 400;
constexpr int kSidebarCollapsedWidthDip = 48;
constexpr int kToolbarHeightDip = 72;
constexpr int kCardHeightDip = 128;
constexpr int kCardGapDip = 10;
constexpr int kButtonHeightDip = 36;
constexpr int kOverlayButtonHeightDip = 34;
constexpr int kPopupMenuWidthDip = 220;
constexpr int kPopupMenuItemHeightDip = 36;
constexpr int kPopupMenuSeparatorDip = 10;
constexpr int kStatusBarHeightDip = 36;
constexpr int kBrowserHeaderHeightDip = 52;
constexpr UINT_PTR kStatusTimer = 1001;
constexpr UINT_PTR kTooltipTimer = 1002;
constexpr UINT_PTR kVerifyOpenWelcomeTimer = 1003;
constexpr int kHotkeyToggleSidebar = 2001;

enum class CardButton {
    None,
    Open,
    Close,
    Rename,
    MoveUp,
    MoveDown,
    Top,
    Bottom,
    Cookie,
    Delete
};

enum class BrowserButton {
    None,
    Reload,
    CopyUrl
};

struct BrowserSession {
    std::wstring id;
    std::wstring name;
    std::wstring url;
    std::wstring profileName;
    std::wstring profilePath;
    bool pinned {};
    CnBrowserHost* host {};
    bool active {};
};

struct HitInfo {
    int index { -1 };
    CardButton button { CardButton::None };
};

HINSTANCE g_instance {};
HWND g_main {};
HWND g_tooltip {};
std::vector<BrowserSession> g_sessions;
int g_hoverIndex = -1;
CardButton g_hoverButton = CardButton::None;
bool g_hoverAddSession = false;
bool g_sidebarCollapsed = false;
bool g_hoverSidebarToggle = false;
bool g_suppressTooltipUntilMove = false;
BrowserButton g_hoverBrowserButton = BrowserButton::None;
BrowserButton g_feedbackBrowserButton = BrowserButton::None;
ULONGLONG g_feedbackBrowserButtonUntilTick = 0;
int g_feedbackCardIndex = -1;
CardButton g_feedbackCardButton = CardButton::None;
ULONGLONG g_feedbackCardButtonUntilTick = 0;
int g_selectedIndex = -1;
int g_scrollOffsetDip = 0;
std::wstring g_storePath;
std::wstring g_profileRoot;
std::wstring g_status;
ULONGLONG g_statusHoldUntilTick = 0;
std::wstring g_tooltipText;
std::wstring g_pendingTooltipText;
HFONT g_titleFont {};
HFONT g_textFont {};
HFONT g_smallFont {};
HFONT g_heroFont {};
bool g_browserRuntimeInitialized {};
UINT g_currentDpi = kDesignDpi;
bool g_modalDimVisible = false;

COLORREF Rgb(int r, int g, int b) { return RGB(r, g, b); }

const wchar_t* UiTitle() { return L"LingBuilder \u591a\u4f1a\u8bdd\u6d4f\u89c8\u5668\u5ba2\u6237\u7aef"; }
const wchar_t* UiSubtitle() { return L"C++ / Win64 \u539f\u751f HWND \u00b7 \u72ec\u7acb\u4f1a\u8bdd \u00b7 \u624b\u52a8\u542f\u52a8\u771f\u5b9e WebView2"; }
const wchar_t* UiNativeBadge() { return L"Win64 \u539f\u751f"; }
const wchar_t* UiBrowserBadge() { return L"\u771f\u5b9e WebView2"; }
const wchar_t* UiMemoryBadge() { return L"\u4f1a\u8bdd\u8bb0\u5fc6"; }
const wchar_t* UiNativeBadgeShort() { return L"Win64"; }
const wchar_t* UiBrowserBadgeShort() { return L"WebView2"; }
const wchar_t* UiMemoryBadgeShort() { return L"\u8bb0\u5fc6"; }
const wchar_t* UiSessionListTitle() { return L"\u4f1a\u8bdd\u5217\u8868"; }
const wchar_t* UiEmptyTitle() { return L"\u9009\u62e9\u4f1a\u8bdd"; }
const wchar_t* UiEmptyHint() { return L"\u70b9\u51fb\u5de6\u4fa7\u201c\u6253\u5f00\u201d\u6309\u94ae\u542f\u52a8\u72ec\u7acb\u6d4f\u89c8\u5668\u3002"; }
const wchar_t* UiLoadingTitle() { return L"\u6d4f\u89c8\u5668\u542f\u52a8\u4e2d"; }
const wchar_t* UiLoadingHint() { return L"\u6b63\u5728\u521b\u5efa\u72ec\u7acb WebView2 \u5bbf\u4e3b\uff0c\u8bf7\u7a0d\u5019\u3002"; }
const wchar_t* UiOk() { return L"\u786e\u5b9a"; }
const wchar_t* UiCancel() { return L"\u53d6\u6d88"; }
const wchar_t* UiRenameTitle() { return L"\u6539\u540d"; }
const wchar_t* UiRenameLabel() { return L"\u8bf7\u8f93\u5165\u65b0\u7684\u4f1a\u8bdd\u540d\u79f0\uff1a"; }
const wchar_t* UiAddSessionTitle() { return L"\u65b0\u589e\u4f1a\u8bdd"; }
const wchar_t* UiAddSessionNameLabel() { return L"\u8bf7\u8f93\u5165\u4f1a\u8bdd\u540d\u79f0\uff1a"; }
const wchar_t* UiAddSessionUrlLabel() { return L"\u8bf7\u8f93\u5165\u4f1a\u8bdd\u7f51\u5740\uff1a"; }
const wchar_t* UiNewSessionName() { return L"\u65b0\u4f1a\u8bdd"; }
const wchar_t* UiReadyStatus() { return L"\u4f1a\u8bdd\u5217\u8868\u5df2\u5c31\u7eea\u3002\u70b9\u51fb\u4f1a\u8bdd\u6216\u201c\u6253\u5f00\u201d\u540e\u624d\u4f1a\u542f\u52a8\u6d4f\u89c8\u5668\u3002"; }
const wchar_t* UiWelcomeSessionName() { return L"LingBuilder \u6b22\u8fce\u9875"; }
const wchar_t* UiDoubaoSessionName() { return L"\u8c46\u53051866"; }
const wchar_t* UiChatGptSessionName() { return L"ChatGPT \u5de5\u4f5c\u53f7"; }
const wchar_t* UiQwenSessionName() { return L"\u901a\u4e49\u5343\u95ee"; }
const wchar_t* UiUnnamedSessionName() { return L"\u672a\u547d\u540d\u4f1a\u8bdd"; }

int Dpi() {
    return static_cast<int>(g_currentDpi ? g_currentDpi : kDesignDpi);
}

int S(int dip) {
    return MulDiv(dip, Dpi(), kDesignDpi);
}

float FontDpiScale() {
    const float dpiScale = static_cast<float>(Dpi()) / static_cast<float>(kDesignDpi);
    return dpiScale;
}

int FontPx(int dipSize) {
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(dipSize) * FontDpiScale())));
}

int SideListTopDip() {
    return kToolbarHeightDip + 42;
}

int SidebarWidthDip() {
    return g_sidebarCollapsed ? kSidebarCollapsedWidthDip : kSidebarWidthDip;
}

int SidebarWidthPx() {
    return S(SidebarWidthDip());
}

std::wstring NowId() {
    auto ticks = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    return L"session-" + std::to_wstring(ticks);
}

std::wstring Utf8ToWide(const std::string& text) {
    if (text.empty()) return L"";
    int count = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(static_cast<size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), count);
    return result;
}

std::string WideToUtf8(const std::wstring& text) {
    if (text.empty()) return "";
    int count = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<size_t>(count), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), count, nullptr, nullptr);
    return result;
}

std::wstring LocalAppDataPath() {
    PWSTR raw {};
    std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &raw)) && raw) {
        result = raw;
        CoTaskMemFree(raw);
    }
    return result.empty() ? L"." : result;
}

std::wstring EnvVar(const wchar_t* name) {
    DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
    if (size == 0) return L"";
    std::wstring value(static_cast<size_t>(size), L'\0');
    DWORD copied = GetEnvironmentVariableW(name, value.data(), size);
    value.resize(copied);
    return value;
}

std::wstring ExeDirectory() {
    wchar_t path[MAX_PATH] {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    fs::path exePath(path);
    return exePath.parent_path().wstring();
}

std::wstring PathToFileUrl(const fs::path& path) {
    auto absolute = fs::absolute(path).wstring();
    std::replace(absolute.begin(), absolute.end(), L'\\', L'/');
    return L"file:///" + absolute;
}

std::wstring WelcomeUrl() {
    return PathToFileUrl(fs::path(ExeDirectory()) / L"welcome.html");
}

std::wstring JsonEscape(const std::wstring& value) {
    std::wstring out;
    for (wchar_t ch : value) {
        switch (ch) {
        case L'\\': out += L"\\\\"; break;
        case L'"': out += L"\\\""; break;
        case L'\n': out += L"\\n"; break;
        case L'\r': out += L"\\r"; break;
        case L'\t': out += L"\\t"; break;
        default: out += ch; break;
        }
    }
    return out;
}

std::wstring JsonReadString(const std::wstring& object, const std::wstring& key) {
    auto marker = L"\"" + key + L"\"";
    auto pos = object.find(marker);
    if (pos == std::wstring::npos) return L"";
    pos = object.find(L':', pos);
    if (pos == std::wstring::npos) return L"";
    pos = object.find(L'"', pos);
    if (pos == std::wstring::npos) return L"";
    ++pos;
    std::wstring result;
    bool escape = false;
    for (; pos < object.size(); ++pos) {
        wchar_t ch = object[pos];
        if (escape) {
            if (ch == L'n') result += L'\n';
            else if (ch == L'r') result += L'\r';
            else if (ch == L't') result += L'\t';
            else result += ch;
            escape = false;
        } else if (ch == L'\\') {
            escape = true;
        } else if (ch == L'"') {
            break;
        } else {
            result += ch;
        }
    }
    return result;
}

bool JsonReadBool(const std::wstring& object, const std::wstring& key) {
    auto marker = L"\"" + key + L"\"";
    auto pos = object.find(marker);
    if (pos == std::wstring::npos) return false;
    pos = object.find(L':', pos);
    if (pos == std::wstring::npos) return false;
    auto tail = object.substr(pos + 1, 8);
    return tail.find(L"true") != std::wstring::npos;
}

bool HasCommandLineSwitch(const std::wstring& name) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return false;
    bool found = false;
    for (int i = 1; i < argc; ++i) {
        if (name == argv[i]) {
            found = true;
            break;
        }
    }
    LocalFree(argv);
    return found;
}

void SaveSessions() {
    fs::create_directories(fs::path(g_storePath).parent_path());
    std::wostringstream json;
    json << L"{\n  \"version\": 1,\n  \"sessions\": [\n";
    for (size_t i = 0; i < g_sessions.size(); ++i) {
        const auto& s = g_sessions[i];
        json << L"    {"
             << L"\"id\":\"" << JsonEscape(s.id) << L"\","
             << L"\"name\":\"" << JsonEscape(s.name) << L"\","
             << L"\"url\":\"" << JsonEscape(s.url) << L"\","
             << L"\"profileName\":\"" << JsonEscape(s.profileName) << L"\","
             << L"\"profilePath\":\"" << JsonEscape(s.profilePath) << L"\","
             << L"\"pinned\":" << (s.pinned ? L"true" : L"false")
             << L"}" << (i + 1 == g_sessions.size() ? L"" : L",") << L"\n";
    }
    json << L"  ]\n}\n";
    std::ofstream file(fs::path(g_storePath), std::ios::binary);
    auto utf8 = WideToUtf8(json.str());
    file.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
}

void AddDefaultSessions() {
    fs::create_directories(g_profileRoot);
    const std::pair<const wchar_t*, const wchar_t*> defaults[] = {
        { L"LingBuilder 欢迎页", L"" },
        { L"豆包1866", L"https://www.doubao.com/chat/" },
        { L"ChatGPT 工作号", L"https://chatgpt.com/" },
        { L"通义千问", L"https://chat.qwen.ai/" }
    };
    for (int i = 0; i < 4; ++i) {
        BrowserSession s;
        s.id = NowId() + L"-" + std::to_wstring(i + 1);
        s.name = defaults[i].first;
        s.url = i == 0 ? WelcomeUrl() : defaults[i].second;
        s.profileName = L"profile-" + std::to_wstring(i + 1);
        s.profilePath = (fs::path(g_profileRoot) / s.profileName).wstring();
        g_sessions.push_back(std::move(s));
    }
    SaveSessions();
}

void EnsureWelcomeSession() {
    const auto welcomeUrl = WelcomeUrl();
    for (size_t i = 0; i < g_sessions.size(); ++i) {
        auto& s = g_sessions[i];
        if (s.id == L"lingbuilder-welcome" || s.name == L"LingBuilder 欢迎页") {
            s.id = L"lingbuilder-welcome";
            s.name = L"LingBuilder 欢迎页";
            s.url = welcomeUrl;
            if (s.profileName.empty()) s.profileName = L"profile-welcome";
            if (s.profilePath.empty()) s.profilePath = (fs::path(g_profileRoot) / s.profileName).wstring();
            if (i != 0) {
                auto welcome = std::move(g_sessions[i]);
                g_sessions.erase(g_sessions.begin() + static_cast<std::ptrdiff_t>(i));
                g_sessions.insert(g_sessions.begin(), std::move(welcome));
            }
            return;
        }
    }
    BrowserSession s;
    s.id = L"lingbuilder-welcome";
    s.name = L"LingBuilder 欢迎页";
    s.url = welcomeUrl;
    s.profileName = L"profile-welcome";
    s.profilePath = (fs::path(g_profileRoot) / s.profileName).wstring();
    g_sessions.insert(g_sessions.begin(), std::move(s));
}

void LoadSessions() {
    g_sessions.clear();
    std::ifstream file(fs::path(g_storePath), std::ios::binary);
    if (!file) {
        AddDefaultSessions();
        return;
    }
    std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    auto text = Utf8ToWide(bytes);
    size_t pos = 0;
    while ((pos = text.find(L"{", pos)) != std::wstring::npos) {
        auto end = text.find(L"}", pos);
        if (end == std::wstring::npos) break;
        auto obj = text.substr(pos, end - pos + 1);
        if (obj.find(L"\"id\"") != std::wstring::npos && obj.find(L"\"name\"") != std::wstring::npos) {
            BrowserSession s;
            s.id = JsonReadString(obj, L"id");
            s.name = JsonReadString(obj, L"name");
            s.url = JsonReadString(obj, L"url");
            s.profileName = JsonReadString(obj, L"profileName");
            s.profilePath = JsonReadString(obj, L"profilePath");
            s.pinned = JsonReadBool(obj, L"pinned");
            if (s.id.empty()) s.id = NowId();
            if (s.name.empty()) s.name = L"未命名会话";
            if (s.url.empty()) s.url = L"https://www.doubao.com/chat/";
            if (s.profileName.empty()) s.profileName = s.id;
            if (s.profilePath.empty()) s.profilePath = (fs::path(g_profileRoot) / s.profileName).wstring();
            g_sessions.push_back(std::move(s));
        }
        pos = end + 1;
    }
    if (g_sessions.empty()) AddDefaultSessions();
    EnsureWelcomeSession();
    SaveSessions();
}

void ResetStartupBrowserState() {
    g_selectedIndex = -1;
    for (auto& s : g_sessions) {
        s.host = nullptr;
        s.active = false;
    }
    g_status = UiReadyStatus();
    g_status = L"会话列表已就绪。点击会话或“打开”后才会启动浏览器。";
}

void DeleteFonts() {
    if (g_titleFont) { DeleteObject(g_titleFont); g_titleFont = nullptr; }
    if (g_textFont) { DeleteObject(g_textFont); g_textFont = nullptr; }
    if (g_smallFont) { DeleteObject(g_smallFont); g_smallFont = nullptr; }
    if (g_heroFont) { DeleteObject(g_heroFont); g_heroFont = nullptr; }
}

HFONT MakeFont(int sizeDip, int weight = FW_NORMAL) {
    return CreateFontW(-FontPx(sizeDip), 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
}

void RecreateFonts() {
    DeleteFonts();
    g_heroFont = MakeFont(21, FW_BOLD);
    g_titleFont = MakeFont(15, FW_BOLD);
    g_textFont = MakeFont(14);
    g_smallFont = MakeFont(13, FW_SEMIBOLD);
}

void FillRectColor(HDC dc, const RECT& r, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &r, brush);
    DeleteObject(brush);
}

void StrokeRectColor(HDC dc, const RECT& r, COLORREF color) {
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    auto old = SelectObject(dc, pen);
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, r.left, r.top, r.right, r.bottom);
    SelectObject(dc, old);
    DeleteObject(pen);
}

void FillRoundRectColor(HDC dc, const RECT& r, COLORREF color, int radiusDip) {
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    auto oldBrush = SelectObject(dc, brush);
    auto oldPen = SelectObject(dc, pen);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, S(radiusDip), S(radiusDip));
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

void StrokeRoundRectColor(HDC dc, const RECT& r, COLORREF color, int radiusDip) {
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    auto oldPen = SelectObject(dc, pen);
    auto oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, r.left, r.top, r.right, r.bottom, S(radiusDip), S(radiusDip));
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

void DrawLine(HDC dc, int x1, int y1, int x2, int y2, COLORREF color, int widthDip = 1) {
    HPEN pen = CreatePen(PS_SOLID, std::max(1, S(widthDip)), color);
    auto old = SelectObject(dc, pen);
    MoveToEx(dc, x1, y1, nullptr);
    LineTo(dc, x2, y2);
    SelectObject(dc, old);
    DeleteObject(pen);
}

void DrawTextIn(HDC dc, const std::wstring& text, RECT r, HFONT font, COLORREF color, UINT flags) {
    auto old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, text.c_str(), -1, &r, flags);
    SelectObject(dc, old);
}

void ApplyRoundWindowRegion(HWND hwnd, int radiusDip) {
    RECT r {};
    GetClientRect(hwnd, &r);
    HRGN region = CreateRoundRectRgn(0, 0, r.right + 1, r.bottom + 1, S(radiusDip), S(radiusDip));
    SetWindowRgn(hwnd, region, TRUE);
}

RECT ClientRect() {
    RECT r {};
    GetClientRect(g_main, &r);
    return r;
}

RECT SidebarRect() {
    RECT c = ClientRect();
    return { 0, S(kToolbarHeightDip), SidebarWidthPx() + S(24), c.bottom };
}

RECT StatusBarRect() {
    RECT c = ClientRect();
    return { SidebarWidthPx() + S(14), c.bottom - S(kStatusBarHeightDip + 6), c.right - S(14), c.bottom - S(6) };
}

void InvalidateSidebar() {
    RECT r = SidebarRect();
    InvalidateRect(g_main, &r, FALSE);
}

void InvalidateStatusBar() {
    RECT r = StatusBarRect();
    InvalidateRect(g_main, &r, FALSE);
}

void InvalidateBrowserHeader() {
    RECT c = ClientRect();
    RECT br { SidebarWidthPx() + S(14), S(kToolbarHeightDip) + S(14), c.right - S(14), c.bottom - S(kStatusBarHeightDip + 12) };
    RECT r { br.left, br.top, br.right, br.top + S(kBrowserHeaderHeightDip + 2) };
    InvalidateRect(g_main, &r, FALSE);
}

void ApplyDarkTitleBar(HWND hwnd) {
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
    DwmSetWindowAttribute(hwnd, 19, &dark, sizeof(dark));
    COLORREF caption = Rgb(24, 24, 37);
    COLORREF text = Rgb(232, 234, 237);
    COLORREF border = Rgb(69, 71, 90);
    DwmSetWindowAttribute(hwnd, 35, &caption, sizeof(caption));
    DwmSetWindowAttribute(hwnd, 36, &text, sizeof(text));
    DwmSetWindowAttribute(hwnd, 34, &border, sizeof(border));
}

int SideListBottomDip() {
    auto c = ClientRect();
    const int clientBottom = static_cast<int>(c.bottom);
    return std::max(S(SideListTopDip()), clientBottom - S(36));
}

int MaxScrollOffsetDip() {
    auto c = ClientRect();
    const int clientBottom = static_cast<int>(c.bottom);
    const int viewport = std::max(1, clientBottom - S(SideListTopDip()) - S(36));
    const int content = S(static_cast<int>(g_sessions.size()) * (kCardHeightDip + kCardGapDip) - kCardGapDip);
    return std::max(0, (content - viewport + S(12)) * kDesignDpi / Dpi());
}

void ClampScrollOffset() {
    g_scrollOffsetDip = std::max(0, std::min(g_scrollOffsetDip, MaxScrollOffsetDip()));
}

int SideViewportHeightDip() {
    auto c = ClientRect();
    const int clientBottomDip = static_cast<int>(c.bottom) * kDesignDpi / Dpi();
    return std::max(1, clientBottomDip - SideListTopDip() - 36);
}

void EnsureCardVisible(int index) {
    if (index < 0 || index >= static_cast<int>(g_sessions.size())) return;
    const int itemTop = index * (kCardHeightDip + kCardGapDip);
    const int itemBottom = itemTop + kCardHeightDip;
    const int viewportTop = g_scrollOffsetDip;
    const int viewportBottom = viewportTop + SideViewportHeightDip();
    if (itemTop < viewportTop) {
        g_scrollOffsetDip = itemTop;
    } else if (itemBottom > viewportBottom) {
        g_scrollOffsetDip = itemBottom - SideViewportHeightDip();
    }
    ClampScrollOffset();
}

RECT ScrollTrackRect() {
    return { SidebarWidthPx() - S(16), S(SideListTopDip()) + S(4), SidebarWidthPx() - S(8), SideListBottomDip() - S(4) };
}

RECT ScrollThumbRect() {
    RECT track = ScrollTrackRect();
    const int maxScroll = MaxScrollOffsetDip();
    if (maxScroll <= 0) return { 0, 0, 0, 0 };
    const int trackHeight = std::max(1, static_cast<int>(track.bottom - track.top));
    const int contentHeight = S(static_cast<int>(g_sessions.size()) * (kCardHeightDip + kCardGapDip) - kCardGapDip);
    const int thumbHeight = std::max(S(40), trackHeight * trackHeight / std::max(trackHeight, contentHeight));
    const int thumbTop = track.top + (trackHeight - thumbHeight) * g_scrollOffsetDip / std::max(1, maxScroll);
    return { track.left, thumbTop, track.right, thumbTop + thumbHeight };
}

RECT AddSessionButtonRect() {
    if (g_sidebarCollapsed) return { 0, 0, 0, 0 };
    const int size = S(26);
    return { SidebarWidthPx() - S(50), S(kToolbarHeightDip + 8), SidebarWidthPx() - S(24), S(kToolbarHeightDip + 8) + size };
}

RECT SidebarToggleButtonRect() {
    const int railRight = SidebarWidthPx();
    const int width = g_sidebarCollapsed ? S(34) : S(30);
    const int height = S(78);
    const int left = g_sidebarCollapsed ? S(7) : railRight - S(15);
    const int top = S(kToolbarHeightDip + 86);
    return { left, top, left + width, top + height };
}

bool HandleScrollTrackClick(POINT pt) {
    const int maxScroll = MaxScrollOffsetDip();
    if (maxScroll <= 0) return false;
    RECT track = ScrollTrackRect();
    RECT hitTrack { track.left - S(10), track.top, track.right + S(8), track.bottom };
    if (!PtInRect(&hitTrack, pt)) return false;
    const int middle = track.top + (track.bottom - track.top) / 2;
    if (pt.y < middle) {
        g_scrollOffsetDip -= 96;
    } else {
        g_scrollOffsetDip += 96;
    }
    ClampScrollOffset();
    InvalidateRect(g_main, nullptr, FALSE);
    return true;
}

RECT BrowserRect() {
    auto c = ClientRect();
    return { SidebarWidthPx() + S(14), S(kToolbarHeightDip) + S(14), c.right - S(14), c.bottom - S(kStatusBarHeightDip + 12) };
}

RECT BrowserContentRect() {
    RECT frame = BrowserRect();
    const bool hasOpenBrowser = g_selectedIndex >= 0 &&
        g_selectedIndex < static_cast<int>(g_sessions.size()) &&
        g_sessions[g_selectedIndex].host != nullptr;
    if (!hasOpenBrowser) return frame;
    return {
        frame.left + S(6),
        frame.top + S(kBrowserHeaderHeightDip + 2),
        frame.right - S(6),
        frame.bottom - S(6)
    };
}

bool HasOpenBrowser() {
    return g_selectedIndex >= 0 &&
        g_selectedIndex < static_cast<int>(g_sessions.size()) &&
        g_sessions[g_selectedIndex].host != nullptr;
}

RECT BrowserHeaderButtonRect(BrowserButton button) {
    RECT frame = BrowserRect();
    const int width = S(76);
    const int height = S(30);
    const int top = frame.top + S(9);
    const int right = frame.right - S(14);
    switch (button) {
    case BrowserButton::CopyUrl:
        return { right - width, top, right, top + height };
    case BrowserButton::Reload:
        return { right - width * 2 - S(8), top, right - width - S(8), top + height };
    default:
        return { 0, 0, 0, 0 };
    }
}

BrowserButton HitTestBrowserButton(POINT pt) {
    if (!HasOpenBrowser()) return BrowserButton::None;
    RECT reload = BrowserHeaderButtonRect(BrowserButton::Reload);
    if (PtInRect(&reload, pt)) return BrowserButton::Reload;
    RECT copyUrl = BrowserHeaderButtonRect(BrowserButton::CopyUrl);
    if (PtInRect(&copyUrl, pt)) return BrowserButton::CopyUrl;
    return BrowserButton::None;
}

RECT CardRect(int index) {
    const int top = S(SideListTopDip() - g_scrollOffsetDip) + index * S(kCardHeightDip + kCardGapDip);
    return { S(18), top, S(kSidebarWidthDip - 18), top + S(kCardHeightDip) };
}

std::vector<std::pair<CardButton, RECT>> CardButtons(const RECT& card) {
    const int left = card.left + S(16);
    const int top = card.bottom - S(48);
    const int gap = S(9);
    const int buttonHeight = S(kButtonHeightDip);
    const int innerRight = card.right - S(16);
    const int total = innerRight - left;
    const int available = std::max(S(220), total - gap * 3);
    int primaryW = available * 29 / 100;
    int closeW = available * 24 / 100;
    int renameW = available * 23 / 100;
    int moreW = available - primaryW - closeW - renameW;
    const int minButtonW = S(66);
    primaryW = std::max(minButtonW, primaryW);
    closeW = std::max(minButtonW, closeW);
    renameW = std::max(minButtonW, renameW);
    moreW = std::max(minButtonW, available - primaryW - closeW - renameW);
    const int used = primaryW + closeW + renameW + moreW + gap * 3;
    if (used > total) {
        moreW = std::max(minButtonW, moreW - (used - total));
    }
    const int closeLeft = left + primaryW + gap;
    const int renameLeft = closeLeft + closeW + gap;
    const int moreLeft = renameLeft + renameW + gap;
    return {
        { CardButton::Open, { left, top, left + primaryW, top + buttonHeight } },
        { CardButton::Close, { closeLeft, top, closeLeft + closeW, top + buttonHeight } },
        { CardButton::Rename, { renameLeft, top, renameLeft + renameW, top + buttonHeight } },
        { CardButton::Cookie, { moreLeft, top, innerRight, top + buttonHeight } }
    };
}

HitInfo HitTest(POINT pt) {
    if (g_sidebarCollapsed) return {};
    RECT sideClip { 0, S(SideListTopDip()), SidebarWidthPx(), SideListBottomDip() };
    if (!PtInRect(&sideClip, pt)) return {};
    for (int i = 0; i < static_cast<int>(g_sessions.size()); ++i) {
        RECT card = CardRect(i);
        if (PtInRect(&card, pt)) {
            for (auto [button, rect] : CardButtons(card)) {
                if (PtInRect(&rect, pt)) return { i, button };
            }
            return { i, CardButton::Open };
        }
    }
    return {};
}

HitInfo HitTestCardButtonOnly(POINT pt) {
    if (g_sidebarCollapsed) return {};
    RECT sideClip { 0, S(SideListTopDip()), SidebarWidthPx(), SideListBottomDip() };
    if (!PtInRect(&sideClip, pt)) return {};
    for (int i = 0; i < static_cast<int>(g_sessions.size()); ++i) {
        RECT card = CardRect(i);
        if (!PtInRect(&card, pt)) continue;
        for (auto [button, rect] : CardButtons(card)) {
            if (PtInRect(&rect, pt)) return { i, button };
        }
        return { i, CardButton::None };
    }
    return {};
}

std::wstring ButtonText(CardButton button) {
    switch (button) {
    case CardButton::Open: return L"开";
    case CardButton::Close: return L"关";
    case CardButton::Rename: return L"改";
    case CardButton::MoveUp: return L"↑";
    case CardButton::MoveDown: return L"↓";
    case CardButton::Top: return L"顶";
    case CardButton::Bottom: return L"底";
    case CardButton::Cookie: return L"Cookie";
    case CardButton::Delete: return L"删";
    default: return L"";
    }
}

std::wstring ButtonDescription(CardButton button) {
    switch (button) {
    case CardButton::Open: return L"打开浏览器";
    case CardButton::Close: return L"关闭当前浏览器，不删除会话";
    case CardButton::Rename: return L"重命名会话";
    case CardButton::MoveUp: return L"上移会话";
    case CardButton::MoveDown: return L"下移会话";
    case CardButton::Top: return L"置顶会话";
    case CardButton::Bottom: return L"沉底会话";
    case CardButton::Cookie: return L"导入或导出 Cookie";
    case CardButton::Delete: return L"删除浏览器会话和本地记忆数据";
    default: return L"";
    }
}

std::wstring CardActionLabel(CardButton button) {
    switch (button) {
    case CardButton::Open: return L"打开";
    case CardButton::Close: return L"关闭";
    case CardButton::Rename: return L"改名";
    case CardButton::MoveUp: return L"上移";
    case CardButton::MoveDown: return L"下移";
    case CardButton::Top: return L"置顶";
    case CardButton::Bottom: return L"沉底";
    case CardButton::Cookie: return L"更多";
    case CardButton::Delete: return L"删除";
    default: return L"";
    }
}

std::wstring CardActionFeedbackLabel(CardButton button) {
    switch (button) {
    case CardButton::Open: return L"已打开";
    case CardButton::Close: return L"已关闭";
    case CardButton::Rename: return L"已改名";
    case CardButton::MoveUp: return L"已上移";
    case CardButton::MoveDown: return L"已下移";
    case CardButton::Top: return L"已置顶";
    case CardButton::Bottom: return L"已沉底";
    default: return CardActionLabel(button);
    }
}

std::wstring CardActionDescription(CardButton button) {
    switch (button) {
    case CardButton::Open: return L"打开这个会话的浏览器，已打开时直接切换到它";
    case CardButton::Close: return L"关闭当前会话的浏览器窗口，不删除会话数据";
    case CardButton::Rename: return L"修改会话列表里显示的名称";
    case CardButton::MoveUp: return L"上移会话";
    case CardButton::MoveDown: return L"下移会话";
    case CardButton::Top: return L"置顶会话";
    case CardButton::Bottom: return L"沉底会话";
    case CardButton::Cookie: return L"更多操作：排序、Cookie 导入导出、删除浏览器";
    case CardButton::Delete: return L"删除浏览器会话和本地记忆数据";
    default: return L"";
    }
}

std::wstring DisplayUrl(const BrowserSession& session) {
    if (session.id == L"lingbuilder-welcome" || session.name == L"LingBuilder 欢迎页") {
        return L"本地欢迎页 · 深色 WebView2 展示";
    }
    return session.url;
}

std::wstring BrowserHeaderUrlText(const BrowserSession& session) {
    if (session.id == L"lingbuilder-welcome" || session.name == L"LingBuilder 欢迎页") {
        return L"本地欢迎页 · welcome.html";
    }
    return session.url;
}

std::wstring BrowserButtonDescription(BrowserButton button) {
    switch (button) {
    case BrowserButton::Reload: return L"刷新当前浏览器";
    case BrowserButton::CopyUrl: return L"复制当前地址";
    default: return L"";
    }
}

std::wstring BrowserActionLabel(BrowserButton button) {
    switch (button) {
    case BrowserButton::Reload: return L"刷新";
    case BrowserButton::CopyUrl: return L"复制";
    default: return L"";
    }
}

std::wstring BrowserActionDescription(BrowserButton button) {
    switch (button) {
    case BrowserButton::Reload: return L"刷新当前浏览器";
    case BrowserButton::CopyUrl: return L"复制当前地址";
    default: return L"";
    }
}

void CopyTextToClipboard(const std::wstring& text) {
    if (text.empty() || !OpenClipboard(g_main)) return;
    EmptyClipboard();
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memory) {
        void* target = GlobalLock(memory);
        if (target) {
            memcpy(target, text.c_str(), bytes);
            GlobalUnlock(memory);
            SetClipboardData(CF_UNICODETEXT, memory);
            memory = nullptr;
        }
    }
    if (memory) GlobalFree(memory);
    CloseClipboard();
}

void SetStatusHold(const std::wstring& status, DWORD holdMs = 2600) {
    g_status = status;
    g_statusHoldUntilTick = GetTickCount64() + holdMs;
}

LRESULT CALLBACK TooltipProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT:
        {
            PAINTSTRUCT ps {};
            HDC dc = BeginPaint(hwnd, &ps);
            RECT c {};
            GetClientRect(hwnd, &c);
            FillRoundRectColor(dc, c, Rgb(31, 32, 43), 7);
            StrokeRoundRectColor(dc, c, Rgb(87, 112, 150), 7);
            RECT dot { S(14), c.bottom / 2 - S(5), S(24), c.bottom / 2 + S(5) };
            FillRoundRectColor(dc, dot, Rgb(138, 180, 248), 4);
            RECT text { S(34), 0, c.right - S(14), c.bottom };
            DrawTextIn(dc, g_tooltipText, text, g_textFont, Rgb(232, 234, 237), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            EndPaint(hwnd, &ps);
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

void HideTooltip() {
    if (g_main) KillTimer(g_main, kTooltipTimer);
    g_pendingTooltipText.clear();
    if (g_tooltip) {
        DestroyWindow(g_tooltip);
        g_tooltip = nullptr;
    }
    g_tooltipText.clear();
}

void ClearHoverState() {
    g_hoverIndex = -1;
    g_hoverButton = CardButton::None;
    g_hoverAddSession = false;
    g_hoverSidebarToggle = false;
    g_hoverBrowserButton = BrowserButton::None;
    HideTooltip();
}

void SuppressTooltipAfterAction() {
    ClearHoverState();
    g_suppressTooltipUntilMove = true;
}

void ShowTooltipNow(std::wstring text) {
    if (text.empty()) {
        HideTooltip();
        return;
    }
    if (g_tooltip && g_tooltipText == text) return;
    HideTooltip();
    g_tooltipText = text;
    static bool registered = false;
    const wchar_t* cls = L"LingBuilderNativeTooltip";
    if (!registered) {
        WNDCLASSW wc {};
        wc.hInstance = g_instance;
        wc.lpfnWndProc = TooltipProc;
        wc.lpszClassName = cls;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        RegisterClassW(&wc);
        registered = true;
    }
    HDC dc = GetDC(g_main);
    HFONT oldFont = static_cast<HFONT>(SelectObject(dc, g_textFont));
    RECT calc { 0, 0, S(640), S(44) };
    DrawTextW(dc, text.c_str(), -1, &calc, DT_CALCRECT | DT_SINGLELINE);
    SelectObject(dc, oldFont);
    ReleaseDC(g_main, dc);
    const int tooltipTextWidth = static_cast<int>(calc.right - calc.left);
    int width = std::min(S(680), std::max(S(238), tooltipTextWidth + S(74)));
    int height = S(50);
    POINT pt {};
    GetCursorPos(&pt);
    RECT work {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int x = pt.x + S(14);
    int y = pt.y + S(18);
    POINT clientOrigin { 0, 0 };
    ClientToScreen(g_main, &clientOrigin);
    const int sidebarRight = clientOrigin.x + SidebarWidthPx();
    const int toolbarBottom = clientOrigin.y + S(kToolbarHeightDip);
    if (pt.x < sidebarRight && pt.y > toolbarBottom) {
        x = sidebarRight + S(12);
        y = pt.y - height / 2;
    }
    if (x + width > work.right - S(8)) x = pt.x - width - S(14);
    if (y + height > work.bottom - S(8)) y = pt.y - height - S(14);
    if (y < work.top + S(8)) y = work.top + S(8);
    g_tooltip = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        cls, L"", WS_POPUP, x, y, width, height, g_main, nullptr, g_instance, nullptr);
    ApplyRoundWindowRegion(g_tooltip, 7);
    ShowWindow(g_tooltip, SW_SHOWNOACTIVATE);
}

void QueueTooltip(const std::wstring& text) {
    if (text.empty()) {
        HideTooltip();
        return;
    }
    if (g_tooltip && g_tooltipText == text) return;
    HideTooltip();
    g_pendingTooltipText = text;
    SetTimer(g_main, kTooltipTimer, 60, nullptr);
}

bool IsBrowserReady(CnBrowserHost* host) {
    if (!host) return false;
    CnBrowserWebView2Status status {};
    return CnBrowser_GetWebView2Status(host, &status) && status.controllerCreated;
}

void LayoutBrowsers() {
    auto r = BrowserContentRect();
    const int width = std::max(1, static_cast<int>(r.right - r.left));
    const int height = std::max(1, static_cast<int>(r.bottom - r.top));
    for (auto& s : g_sessions) {
        if (!s.host) continue;
        CnBrowser_SetBounds(s.host, r.left, r.top, width, height);
        CnBrowser_SetVisible(s.host, s.active && IsBrowserReady(s.host) ? 1 : 0);
    }
}

bool WaitForBrowserReady(CnBrowserHost* host, int timeoutMs);
bool RestoreCookieSnapshot(BrowserSession& session);

void ToggleSidebarCollapsed() {
    g_sidebarCollapsed = !g_sidebarCollapsed;
    ClearHoverState();
    ClampScrollOffset();
    LayoutBrowsers();
    SetStatusHold(g_sidebarCollapsed
        ? L"会话列表已收起。按 Ctrl+B 或点击左侧按钮可展开。"
        : L"会话列表已展开。按 Ctrl+B 可再次收起。");
    InvalidateRect(g_main, nullptr, FALSE);
}

void SelectSession(int index) {
    if (index < 0 || index >= static_cast<int>(g_sessions.size())) return;
    g_selectedIndex = index;
    for (int i = 0; i < static_cast<int>(g_sessions.size()); ++i) {
        g_sessions[i].active = i == index && g_sessions[i].host;
    }
    if (g_sessions[index].host) {
        g_status = g_sessions[index].name + L"：已切换到打开的浏览器。";
    } else {
        g_status = g_sessions[index].name + L"：未打开，点击“打开”后启动浏览器。";
    }
    EnsureCardVisible(index);
    LayoutBrowsers();
    InvalidateRect(g_main, nullptr, FALSE);
}

void OpenSession(int index) {
    if (index < 0 || index >= static_cast<int>(g_sessions.size())) return;
    auto& s = g_sessions[index];
    if (!s.host) {
        if (!g_browserRuntimeInitialized) {
            g_browserRuntimeInitialized = CnBrowser_Initialize() != 0;
        }
        if (!g_browserRuntimeInitialized) {
            g_status = L"初始化浏览器运行时失败。";
            InvalidateRect(g_main, nullptr, FALSE);
            return;
        }
        fs::create_directories(s.profilePath);
        auto r = BrowserContentRect();
        const int width = std::max(1, static_cast<int>(r.right - r.left));
        const int height = std::max(1, static_cast<int>(r.bottom - r.top));
        CnBrowserHostOptions options {};
        options.parentHwnd = g_main;
        options.x = r.left;
        options.y = r.top;
        options.width = width;
        options.height = height;
        options.initialUrl = s.url.c_str();
        options.preferredEngine = CnBrowserEngineKind_WebView2;
        options.sessionName = s.name.c_str();
        options.userDataFolder = s.profilePath.c_str();
        options.cookieProfile = s.profileName.c_str();
        options.proxyProfile = L"direct";
        s.host = CnBrowser_CreateHost(&options);
        if (s.host) {
            CnBrowser_SetDiagnosticOverlayVisible(s.host, 0);
            if (WaitForBrowserReady(s.host, 6000) && RestoreCookieSnapshot(s)) {
                CnBrowser_SetUrl(s.host, s.url.c_str());
                SetStatusHold(s.name + L"：已恢复本地 Cookie 记忆。");
            }
        } else {
            g_status = L"创建 BrowserHost 失败。";
            return;
        }
    }
    SelectSession(index);
}

bool WaitForBrowserReady(CnBrowserHost* host, int timeoutMs = 8000) {
    if (!host) return false;
    const int stepMs = 50;
    for (int elapsed = 0; elapsed <= timeoutMs; elapsed += stepMs) {
        CnBrowserWebView2Status status {};
        if (CnBrowser_GetWebView2Status(host, &status) && status.controllerCreated) return true;
        MSG msg {};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(stepMs);
    }
    return false;
}

fs::path CookieSnapshotPath(const BrowserSession& session) {
    return fs::path(session.profilePath) / L"lingbuilder-cookie-snapshot.json";
}

bool ExportCookiesJsonSnapshot(CnBrowserHost* host, std::wstring& json, int timeoutMs = 5000) {
    json.clear();
    if (!host) return false;
    CnBrowser_ExportCookiesJson(host, nullptr, 0);
    CnBrowserCookieJsonStatus status {};
    const int stepMs = 50;
    for (int elapsed = 0; elapsed <= timeoutMs; elapsed += stepMs) {
        CnBrowser_GetCookieJsonStatus(host, &status);
        if (status.exportCompleted) break;
        MSG msg {};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(stepMs);
    }
    CnBrowser_GetCookieJsonStatus(host, &status);
    if (!status.exportCompleted || !status.hasJson) return false;
    int capacity = std::max(4096, status.cookieCount * 1024);
    std::wstring buffer(static_cast<size_t>(capacity), L'\0');
    int required = CnBrowser_ExportCookiesJson(host, buffer.data(), capacity);
    if (required > capacity) {
        buffer.assign(static_cast<size_t>(required), L'\0');
        required = CnBrowser_ExportCookiesJson(host, buffer.data(), required);
    }
    if (required <= 0) return false;
    buffer.resize(wcsnlen_s(buffer.c_str(), buffer.size()));
    json = std::move(buffer);
    return !json.empty();
}

void SaveCookieSnapshot(BrowserSession& session) {
    if (!session.host) return;
    std::wstring json;
    if (!ExportCookiesJsonSnapshot(session.host, json)) return;
    try {
        const auto path = CookieSnapshotPath(session);
        fs::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::binary);
        const auto utf8 = WideToUtf8(json);
        file.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
    } catch (...) {
    }
}

bool RestoreCookieSnapshot(BrowserSession& session) {
    if (!session.host) return false;
    const auto path = CookieSnapshotPath(session);
    if (!fs::exists(path)) return false;
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const auto json = Utf8ToWide(bytes);
    if (json.empty()) return false;
    return CnBrowser_ImportCookiesJson(session.host, json.c_str()) > 0;
}

void CloseSessionBrowser(int index) {
    if (index < 0 || index >= static_cast<int>(g_sessions.size())) return;
    auto& s = g_sessions[index];
    if (s.host) {
        SaveCookieSnapshot(s);
        CnBrowser_DestroyHost(s.host);
        s.host = nullptr;
    }
    s.active = false;
    g_status = s.name + L"：浏览器已关闭，会话列表和记忆数据已保留。";
    InvalidateRect(g_main, nullptr, FALSE);
}

void HandleBrowserButton(BrowserButton button) {
    if (!HasOpenBrowser()) return;
    auto& s = g_sessions[g_selectedIndex];
    switch (button) {
    case BrowserButton::Reload:
        CnBrowser_SetUrl(s.host, s.url.c_str());
        SetStatusHold(s.name + L"：已刷新当前浏览器。");
        break;
    case BrowserButton::CopyUrl:
        CopyTextToClipboard(s.url);
        SetStatusHold(s.name + L"：已复制当前地址。");
        break;
    default:
        break;
    }
    g_feedbackBrowserButton = button;
    g_feedbackBrowserButtonUntilTick = GetTickCount64() + 900;
    SuppressTooltipAfterAction();
    InvalidateRect(g_main, nullptr, FALSE);
}

void MoveSession(int from, int to) {
    if (from < 0 || from >= static_cast<int>(g_sessions.size())) return;
    to = std::max(0, std::min(to, static_cast<int>(g_sessions.size()) - 1));
    if (from == to) return;
    auto item = std::move(g_sessions[from]);
    g_sessions.erase(g_sessions.begin() + from);
    g_sessions.insert(g_sessions.begin() + to, std::move(item));
    g_selectedIndex = to;
    EnsureCardVisible(to);
    SaveSessions();
    InvalidateRect(g_main, nullptr, FALSE);
}

void DrawButton(HDC dc, const RECT& rect, const std::wstring& text, bool hot, bool danger = false);

std::wstring PromptInput(const std::wstring& title, const std::wstring& label, const std::wstring& current, int maxChars = 1024) {
    struct PromptState {
        std::wstring title;
        std::wstring label;
        std::wstring value;
        int maxChars {};
        bool ok {};
        HBRUSH bgBrush {};
        HBRUSH editBrush {};
    };
    PromptState state { title, label, current, maxChars, false, CreateSolidBrush(Rgb(24, 24, 37)), CreateSolidBrush(Rgb(31, 32, 43)) };
    const wchar_t* cls = L"LingBuilderNativeInput";
    WNDCLASSW wc {};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
        auto* st = reinterpret_cast<PromptState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        auto closeWith = [&](bool ok) {
            if (ok && st) {
                std::wstring buffer(static_cast<size_t>(std::max(16, st->maxChars + 1)), L'\0');
                int copied = GetDlgItemTextW(hwnd, 10, buffer.data(), static_cast<int>(buffer.size()));
                if (copied <= 0) {
                    HWND edit = GetDlgItem(hwnd, 10);
                    copied = edit ? GetWindowTextLengthW(edit) : 0;
                    buffer.assign(static_cast<size_t>(std::max(16, copied + 1)), L'\0');
                    if (edit) GetWindowTextW(edit, buffer.data(), static_cast<int>(buffer.size()));
                }
                buffer.resize(wcsnlen_s(buffer.c_str(), buffer.size()));
                st->value = buffer.empty() ? st->value : buffer;
                st->ok = true;
            }
            DestroyWindow(hwnd);
        };
        switch (msg) {
        case WM_NCCREATE:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
            return TRUE;
        case WM_NCHITTEST:
            {
                LRESULT hit = DefWindowProcW(hwnd, msg, wp, lp);
                if (hit != HTCLIENT) return hit;
                POINT pt { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
                ScreenToClient(hwnd, &pt);
                RECT c {};
                GetClientRect(hwnd, &c);
                RECT top { 0, 0, c.right - S(48), S(50) };
                if (PtInRect(&top, pt)) return HTCAPTION;
            }
            return HTCLIENT;
        case WM_CREATE:
            st = reinterpret_cast<PromptState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            {
                RECT c {};
                GetClientRect(hwnd, &c);
                auto label = CreateWindowExW(0, L"STATIC", st ? st->label.c_str() : L"", WS_CHILD | WS_VISIBLE,
                    S(26), S(66), c.right - S(52), S(26), hwnd, nullptr, g_instance, nullptr);
                SendMessageW(label, WM_SETFONT, reinterpret_cast<WPARAM>(g_textFont), TRUE);
                auto edit = CreateWindowExW(0, L"EDIT", st ? st->value.c_str() : L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT,
                    S(36), S(105), c.right - S(72), S(32), hwnd, reinterpret_cast<HMENU>(10), g_instance, nullptr);
                SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(g_textFont), TRUE);
                SendMessageW(edit, EM_LIMITTEXT, st ? st->maxChars : 1024, 0);
                SetFocus(edit);
                SendMessageW(edit, EM_SETSEL, 0, -1);
            }
            return 0;
        case WM_COMMAND:
            if (LOWORD(wp) == 10 && HIWORD(wp) == EN_CHANGE && st) {
                HWND edit = reinterpret_cast<HWND>(lp);
                int length = edit ? GetWindowTextLengthW(edit) : 0;
                std::wstring buffer(static_cast<size_t>(std::max(16, length + 1)), L'\0');
                if (edit) GetWindowTextW(edit, buffer.data(), static_cast<int>(buffer.size()));
                buffer.resize(wcsnlen_s(buffer.c_str(), buffer.size()));
                st->value = buffer;
                return 0;
            }
            if (LOWORD(wp) == IDOK) {
                closeWith(true);
                return 0;
            }
            if (LOWORD(wp) == IDCANCEL) {
                closeWith(false);
                return 0;
            }
            break;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) { closeWith(false); return 0; }
            break;
        case WM_CTLCOLOREDIT:
            if (st) {
                SetTextColor(reinterpret_cast<HDC>(wp), Rgb(232, 234, 237));
                SetBkColor(reinterpret_cast<HDC>(wp), Rgb(31, 32, 43));
                return reinterpret_cast<LRESULT>(st->editBrush);
            }
            break;
        case WM_CTLCOLORSTATIC:
            if (st) {
                SetTextColor(reinterpret_cast<HDC>(wp), Rgb(166, 173, 200));
                SetBkColor(reinterpret_cast<HDC>(wp), Rgb(24, 24, 37));
                return reinterpret_cast<LRESULT>(st->bgBrush);
            }
            break;
        case WM_PAINT:
            {
                PAINTSTRUCT ps {};
                HDC dc = BeginPaint(hwnd, &ps);
                RECT c {};
                GetClientRect(hwnd, &c);
                FillRoundRectColor(dc, c, Rgb(24, 24, 37), 10);
                StrokeRoundRectColor(dc, c, Rgb(95, 99, 118), 10);
                RECT top { 0, 0, c.right, S(50) };
                FillRectColor(dc, top, Rgb(31, 32, 43));
                RECT titleRect { S(22), 0, c.right - S(52), S(50) };
                DrawTextIn(dc, st ? st->title : L"输入", titleRect, g_titleFont, Rgb(232, 234, 237), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                RECT close { c.right - S(44), S(12), c.right - S(16), S(40) };
                DrawTextIn(dc, L"×", close, g_titleFont, Rgb(189, 193, 198), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                RECT editBorder { S(25), S(98), c.right - S(25), S(142) };
                FillRoundRectColor(dc, editBorder, Rgb(31, 32, 43), 6);
                StrokeRoundRectColor(dc, editBorder, Rgb(138, 180, 248), 6);
                RECT cancelButton { c.right - S(236), c.bottom - S(58), c.right - S(126), c.bottom - S(22) };
                RECT okButton { c.right - S(116), c.bottom - S(58), c.right - S(22), c.bottom - S(22) };
                DrawButton(dc, cancelButton, UiCancel(), false);
                DrawButton(dc, okButton, UiOk(), false);
                EndPaint(hwnd, &ps);
            }
            return 0;
        case WM_LBUTTONDOWN:
            {
                RECT c {};
                GetClientRect(hwnd, &c);
                POINT pt { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
                RECT close { c.right - S(44), S(12), c.right - S(16), S(40) };
                RECT cancelButton { c.right - S(236), c.bottom - S(58), c.right - S(126), c.bottom - S(22) };
                RECT okButton { c.right - S(116), c.bottom - S(58), c.right - S(22), c.bottom - S(22) };
                if (PtInRect(&close, pt)) { closeWith(false); return 0; }
                if (PtInRect(&cancelButton, pt)) { closeWith(false); return 0; }
                if (PtInRect(&okButton, pt)) { closeWith(true); return 0; }
            }
            break;
        case WM_CLOSE:
            closeWith(false);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    };
    wc.hInstance = g_instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = state.bgBrush;
    wc.lpszClassName = cls;
    RegisterClassW(&wc);
    const bool widePrompt = maxChars > 256;
    const int width = widePrompt ? S(660) : S(500);
    const int height = S(228);
    RECT parent {};
    GetWindowRect(g_main, &parent);
    int x = parent.left + ((parent.right - parent.left) - width) / 2;
    int y = parent.top + ((parent.bottom - parent.top) - height) / 2;
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST, cls, title.c_str(), WS_POPUP,
        x, y, width, height, g_main, nullptr, g_instance, &state);
    ApplyRoundWindowRegion(hwnd, 10);
    g_modalDimVisible = true;
    InvalidateRect(g_main, nullptr, FALSE);
    UpdateWindow(g_main);
    EnableWindow(g_main, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    SetActiveWindow(hwnd);
    MSG msg {};
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_modalDimVisible = false;
    EnableWindow(g_main, TRUE);
    SetActiveWindow(g_main);
    InvalidateRect(g_main, nullptr, FALSE);
    if (state.bgBrush) DeleteObject(state.bgBrush);
    if (state.editBrush) DeleteObject(state.editBrush);
    return state.ok ? state.value : L"";
}

std::wstring PromptText(const std::wstring& title, const std::wstring& current) {
    return PromptInput(title, L"请输入新的会话名称：", current, 128);
}

std::wstring PromptRenameText(const std::wstring& current) {
    return PromptInput(UiRenameTitle(), UiRenameLabel(), current, 128);
}

bool PromptNewSession(std::wstring& name, std::wstring& url) {
    struct NewSessionState {
        std::wstring name { UiNewSessionName() };
        std::wstring url { L"https://" };
        bool ok {};
        HBRUSH bgBrush {};
        HBRUSH editBrush {};
    };
    NewSessionState state { UiNewSessionName(), L"https://", false, CreateSolidBrush(Rgb(24, 24, 37)), CreateSolidBrush(Rgb(31, 32, 43)) };
    const wchar_t* cls = L"LingBuilderNativeNewSession";
    WNDCLASSW wc {};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
        auto* st = reinterpret_cast<NewSessionState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        auto readFields = [&]() {
            if (!st) return;
            wchar_t nameBuf[256] {};
            wchar_t urlBuf[2048] {};
            GetDlgItemTextW(hwnd, 10, nameBuf, 256);
            GetDlgItemTextW(hwnd, 11, urlBuf, 2048);
            st->name = nameBuf;
            st->url = urlBuf;
        };
        auto closeWith = [&](bool ok) {
            if (ok && st) {
                readFields();
                st->ok = !st->name.empty() && !st->url.empty();
            }
            DestroyWindow(hwnd);
        };
        switch (msg) {
        case WM_NCCREATE:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
            return TRUE;
        case WM_NCHITTEST:
            {
                LRESULT hit = DefWindowProcW(hwnd, msg, wp, lp);
                if (hit != HTCLIENT) return hit;
                POINT pt { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
                ScreenToClient(hwnd, &pt);
                RECT c {};
                GetClientRect(hwnd, &c);
                RECT top { 0, 0, c.right - S(48), S(50) };
                if (PtInRect(&top, pt)) return HTCAPTION;
            }
            return HTCLIENT;
        case WM_CREATE:
            st = reinterpret_cast<NewSessionState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            {
                RECT c {};
                GetClientRect(hwnd, &c);
                auto nameLabel = CreateWindowExW(0, L"STATIC", UiAddSessionNameLabel(), WS_CHILD | WS_VISIBLE,
                    S(26), S(64), c.right - S(52), S(24), hwnd, nullptr, g_instance, nullptr);
                SendMessageW(nameLabel, WM_SETFONT, reinterpret_cast<WPARAM>(g_textFont), TRUE);
                auto nameEdit = CreateWindowExW(0, L"EDIT", st ? st->name.c_str() : UiNewSessionName(), WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT,
                    S(36), S(98), c.right - S(72), S(32), hwnd, reinterpret_cast<HMENU>(10), g_instance, nullptr);
                SendMessageW(nameEdit, WM_SETFONT, reinterpret_cast<WPARAM>(g_textFont), TRUE);
                SendMessageW(nameEdit, EM_LIMITTEXT, 128, 0);
                auto urlLabel = CreateWindowExW(0, L"STATIC", UiAddSessionUrlLabel(), WS_CHILD | WS_VISIBLE,
                    S(26), S(150), c.right - S(52), S(24), hwnd, nullptr, g_instance, nullptr);
                SendMessageW(urlLabel, WM_SETFONT, reinterpret_cast<WPARAM>(g_textFont), TRUE);
                auto urlEdit = CreateWindowExW(0, L"EDIT", st ? st->url.c_str() : L"https://", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT,
                    S(36), S(182), c.right - S(72), S(32), hwnd, reinterpret_cast<HMENU>(11), g_instance, nullptr);
                SendMessageW(urlEdit, WM_SETFONT, reinterpret_cast<WPARAM>(g_textFont), TRUE);
                SendMessageW(urlEdit, EM_LIMITTEXT, 1024, 0);
                SetFocus(nameEdit);
                SendMessageW(nameEdit, EM_SETSEL, 0, -1);
            }
            return 0;
        case WM_COMMAND:
            if (LOWORD(wp) == IDOK) { closeWith(true); return 0; }
            if (LOWORD(wp) == IDCANCEL) { closeWith(false); return 0; }
            break;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) { closeWith(false); return 0; }
            if (wp == VK_RETURN) { closeWith(true); return 0; }
            break;
        case WM_CTLCOLOREDIT:
            if (st) {
                SetTextColor(reinterpret_cast<HDC>(wp), Rgb(232, 234, 237));
                SetBkColor(reinterpret_cast<HDC>(wp), Rgb(31, 32, 43));
                return reinterpret_cast<LRESULT>(st->editBrush);
            }
            break;
        case WM_CTLCOLORSTATIC:
            if (st) {
                SetTextColor(reinterpret_cast<HDC>(wp), Rgb(166, 173, 200));
                SetBkColor(reinterpret_cast<HDC>(wp), Rgb(24, 24, 37));
                return reinterpret_cast<LRESULT>(st->bgBrush);
            }
            break;
        case WM_PAINT:
            {
                PAINTSTRUCT ps {};
                HDC dc = BeginPaint(hwnd, &ps);
                RECT c {};
                GetClientRect(hwnd, &c);
                FillRoundRectColor(dc, c, Rgb(24, 24, 37), 10);
                StrokeRoundRectColor(dc, c, Rgb(95, 99, 118), 10);
                RECT top { 0, 0, c.right, S(50) };
                FillRectColor(dc, top, Rgb(31, 32, 43));
                RECT titleRect { S(22), 0, c.right - S(52), S(50) };
                DrawTextIn(dc, UiAddSessionTitle(), titleRect, g_titleFont, Rgb(232, 234, 237), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                RECT close { c.right - S(44), S(12), c.right - S(16), S(40) };
                DrawTextIn(dc, L"×", close, g_titleFont, Rgb(189, 193, 198), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                RECT nameBorder { S(25), S(92), c.right - S(25), S(136) };
                FillRoundRectColor(dc, nameBorder, Rgb(31, 32, 43), 6);
                StrokeRoundRectColor(dc, nameBorder, Rgb(138, 180, 248), 6);
                RECT urlBorder { S(25), S(176), c.right - S(25), S(220) };
                FillRoundRectColor(dc, urlBorder, Rgb(31, 32, 43), 6);
                StrokeRoundRectColor(dc, urlBorder, Rgb(76, 104, 132), 6);
                RECT cancelButton { c.right - S(236), c.bottom - S(58), c.right - S(126), c.bottom - S(22) };
                RECT okButton { c.right - S(116), c.bottom - S(58), c.right - S(22), c.bottom - S(22) };
                DrawButton(dc, cancelButton, UiCancel(), false);
                DrawButton(dc, okButton, UiOk(), false);
                EndPaint(hwnd, &ps);
            }
            return 0;
        case WM_LBUTTONDOWN:
            {
                RECT c {};
                GetClientRect(hwnd, &c);
                POINT pt { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
                RECT close { c.right - S(44), S(12), c.right - S(16), S(40) };
                RECT cancelButton { c.right - S(236), c.bottom - S(58), c.right - S(126), c.bottom - S(22) };
                RECT okButton { c.right - S(116), c.bottom - S(58), c.right - S(22), c.bottom - S(22) };
                if (PtInRect(&close, pt)) { closeWith(false); return 0; }
                if (PtInRect(&cancelButton, pt)) { closeWith(false); return 0; }
                if (PtInRect(&okButton, pt)) { closeWith(true); return 0; }
            }
            break;
        case WM_CLOSE:
            closeWith(false);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    };
    wc.hInstance = g_instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = state.bgBrush;
    wc.lpszClassName = cls;
    RegisterClassW(&wc);
    const int width = S(620);
    const int height = S(312);
    RECT parent {};
    GetWindowRect(g_main, &parent);
    int x = parent.left + ((parent.right - parent.left) - width) / 2;
    int y = parent.top + ((parent.bottom - parent.top) - height) / 2;
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST, cls, UiAddSessionTitle(), WS_POPUP,
        x, y, width, height, g_main, nullptr, g_instance, &state);
    ApplyRoundWindowRegion(hwnd, 10);
    g_modalDimVisible = true;
    InvalidateRect(g_main, nullptr, FALSE);
    UpdateWindow(g_main);
    EnableWindow(g_main, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    SetActiveWindow(hwnd);
    MSG msg {};
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_modalDimVisible = false;
    EnableWindow(g_main, TRUE);
    SetActiveWindow(g_main);
    InvalidateRect(g_main, nullptr, FALSE);
    if (state.bgBrush) DeleteObject(state.bgBrush);
    if (state.editBrush) DeleteObject(state.editBrush);
    if (!state.ok) return false;
    name = state.name;
    url = state.url;
    return true;
}

void RenameSession(int index) {
    if (index < 0 || index >= static_cast<int>(g_sessions.size())) return;
    auto value = PromptRenameText(g_sessions[index].name);
    if (value.empty()) return;
    g_sessions[index].name = value;
    SaveSessions();
    InvalidateRect(g_main, nullptr, FALSE);
}

void AddSession() {
    std::wstring name;
    std::wstring url;
    if (!PromptNewSession(name, url)) return;
    BrowserSession s;
    s.id = NowId();
    s.name = name;
    s.url = url;
    s.profileName = L"profile-" + s.id;
    s.profilePath = (fs::path(g_profileRoot) / s.profileName).wstring();
    g_sessions.push_back(std::move(s));
    g_selectedIndex = static_cast<int>(g_sessions.size()) - 1;
    EnsureCardVisible(g_selectedIndex);
    SaveSessions();
    g_status = name + L"：已新增会话。点击“打开”后才会启动浏览器。";
    InvalidateRect(g_main, nullptr, FALSE);
}

bool ConfirmDanger(const std::wstring& title, const std::wstring& heading, const std::wstring& body, const std::wstring& confirmText) {
    struct ConfirmState {
        std::wstring title;
        std::wstring heading;
        std::wstring body;
        std::wstring confirmText;
        bool ok {};
    };
    ConfirmState state { title, heading, body, confirmText, false };
    const wchar_t* cls = L"LingBuilderNativeConfirm";
    WNDCLASSW wc {};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
        auto* st = reinterpret_cast<ConfirmState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        auto closeWith = [&](bool ok) {
            if (st) st->ok = ok;
            DestroyWindow(hwnd);
        };
        switch (msg) {
        case WM_NCCREATE:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
            return TRUE;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) { closeWith(false); return 0; }
            if (wp == VK_RETURN) { closeWith(true); return 0; }
            break;
        case WM_LBUTTONDOWN:
            {
                RECT c {};
                GetClientRect(hwnd, &c);
                POINT pt { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
                RECT close { c.right - S(42), S(10), c.right - S(16), S(36) };
                RECT cancel { c.right - S(236), c.bottom - S(58), c.right - S(126), c.bottom - S(22) };
                RECT ok { c.right - S(116), c.bottom - S(58), c.right - S(22), c.bottom - S(22) };
                if (PtInRect(&close, pt)) { closeWith(false); return 0; }
                if (PtInRect(&cancel, pt)) { closeWith(false); return 0; }
                if (PtInRect(&ok, pt)) { closeWith(true); return 0; }
            }
            return 0;
        case WM_NCHITTEST:
            {
                LRESULT hit = DefWindowProcW(hwnd, msg, wp, lp);
                if (hit != HTCLIENT) return hit;
                POINT pt { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
                ScreenToClient(hwnd, &pt);
                RECT c {};
                GetClientRect(hwnd, &c);
                RECT top { 0, 0, c.right - S(48), S(50) };
                if (PtInRect(&top, pt)) return HTCAPTION;
            }
            return HTCLIENT;
        case WM_PAINT:
            {
                PAINTSTRUCT ps {};
                HDC dc = BeginPaint(hwnd, &ps);
                RECT c {};
                GetClientRect(hwnd, &c);
                FillRoundRectColor(dc, c, Rgb(24, 24, 37), 10);
                StrokeRoundRectColor(dc, c, Rgb(95, 99, 118), 10);
                RECT top { 0, 0, c.right, S(50) };
                FillRectColor(dc, top, Rgb(31, 32, 43));
                RECT titleRect { S(22), 0, c.right - S(52), S(50) };
                DrawTextIn(dc, st ? st->title : L"确认", titleRect, g_titleFont, Rgb(232, 234, 237), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                RECT close { c.right - S(44), S(12), c.right - S(16), S(40) };
                DrawTextIn(dc, L"×", close, g_titleFont, Rgb(189, 193, 198), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                RECT mark { S(24), S(66), S(58), S(100) };
                FillRoundRectColor(dc, mark, Rgb(78, 33, 45), 8);
                StrokeRoundRectColor(dc, mark, Rgb(230, 96, 116), 8);
                DrawTextIn(dc, L"!", mark, g_titleFont, Rgb(255, 156, 170), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                RECT headingRect { S(72), S(62), c.right - S(28), S(92) };
                DrawTextIn(dc, st ? st->heading : L"确认操作", headingRect, g_titleFont, Rgb(232, 234, 237), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                RECT bodyRect { S(72), S(96), c.right - S(28), c.bottom - S(76) };
                DrawTextIn(dc, st ? st->body : L"", bodyRect, g_textFont, Rgb(166, 173, 200), DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
                RECT cancel { c.right - S(236), c.bottom - S(58), c.right - S(126), c.bottom - S(22) };
                RECT ok { c.right - S(116), c.bottom - S(58), c.right - S(22), c.bottom - S(22) };
                DrawButton(dc, cancel, L"取消", false);
                DrawButton(dc, ok, st ? st->confirmText : L"确认", false, true);
                EndPaint(hwnd, &ps);
            }
            return 0;
        case WM_CLOSE:
            closeWith(false);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    };
    wc.hInstance = g_instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = cls;
    RegisterClassW(&wc);
    const int width = S(460);
    const int height = S(230);
    RECT parent {};
    GetWindowRect(g_main, &parent);
    int x = parent.left + ((parent.right - parent.left) - width) / 2;
    int y = parent.top + ((parent.bottom - parent.top) - height) / 2;
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST, cls, title.c_str(), WS_POPUP,
        x, y, width, height, g_main, nullptr, g_instance, &state);
    ApplyRoundWindowRegion(hwnd, 10);
    g_modalDimVisible = true;
    InvalidateRect(g_main, nullptr, FALSE);
    UpdateWindow(g_main);
    EnableWindow(g_main, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    SetActiveWindow(hwnd);
    MSG msg {};
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_modalDimVisible = false;
    EnableWindow(g_main, TRUE);
    SetActiveWindow(g_main);
    InvalidateRect(g_main, nullptr, FALSE);
    return state.ok;
}

std::wstring PickFile(bool save, const wchar_t* filter, const std::wstring& defaultName) {
    wchar_t path[MAX_PATH] {};
    if (!defaultName.empty()) lstrcpynW(path, defaultName.c_str(), MAX_PATH);
    OPENFILENAMEW ofn { sizeof(ofn) };
    ofn.hwndOwner = g_main;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    ofn.lpstrDefExt = L"json";
    if (save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn)) return path;
    return L"";
}

std::wstring PickFolder(const std::wstring& title) {
    BROWSEINFOW bi {};
    bi.hwndOwner = g_main;
    bi.lpszTitle = title.c_str();
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pid = SHBrowseForFolderW(&bi);
    if (!pid) return L"";
    wchar_t path[MAX_PATH] {};
    SHGetPathFromIDListW(pid, path);
    CoTaskMemFree(pid);
    return path;
}

int ShowDarkPopupMenu(const std::vector<std::pair<int, std::wstring>>& items, POINT screenPt, int dangerId = -1) {
    struct PopupState {
        std::vector<std::pair<int, std::wstring>> items;
        int dangerId {};
        int hot { -1 };
        int selected {};
    };
    PopupState state { items, dangerId, -1, 0 };
    const wchar_t* cls = L"LingBuilderNativePopupMenu";
    WNDCLASSW wc {};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
        auto* st = reinterpret_cast<PopupState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        auto itemAt = [&](int y) -> int {
            if (!st) return -1;
            int top = S(8);
            for (int i = 0; i < static_cast<int>(st->items.size()); ++i) {
                if (st->items[i].first == 0) {
                    top += S(kPopupMenuSeparatorDip);
                    continue;
                }
                RECT r { S(10), top, S(kPopupMenuWidthDip - 10), top + S(kPopupMenuItemHeightDip) };
                if (y >= r.top && y < r.bottom) return i;
                top += S(kPopupMenuItemHeightDip);
            }
            return -1;
        };
        switch (msg) {
        case WM_NCCREATE:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
            return TRUE;
        case WM_MOUSEMOVE:
            if (st) {
                int hot = itemAt(GET_Y_LPARAM(lp));
                if (hot != st->hot) {
                    st->hot = hot;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
            return 0;
        case WM_LBUTTONDOWN:
            if (st) {
                POINT pt { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
                RECT c {};
                GetClientRect(hwnd, &c);
                if (!PtInRect(&c, pt)) {
                    DestroyWindow(hwnd);
                    return 0;
                }
                int index = itemAt(pt.y);
                if (index >= 0 && st->items[index].first != 0) {
                    st->selected = st->items[index].first;
                    DestroyWindow(hwnd);
                }
            }
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        case WM_KILLFOCUS:
            DestroyWindow(hwnd);
            return 0;
        case WM_PAINT:
            {
                PAINTSTRUCT ps {};
                HDC dc = BeginPaint(hwnd, &ps);
                RECT c {};
                GetClientRect(hwnd, &c);
                FillRoundRectColor(dc, c, Rgb(48, 49, 52), 8);
                StrokeRoundRectColor(dc, c, Rgb(95, 99, 104), 8);
                if (st) {
                    int top = S(10);
                    for (int i = 0; i < static_cast<int>(st->items.size()); ++i) {
                        const auto& item = st->items[i];
                        if (item.first == 0) {
                            RECT line { S(18), top + S(5), c.right - S(18), top + S(6) };
                            FillRectColor(dc, line, Rgb(69, 71, 90));
                            top += S(kPopupMenuSeparatorDip);
                            continue;
                        }
                        RECT r { S(10), top, c.right - S(10), top + S(kPopupMenuItemHeightDip) };
                        bool hot = i == st->hot;
                        bool danger = item.first == st->dangerId;
                        if (hot) {
                            FillRoundRectColor(dc, r, danger ? Rgb(78, 33, 45) : Rgb(60, 64, 67), 6);
                            StrokeRoundRectColor(dc, r, danger ? Rgb(230, 96, 116) : Rgb(138, 180, 248), 6);
                        }
                        RECT glyph { r.left + S(12), r.top + S(10), r.left + S(22), r.top + S(20) };
                        if (danger) {
                            DrawLine(dc, glyph.left, glyph.top, glyph.right, glyph.bottom, hot ? Rgb(255, 156, 170) : Rgb(230, 96, 116), 2);
                            DrawLine(dc, glyph.left, glyph.bottom, glyph.right, glyph.top, hot ? Rgb(255, 156, 170) : Rgb(230, 96, 116), 2);
                        } else {
                            FillRoundRectColor(dc, glyph, hot ? Rgb(138, 180, 248) : Rgb(95, 99, 118), 5);
                        }
                        RECT text { r.left + S(32), r.top, r.right - S(14), r.bottom };
                        DrawTextIn(dc, item.second, text, g_textFont,
                            danger ? Rgb(255, 156, 170) : Rgb(232, 234, 237),
                            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                        top += S(kPopupMenuItemHeightDip);
                    }
                }
                EndPaint(hwnd, &ps);
            }
            return 0;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    };
    wc.hInstance = g_instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = cls;
    RegisterClassW(&wc);

    int rows = 0;
    int separators = 0;
    for (const auto& item : items) {
        if (item.first == 0) ++separators;
        else ++rows;
    }
    const int width = S(kPopupMenuWidthDip);
    const int height = S(20) + rows * S(kPopupMenuItemHeightDip) + separators * S(kPopupMenuSeparatorDip);
    RECT work {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int x = std::min(static_cast<int>(screenPt.x), static_cast<int>(work.right) - width - S(8));
    int y = std::min(static_cast<int>(screenPt.y), static_cast<int>(work.bottom) - height - S(8));
    x = std::max(static_cast<int>(work.left) + S(8), x);
    y = std::max(static_cast<int>(work.top) + S(8), y);
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, cls, L"", WS_POPUP,
        x, y, width, height, g_main, nullptr, g_instance, &state);
    ApplyRoundWindowRegion(hwnd, 8);
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    SetForegroundWindow(hwnd);
    SetCapture(hwnd);
    MSG msg {};
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (GetCapture() == hwnd) ReleaseCapture();
    return state.selected;
}

void ExportCookies(int index) {
    if (index < 0 || index >= static_cast<int>(g_sessions.size())) return;
    OpenSession(index);
    auto& s = g_sessions[index];
    if (!WaitForBrowserReady(s.host)) {
        g_status = L"Cookie 导出失败：浏览器尚未就绪。";
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    auto defaultPath = (fs::path(LocalAppDataPath()) / L"LingBuilder" / L"NativeMultiSessionBrowser" / L"exports" / (s.profileName + L"-cookies.json")).wstring();
    auto path = EnvVar(L"LINGBUILDER_NATIVE_COOKIE_EXPORT_PATH");
    if (path.empty()) {
        try { fs::create_directories(fs::path(defaultPath).parent_path()); } catch (...) {}
        path = PickFile(true, L"JSON Cookie 文件 (*.json)\0*.json\0所有文件 (*.*)\0*.*\0", defaultPath);
    }
    if (path.empty()) return;
    try {
        fs::create_directories(fs::path(path).parent_path());
    } catch (...) {
        g_status = L"Cookie 导出失败：无法创建目标目录。";
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    std::wstring buffer;
    if (!ExportCookiesJsonSnapshot(s.host, buffer)) {
        g_status = L"Cookie 导出失败：读取浏览器 Cookie 超时。";
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    std::ofstream file(fs::path(path), std::ios::binary);
    if (!file) {
        g_status = L"Cookie 导出失败：无法写入文件。";
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    auto utf8 = WideToUtf8(buffer);
    file.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
    g_status = L"Cookie 已导出：" + path;
    InvalidateRect(g_main, nullptr, FALSE);
}

void ImportCookies(int index) {
    if (index < 0 || index >= static_cast<int>(g_sessions.size())) return;
    OpenSession(index);
    if (!WaitForBrowserReady(g_sessions[index].host)) {
        g_status = L"Cookie 导入失败：浏览器尚未就绪。";
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    auto path = EnvVar(L"LINGBUILDER_NATIVE_COOKIE_IMPORT_PATH");
    if (path.empty()) {
        path = PickFile(false, L"JSON Cookie 文件 (*.json)\0*.json\0所有文件 (*.*)\0*.*\0", L"");
    }
    if (path.empty()) return;
    if (!fs::exists(path)) {
        g_status = L"Cookie 导入失败：文件不存在。";
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    std::ifstream file(fs::path(path), std::ios::binary);
    if (!file) {
        g_status = L"Cookie 导入失败：无法读取文件。";
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    auto json = Utf8ToWide(bytes);
    int count = CnBrowser_ImportCookiesJson(g_sessions[index].host, json.c_str());
    try {
        auto snapshot = CookieSnapshotPath(g_sessions[index]);
        fs::create_directories(snapshot.parent_path());
        std::ofstream snapshotFile(snapshot, std::ios::binary);
        snapshotFile.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    } catch (...) {
    }
    CnBrowser_SetUrl(g_sessions[index].host, g_sessions[index].url.c_str());
    g_status = L"Cookie 已导入：" + std::to_wstring(count) + L" 条";
    InvalidateRect(g_main, nullptr, FALSE);
}

std::wstring SessionsJsonForPackage(const std::vector<BrowserSession>& sessions) {
    std::wostringstream json;
    json << L"{\n  \"version\": 1,\n  \"sessions\": [\n";
    for (size_t i = 0; i < sessions.size(); ++i) {
        const auto& s = sessions[i];
        json << L"    {"
             << L"\"id\":\"" << JsonEscape(s.id) << L"\","
             << L"\"name\":\"" << JsonEscape(s.name) << L"\","
             << L"\"url\":\"" << JsonEscape(s.url) << L"\","
             << L"\"profileName\":\"" << JsonEscape(s.profileName) << L"\","
             << L"\"pinned\":" << (s.pinned ? L"true" : L"false") << L","
             << L"\"cookieFile\":\"cookies/" << JsonEscape(s.profileName) << L".json\""
             << L"}" << (i + 1 == sessions.size() ? L"" : L",") << L"\n";
    }
    json << L"  ]\n}\n";
    return json.str();
}

bool WriteUtf8File(const fs::path& path, const std::wstring& text) {
    try {
        fs::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::binary);
        if (!file) return false;
        const auto utf8 = WideToUtf8(text);
        file.write(utf8.data(), static_cast<std::streamsize>(utf8.size()));
        return true;
    } catch (...) {
        return false;
    }
}

std::wstring ReadUtf8File(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return L"";
    std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return Utf8ToWide(bytes);
}

void ExportAllSessionsPackage() {
    ClearHoverState();
    for (auto& session : g_sessions) {
        if (session.host) SaveCookieSnapshot(session);
    }
    auto defaultRoot = fs::path(LocalAppDataPath()) / L"LingBuilder" / L"NativeMultiSessionBrowser" / L"exports";
    try { fs::create_directories(defaultRoot); } catch (...) {}
    auto target = EnvVar(L"LINGBUILDER_NATIVE_SESSION_PACKAGE_EXPORT_PATH");
    if (target.empty()) {
        auto folder = PickFolder(L"选择会话包导出位置");
        if (folder.empty()) return;
        SYSTEMTIME st {};
        GetLocalTime(&st);
        wchar_t name[96] {};
        swprintf_s(name, L"LingBuilderSessions-%04d%02d%02d-%02d%02d%02d.lbsession",
            st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        target = (fs::path(folder) / name).wstring();
    }
    fs::path packageDir(target);
    try {
        if (fs::exists(packageDir)) fs::remove_all(packageDir);
        fs::create_directories(packageDir / L"cookies");
    } catch (...) {
        g_status = L"导出会话包失败：无法创建导出目录。";
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    int cookieFiles = 0;
    for (const auto& session : g_sessions) {
        std::wstring cookieJson = L"[\n]";
        const auto snapshot = CookieSnapshotPath(session);
        if (fs::exists(snapshot)) {
            cookieJson = ReadUtf8File(snapshot);
            if (cookieJson.empty()) cookieJson = L"[\n]";
        }
        if (WriteUtf8File(packageDir / L"cookies" / (session.profileName + L".json"), cookieJson)) {
            ++cookieFiles;
        }
    }
    std::wostringstream manifest;
    manifest << L"{\n"
             << L"  \"format\":\"LingBuilder.NativeMultiSessionBrowser.SessionPackage\",\n"
             << L"  \"version\":1,\n"
             << L"  \"sessionCount\":" << g_sessions.size() << L",\n"
             << L"  \"cookieFileCount\":" << cookieFiles << L"\n"
             << L"}\n";
    if (!WriteUtf8File(packageDir / L"manifest.json", manifest.str()) ||
        !WriteUtf8File(packageDir / L"sessions.json", SessionsJsonForPackage(g_sessions))) {
        g_status = L"导出会话包失败：无法写入清单文件。";
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    g_status = L"已导出全部会话和 Cookie：" + packageDir.wstring();
    InvalidateRect(g_main, nullptr, FALSE);
}

std::vector<BrowserSession> ParseSessionsForImport(const std::wstring& text, const fs::path& packageDir) {
    std::vector<BrowserSession> sessions;
    size_t pos = 0;
    while ((pos = text.find(L"{", pos)) != std::wstring::npos) {
        auto end = text.find(L"}", pos);
        if (end == std::wstring::npos) break;
        auto obj = text.substr(pos, end - pos + 1);
        if (obj.find(L"\"name\"") != std::wstring::npos && obj.find(L"\"url\"") != std::wstring::npos) {
            BrowserSession s;
            s.id = NowId() + L"-import-" + std::to_wstring(sessions.size() + 1);
            s.name = JsonReadString(obj, L"name");
            s.url = JsonReadString(obj, L"url");
            const auto oldProfile = JsonReadString(obj, L"profileName");
            s.profileName = L"import-" + std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(sessions.size() + 1);
            s.profilePath = (fs::path(g_profileRoot) / s.profileName).wstring();
            s.pinned = JsonReadBool(obj, L"pinned");
            if (s.name.empty()) s.name = L"导入会话";
            if (s.url.empty()) s.url = L"https://www.doubao.com/chat/";
            const auto cookieFile = JsonReadString(obj, L"cookieFile");
            fs::path sourceCookie = cookieFile.empty()
                ? (packageDir / L"cookies" / (oldProfile + L".json"))
                : (packageDir / fs::path(cookieFile));
            try {
                if (fs::exists(sourceCookie)) {
                    fs::create_directories(fs::path(s.profilePath));
                    fs::copy_file(sourceCookie, CookieSnapshotPath(s), fs::copy_options::overwrite_existing);
                }
            } catch (...) {
            }
            sessions.push_back(std::move(s));
        }
        pos = end + 1;
    }
    return sessions;
}

void ImportAllSessionsPackage() {
    ClearHoverState();
    auto path = EnvVar(L"LINGBUILDER_NATIVE_SESSION_PACKAGE_IMPORT_PATH");
    if (path.empty()) {
        path = PickFile(false,
            L"LingBuilder 会话包清单 (manifest.json;sessions.json)\0manifest.json;sessions.json\0JSON 文件 (*.json)\0*.json\0所有文件 (*.*)\0*.*\0",
            L"");
    }
    if (path.empty()) return;
    fs::path selected(path);
    fs::path packageDir = fs::is_directory(selected) ? selected : selected.parent_path();
    fs::path sessionsPath = fs::is_directory(selected) ? (selected / L"sessions.json") :
        (selected.filename() == L"sessions.json" ? selected : packageDir / L"sessions.json");
    auto text = ReadUtf8File(sessionsPath);
    if (text.empty()) {
        g_status = L"导入会话包失败：未找到 sessions.json。";
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    auto imported = ParseSessionsForImport(text, packageDir);
    if (imported.empty()) {
        g_status = L"导入会话包失败：没有读取到会话。";
        InvalidateRect(g_main, nullptr, FALSE);
        return;
    }
    const int count = static_cast<int>(imported.size());
    for (auto& session : imported) {
        g_sessions.push_back(std::move(session));
    }
    SaveSessions();
    ClampScrollOffset();
    g_status = L"已导入会话包：" + std::to_wstring(count) + L" 个会话。";
    InvalidateRect(g_main, nullptr, FALSE);
}

void CookieMenu(int index) {
    ClearHoverState();
    POINT pt {};
    GetCursorPos(&pt);
    int cmd = ShowDarkPopupMenu({
        { 1, L"导入 Cookie" },
        { 2, L"导出 Cookie" },
        { 0, L"" },
        { 3, L"导出全部会话包" },
        { 4, L"导入会话包" }
    }, pt);
    if (cmd == 1) ImportCookies(index);
    if (cmd == 2) ExportCookies(index);
    if (cmd == 3) ExportAllSessionsPackage();
    if (cmd == 4) ImportAllSessionsPackage();
    ClearHoverState();
    InvalidateRect(g_main, nullptr, FALSE);
}

void ShowGlobalSessionPackageMenu() {
    ClearHoverState();
    POINT pt {};
    GetCursorPos(&pt);
    int cmd = ShowDarkPopupMenu({
        { 1, L"新增会话" },
        { 0, L"" },
        { 2, L"导出全部会话包" },
        { 3, L"导入会话包" }
    }, pt);
    if (cmd == 1) AddSession();
    if (cmd == 2) ExportAllSessionsPackage();
    if (cmd == 3) ImportAllSessionsPackage();
    ClearHoverState();
    InvalidateRect(g_main, nullptr, FALSE);
}

void DeleteSession(int index) {
    if (index < 0 || index >= static_cast<int>(g_sessions.size())) return;
    auto name = g_sessions[index].name;
    auto profile = g_sessions[index].profilePath;
    std::wstring body = L"将删除会话列表记录，并尝试删除本地 Profile / Cookie 记忆数据。\n此操作不可撤销，请确认你确实要删除该浏览器会话。";
    if (!ConfirmDanger(L"删除浏览器会话", L"确定删除“" + name + L"”吗？", body, L"删除")) return;
    CloseSessionBrowser(index);
    g_sessions.erase(g_sessions.begin() + index);
    try {
        if (!profile.empty() && fs::exists(profile)) fs::remove_all(profile);
    } catch (...) {
        g_status = L"会话已删除，但 Profile 目录删除失败。";
    }
    if (g_selectedIndex >= static_cast<int>(g_sessions.size())) g_selectedIndex = static_cast<int>(g_sessions.size()) - 1;
    ClampScrollOffset();
    SaveSessions();
    InvalidateRect(g_main, nullptr, FALSE);
}

void ShowSessionContextMenu(int index);

void HandleButton(int index, CardButton button) {
    const bool feedbackCandidate =
        button == CardButton::Open ||
        button == CardButton::Close ||
        button == CardButton::Rename ||
        button == CardButton::MoveUp ||
        button == CardButton::MoveDown ||
        button == CardButton::Top ||
        button == CardButton::Bottom;
    ClearHoverState();
    switch (button) {
    case CardButton::Open: OpenSession(index); break;
    case CardButton::Close: CloseSessionBrowser(index); break;
    case CardButton::Rename: RenameSession(index); break;
    case CardButton::MoveUp: MoveSession(index, index - 1); break;
    case CardButton::MoveDown: MoveSession(index, index + 1); break;
    case CardButton::Top: MoveSession(index, 0); break;
    case CardButton::Bottom: MoveSession(index, static_cast<int>(g_sessions.size()) - 1); break;
    case CardButton::Cookie: ShowSessionContextMenu(index); break;
    case CardButton::Delete: DeleteSession(index); break;
    default: break;
    }
    if (feedbackCandidate && !g_sessions.empty()) {
        g_feedbackCardIndex = std::clamp(index, 0, static_cast<int>(g_sessions.size()) - 1);
        g_feedbackCardButton = button;
        g_feedbackCardButtonUntilTick = GetTickCount64() + 900;
    }
    ClearHoverState();
    InvalidateRect(g_main, nullptr, FALSE);
}

void ShowSessionContextMenu(int index) {
    if (index < 0 || index >= static_cast<int>(g_sessions.size())) return;
    ClearHoverState();
    POINT pt {};
    GetCursorPos(&pt);
    int cmd = ShowDarkPopupMenu({
        { 1, L"打开浏览器" },
        { 2, L"关闭浏览器" },
        { 3, L"重命名" },
        { 0, L"" },
        { 4, L"上移" },
        { 5, L"下移" },
        { 6, L"置顶" },
        { 7, L"沉底" },
        { 0, L"" },
        { 8, L"导入 Cookie" },
        { 9, L"导出 Cookie" },
        { 0, L"" },
        { 11, L"导出全部会话包" },
        { 12, L"导入会话包" },
        { 0, L"" },
        { 10, L"删除浏览器" }
    }, pt, 10);
    switch (cmd) {
    case 1: OpenSession(index); break;
    case 2: CloseSessionBrowser(index); break;
    case 3: RenameSession(index); break;
    case 4: MoveSession(index, index - 1); break;
    case 5: MoveSession(index, index + 1); break;
    case 6: MoveSession(index, 0); break;
    case 7: MoveSession(index, static_cast<int>(g_sessions.size()) - 1); break;
    case 8: ImportCookies(index); break;
    case 9: ExportCookies(index); break;
    case 11: ExportAllSessionsPackage(); break;
    case 12: ImportAllSessionsPackage(); break;
    case 10: DeleteSession(index); break;
    default: break;
    }
    ClearHoverState();
    InvalidateRect(g_main, nullptr, FALSE);
}

void DrawButton(HDC dc, const RECT& rect, const std::wstring& text, bool hot, bool danger) {
    const COLORREF fill = danger
        ? (hot ? Rgb(78, 33, 45) : Rgb(38, 30, 42))
        : (hot ? Rgb(58, 61, 76) : Rgb(48, 49, 52));
    const COLORREF stroke = danger
        ? (hot ? Rgb(230, 96, 116) : Rgb(120, 72, 86))
        : (hot ? Rgb(138, 180, 248) : Rgb(76, 79, 98));
    const COLORREF textColor = danger
        ? Rgb(255, 156, 170)
        : Rgb(232, 234, 237);
    FillRoundRectColor(dc, rect, fill, 6);
    StrokeRoundRectColor(dc, rect, stroke, 6);
    DrawTextIn(dc, text, const_cast<RECT&>(rect), g_smallFont, textColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void DrawCardButtonIcon(HDC dc, const RECT& r, CardButton button, COLORREF color) {
    const int cx = (r.left + r.right) / 2;
    const int cy = (r.top + r.bottom) / 2;
    const int unit = std::max(S(3), static_cast<int>(r.bottom - r.top) / 5);
    switch (button) {
    case CardButton::Open:
        {
            POINT tri[] = {
                { cx - unit / 2, cy - unit },
                { cx - unit / 2, cy + unit },
                { cx + unit, cy }
            };
            HBRUSH brush = CreateSolidBrush(color);
            HPEN pen = CreatePen(PS_SOLID, std::max(1, S(1)), color);
            auto oldBrush = SelectObject(dc, brush);
            auto oldPen = SelectObject(dc, pen);
            Polygon(dc, tri, 3);
            SelectObject(dc, oldBrush);
            SelectObject(dc, oldPen);
            DeleteObject(brush);
            DeleteObject(pen);
        }
        break;
    case CardButton::Close:
        FillRoundRectColor(dc, { cx - unit, cy - unit, cx + unit, cy + unit }, color, 1);
        break;
    case CardButton::Rename:
        DrawLine(dc, cx - unit, cy + unit, cx + unit, cy - unit, color, 1);
        DrawLine(dc, cx - unit, cy + unit + S(2), cx + unit, cy + unit + S(2), color, 1);
        break;
    case CardButton::MoveUp:
        DrawLine(dc, cx, cy + unit, cx, cy - unit, color, 1);
        DrawLine(dc, cx, cy - unit, cx - unit, cy, color, 1);
        DrawLine(dc, cx, cy - unit, cx + unit, cy, color, 1);
        break;
    case CardButton::MoveDown:
        DrawLine(dc, cx, cy - unit, cx, cy + unit, color, 1);
        DrawLine(dc, cx, cy + unit, cx - unit, cy, color, 1);
        DrawLine(dc, cx, cy + unit, cx + unit, cy, color, 1);
        break;
    case CardButton::Top:
        DrawLine(dc, cx - unit, cy - unit - S(2), cx + unit, cy - unit - S(2), color, 1);
        DrawLine(dc, cx, cy + unit, cx, cy - unit + S(2), color, 1);
        DrawLine(dc, cx, cy - unit + S(2), cx - unit, cy, color, 1);
        DrawLine(dc, cx, cy - unit + S(2), cx + unit, cy, color, 1);
        break;
    case CardButton::Bottom:
        DrawLine(dc, cx - unit, cy + unit + S(2), cx + unit, cy + unit + S(2), color, 1);
        DrawLine(dc, cx, cy - unit, cx, cy + unit - S(2), color, 1);
        DrawLine(dc, cx, cy + unit - S(2), cx - unit, cy, color, 1);
        DrawLine(dc, cx, cy + unit - S(2), cx + unit, cy, color, 1);
        break;
    case CardButton::Cookie:
        {
            RECT top { cx - unit, cy - unit, cx + unit, cy - unit / 3 };
            RECT bottom { cx - unit, cy + unit / 3, cx + unit, cy + unit };
            HPEN pen = CreatePen(PS_SOLID, std::max(1, S(1)), color);
            auto oldPen = SelectObject(dc, pen);
            auto oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
            Arc(dc, top.left, top.top, top.right, top.bottom, top.right, top.top, top.left, top.top);
            DrawLine(dc, top.left, (top.top + top.bottom) / 2, bottom.left, (bottom.top + bottom.bottom) / 2, color, 1);
            DrawLine(dc, top.right, (top.top + top.bottom) / 2, bottom.right, (bottom.top + bottom.bottom) / 2, color, 1);
            Arc(dc, bottom.left, bottom.top, bottom.right, bottom.bottom, bottom.left, bottom.bottom, bottom.right, bottom.bottom);
            SelectObject(dc, oldBrush);
            SelectObject(dc, oldPen);
            DeleteObject(pen);
        }
        break;
    case CardButton::Delete:
        DrawLine(dc, cx - unit, cy - unit, cx + unit, cy + unit, color, 1);
        DrawLine(dc, cx + unit, cy - unit, cx - unit, cy + unit, color, 1);
        break;
    default:
        break;
    }
}

void DrawCardToolButton(HDC dc, const RECT& rect, CardButton button, bool hot, bool feedback) {
    const bool primary = button == CardButton::Open;
    const bool more = button == CardButton::Cookie;
    const COLORREF fill = feedback
        ? Rgb(31, 48, 56)
        : primary
        ? (hot ? Rgb(42, 58, 82) : Rgb(34, 42, 55))
        : more
            ? (hot ? Rgb(45, 54, 68) : Rgb(35, 38, 50))
            : (hot ? Rgb(44, 49, 57) : Rgb(28, 30, 40));
    const COLORREF stroke = feedback
        ? Rgb(148, 226, 213)
        : primary
        ? (hot ? Rgb(138, 180, 248) : Rgb(76, 104, 132))
        : (hot ? Rgb(95, 99, 104) : Rgb(64, 67, 82));
    const COLORREF textColor = feedback
        ? Rgb(148, 226, 213)
        : primary
        ? Rgb(176, 205, 255)
        : (hot ? Rgb(232, 234, 237) : Rgb(189, 193, 198));
    FillRoundRectColor(dc, rect, fill, 5);
    StrokeRoundRectColor(dc, rect, stroke, 5);
    RECT text = rect;
    DrawTextIn(dc, feedback ? CardActionFeedbackLabel(button) : CardActionLabel(button), text, g_smallFont, textColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

void DrawBrowserHeaderButton(HDC dc, const RECT& rect, BrowserButton button, bool hot) {
    const bool feedback = button == g_feedbackBrowserButton && GetTickCount64() < g_feedbackBrowserButtonUntilTick;
    const COLORREF fill = feedback ? Rgb(34, 42, 55) : hot ? Rgb(48, 49, 52) : Rgb(31, 32, 43);
    const COLORREF stroke = feedback ? Rgb(148, 226, 213) : hot ? Rgb(138, 180, 248) : Rgb(69, 71, 90);
    const COLORREF textColor = feedback ? Rgb(148, 226, 213) : hot ? Rgb(232, 234, 237) : Rgb(189, 193, 198);
    FillRoundRectColor(dc, rect, fill, 5);
    StrokeRoundRectColor(dc, rect, stroke, 5);
    RECT text = rect;
    std::wstring label = feedback
        ? (button == BrowserButton::CopyUrl ? L"已复制" : L"已刷新")
        : BrowserActionLabel(button);
    DrawTextIn(dc, label, text, g_smallFont, textColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

void Paint(HWND hwnd) {
    PAINTSTRUCT ps {};
    HDC dc = BeginPaint(hwnd, &ps);
    RECT c {};
    GetClientRect(hwnd, &c);
    FillRectColor(dc, c, Rgb(24, 24, 37));
    RECT toolbar { 0, 0, c.right, S(kToolbarHeightDip) };
    FillRectColor(dc, toolbar, Rgb(32, 33, 36));
    RECT title { S(22), S(7), S(720), S(34) };
    DrawTextIn(dc, UiTitle(), title, g_heroFont, Rgb(232, 234, 237), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    RECT subtitle { S(22), S(38), S(850), S(62) };
    DrawTextIn(dc, UiSubtitle(), subtitle, g_textFont, Rgb(166, 173, 200), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    const int toolbarRightStart = std::max(S(700), static_cast<int>(c.right) - S(460));
    RECT cleanBadgeArea { toolbarRightStart - S(8), 0, c.right, S(kToolbarHeightDip) };
    FillRectColor(dc, cleanBadgeArea, Rgb(32, 33, 36));
    const bool compactBadges = c.right < S(1500);
    const bool tinyBadges = c.right < S(1240);
    const int badgeHeight = S(28);
    const int badgeGap = S(10);
    const int nativeW = tinyBadges ? S(82) : compactBadges ? S(98) : S(132);
    const int browserW = tinyBadges ? S(104) : compactBadges ? S(116) : S(150);
    const int memoryW = compactBadges ? 0 : S(98);
    const int totalBadgeW = nativeW + browserW + (memoryW > 0 ? memoryW + badgeGap : 0) + badgeGap;
    int badgeX = c.right - S(20) - totalBadgeW;
    int adaptiveTop = S(17);
    RECT adaptiveNative { badgeX, adaptiveTop, badgeX + nativeW, adaptiveTop + badgeHeight };
    badgeX += nativeW + badgeGap;
    RECT adaptiveBrowser { badgeX, adaptiveTop, badgeX + browserW, adaptiveTop + badgeHeight };
    badgeX += browserW + badgeGap;
    FillRoundRectColor(dc, adaptiveNative, Rgb(34, 42, 55), 13);
    StrokeRoundRectColor(dc, adaptiveNative, Rgb(72, 96, 130), 13);
    DrawTextIn(dc, tinyBadges ? UiNativeBadgeShort() : UiNativeBadge(), adaptiveNative, g_smallFont, Rgb(138, 180, 248), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    FillRoundRectColor(dc, adaptiveBrowser, Rgb(37, 52, 68), 13);
    StrokeRoundRectColor(dc, adaptiveBrowser, Rgb(76, 104, 132), 13);
    DrawTextIn(dc, tinyBadges ? UiBrowserBadgeShort() : UiBrowserBadge(), adaptiveBrowser, g_smallFont, Rgb(232, 234, 237), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (memoryW > 0) {
        RECT adaptiveMemory { badgeX, adaptiveTop, badgeX + memoryW, adaptiveTop + badgeHeight };
        FillRoundRectColor(dc, adaptiveMemory, Rgb(48, 49, 52), 13);
        StrokeRoundRectColor(dc, adaptiveMemory, Rgb(72, 74, 88), 13);
        DrawTextIn(dc, UiMemoryBadge(), adaptiveMemory, g_smallFont, Rgb(166, 173, 200), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    const int sidebarWidth = SidebarWidthPx();
    RECT side { 0, S(kToolbarHeightDip), sidebarWidth, c.bottom };
    FillRectColor(dc, side, Rgb(30, 30, 46));
    RECT sideDivider { sidebarWidth - S(1), S(kToolbarHeightDip), sidebarWidth, c.bottom };
    FillRectColor(dc, sideDivider, Rgb(69, 71, 90));
    RECT toggle = SidebarToggleButtonRect();
    FillRoundRectColor(dc, toggle, g_hoverSidebarToggle ? Rgb(37, 52, 68) : Rgb(31, 32, 43), 12);
    StrokeRoundRectColor(dc, toggle, g_hoverSidebarToggle ? Rgb(138, 180, 248) : Rgb(72, 82, 112), 12);
    const int toggleCx = (toggle.left + toggle.right) / 2;
    const int toggleCy = (toggle.top + toggle.bottom) / 2;
    if (g_sidebarCollapsed) {
        DrawLine(dc, toggleCx - S(4), toggleCy - S(11), toggleCx + S(5), toggleCy, Rgb(138, 180, 248), 2);
        DrawLine(dc, toggleCx + S(5), toggleCy, toggleCx - S(4), toggleCy + S(11), Rgb(138, 180, 248), 2);
    } else {
        DrawLine(dc, toggleCx + S(4), toggleCy - S(11), toggleCx - S(5), toggleCy, Rgb(138, 180, 248), 2);
        DrawLine(dc, toggleCx - S(5), toggleCy, toggleCx + S(4), toggleCy + S(11), Rgb(138, 180, 248), 2);
    }

    if (g_sidebarCollapsed) {
        RECT miniCount { S(8), S(kToolbarHeightDip + 14), sidebarWidth - S(8), S(kToolbarHeightDip + 42) };
        FillRoundRectColor(dc, miniCount, Rgb(34, 42, 55), 10);
        StrokeRoundRectColor(dc, miniCount, Rgb(72, 96, 130), 10);
        DrawTextIn(dc, std::to_wstring(g_sessions.size()), miniCount, g_smallFont, Rgb(138, 180, 248), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RECT miniText { S(8), toggle.bottom + S(18), sidebarWidth - S(8), toggle.bottom + S(120) };
        DrawTextIn(dc, L"会\n话", miniText, g_titleFont, Rgb(189, 193, 198), DT_CENTER | DT_TOP | DT_WORDBREAK);
    } else {
        RECT listTitle { S(22), S(kToolbarHeightDip + 8), S(116), S(kToolbarHeightDip + 34) };
        DrawTextIn(dc, UiSessionListTitle(), listTitle, g_titleFont, Rgb(232, 234, 237), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        RECT countBadge { S(116), S(kToolbarHeightDip + 11), S(154), S(kToolbarHeightDip + 32) };
        FillRoundRectColor(dc, countBadge, Rgb(48, 49, 52), 9);
        StrokeRoundRectColor(dc, countBadge, Rgb(72, 74, 88), 9);
        DrawTextIn(dc, std::to_wstring(g_sessions.size()), countBadge, g_smallFont, Rgb(138, 180, 248), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RECT addButton = AddSessionButtonRect();
        FillRoundRectColor(dc, addButton, g_hoverAddSession ? Rgb(48, 49, 52) : Rgb(31, 32, 43), 6);
        StrokeRoundRectColor(dc, addButton, g_hoverAddSession ? Rgb(138, 180, 248) : Rgb(69, 71, 90), 6);
        const int addCx = (addButton.left + addButton.right) / 2;
        const int addCy = (addButton.top + addButton.bottom) / 2;
        DrawLine(dc, addCx - S(5), addCy, addCx + S(5), addCy, Rgb(232, 234, 237), 1);
        DrawLine(dc, addCx, addCy - S(5), addCx, addCy + S(5), Rgb(232, 234, 237), 1);
    }

    if (!g_sidebarCollapsed) {
    RECT listClipRect { 0, S(SideListTopDip()), sidebarWidth - S(1), SideListBottomDip() };
    HRGN listClip = CreateRectRgn(listClipRect.left, listClipRect.top, listClipRect.right, listClipRect.bottom);
    SelectClipRgn(dc, listClip);
    for (int i = 0; i < static_cast<int>(g_sessions.size()); ++i) {
        const auto& s = g_sessions[i];
        RECT card = CardRect(i);
        if (card.bottom < listClipRect.top || card.top > listClipRect.bottom) continue;
        bool hovered = i == g_hoverIndex;
        bool active = s.active;
        bool opened = s.host != nullptr;
        if (active || hovered) {
            RECT glow { card.left + S(2), card.top + S(3), card.right + S(2), card.bottom + S(3) };
            FillRoundRectColor(dc, glow, active ? Rgb(28, 42, 56) : Rgb(25, 27, 39), 8);
        }
        FillRoundRectColor(dc, card, active ? Rgb(34, 42, 55) : hovered ? Rgb(36, 37, 50) : Rgb(24, 24, 37), 7);
        StrokeRoundRectColor(dc, card, active ? Rgb(138, 180, 248) : opened ? Rgb(110, 135, 170) : hovered ? Rgb(95, 99, 118) : Rgb(69, 71, 90), 7);
        if (active) {
            RECT accent { card.left, card.top + S(7), card.left + S(3), card.bottom - S(7) };
            FillRoundRectColor(dc, accent, Rgb(138, 180, 248), 2);
        }
        RECT stateDot { card.left + S(16), card.top + S(17), card.left + S(26), card.top + S(27) };
        FillRoundRectColor(dc, stateDot, active ? Rgb(138, 180, 248) : opened ? Rgb(148, 226, 213) : Rgb(95, 99, 118), 5);
        RECT name { card.left + S(34), card.top + S(9), card.right - S(104), card.top + S(33) };
        DrawTextIn(dc, s.name, name, g_titleFont, Rgb(232, 234, 237), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT pill { card.right - S(98), card.top + S(9), card.right - S(16), card.top + S(33) };
        FillRoundRectColor(dc, pill, opened ? Rgb(37, 52, 68) : Rgb(38, 38, 52), 4);
        StrokeRoundRectColor(dc, pill, opened ? Rgb(138, 180, 248) : Rgb(76, 79, 98), 4);
        DrawTextIn(dc, opened ? (active ? L"当前" : L"已开") : L"未开", pill, g_smallFont, opened ? Rgb(138, 180, 248) : Rgb(166, 173, 200), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        RECT detail { card.left + S(16), card.top + S(39), card.right - S(16), card.top + S(62) };
        const bool hoverTool = hovered && g_hoverButton != CardButton::None;
        const std::wstring detailText = hoverTool ? CardActionDescription(g_hoverButton) : DisplayUrl(s);
        DrawTextIn(dc, detailText, detail, g_smallFont, hoverTool ? Rgb(138, 180, 248) : Rgb(166, 173, 200), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT toolTray { card.left + S(12), card.bottom - S(43), card.right - S(12), card.bottom - S(7) };
        FillRoundRectColor(dc, toolTray, active ? Rgb(27, 31, 42) : Rgb(18, 19, 29), 6);
        StrokeRoundRectColor(dc, toolTray, active ? Rgb(58, 70, 90) : Rgb(42, 44, 58), 6);

        for (auto [button, rect] : CardButtons(card)) {
            const bool feedback = i == g_feedbackCardIndex &&
                button == g_feedbackCardButton &&
                GetTickCount64() < g_feedbackCardButtonUntilTick;
            DrawCardToolButton(dc, rect, button, hovered && g_hoverButton == button, feedback);
        }
    }
    SelectClipRgn(dc, nullptr);
    DeleteObject(listClip);

    const int maxScroll = MaxScrollOffsetDip();
    if (maxScroll > 0) {
        RECT track = ScrollTrackRect();
        FillRoundRectColor(dc, track, Rgb(24, 24, 37), 4);
        StrokeRoundRectColor(dc, track, Rgb(42, 44, 58), 4);
        RECT thumb = ScrollThumbRect();
        const bool scrollHot = g_hoverIndex >= 0;
        FillRoundRectColor(dc, thumb, scrollHot ? Rgb(138, 180, 248) : Rgb(95, 99, 118), 4);
    }
    }

    auto br = BrowserRect();
    FillRoundRectColor(dc, br, Rgb(32, 33, 36), 7);
    StrokeRoundRectColor(dc, br, Rgb(69, 71, 90), 7);
    const bool hasOpenBrowser = g_selectedIndex >= 0 &&
        g_selectedIndex < static_cast<int>(g_sessions.size()) &&
        g_sessions[g_selectedIndex].host != nullptr;
    if (hasOpenBrowser) {
        RECT header { br.left + S(1), br.top + S(1), br.right - S(1), br.top + S(kBrowserHeaderHeightDip) };
        FillRoundRectColor(dc, header, Rgb(41, 42, 45), 7);
        RECT headerBottom { br.left + S(1), br.top + S(kBrowserHeaderHeightDip - 10), br.right - S(1), br.top + S(kBrowserHeaderHeightDip + 1) };
        FillRectColor(dc, headerBottom, Rgb(41, 42, 45));
        RECT dot { header.left + S(16), header.top + S(13), header.left + S(24), header.top + S(21) };
        FillRoundRectColor(dc, dot, Rgb(138, 180, 248), 4);
        RECT sessionTitle { header.left + S(34), header.top + S(3), header.right - S(184), header.top + S(25) };
        DrawTextIn(dc, g_sessions[g_selectedIndex].name, sessionTitle, g_titleFont, Rgb(232, 234, 237), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT urlText { header.left + S(34), header.top + S(25), header.right - S(184), header.bottom - S(4) };
        DrawTextIn(dc, BrowserHeaderUrlText(g_sessions[g_selectedIndex]), urlText, g_smallFont, Rgb(189, 193, 198), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        DrawBrowserHeaderButton(dc, BrowserHeaderButtonRect(BrowserButton::Reload), BrowserButton::Reload, g_hoverBrowserButton == BrowserButton::Reload);
        DrawBrowserHeaderButton(dc, BrowserHeaderButtonRect(BrowserButton::CopyUrl), BrowserButton::CopyUrl, g_hoverBrowserButton == BrowserButton::CopyUrl);
        RECT divider { br.left + S(6), br.top + S(kBrowserHeaderHeightDip), br.right - S(6), br.top + S(kBrowserHeaderHeightDip + 1) };
        FillRectColor(dc, divider, Rgb(60, 64, 67));
        if (!IsBrowserReady(g_sessions[g_selectedIndex].host)) {
            RECT content = BrowserContentRect();
            FillRectColor(dc, content, Rgb(32, 33, 36));
            const int cx = (content.left + content.right) / 2;
            const int cy = (content.top + content.bottom) / 2 - S(20);
            RECT pulse { cx - S(22), cy - S(22), cx + S(22), cy + S(22) };
            FillRoundRectColor(dc, pulse, Rgb(48, 49, 52), 12);
            StrokeRoundRectColor(dc, pulse, Rgb(76, 79, 98), 12);
            RECT dot { cx - S(5), cy - S(5), cx + S(5), cy + S(5) };
            FillRoundRectColor(dc, dot, Rgb(138, 180, 248), 5);
            RECT loading { content.left + S(36), cy + S(34), content.right - S(36), cy + S(62) };
            DrawTextIn(dc, UiLoadingTitle(), loading, g_titleFont, Rgb(232, 234, 237), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            RECT hint { content.left + S(90), cy + S(62), content.right - S(90), cy + S(92) };
            DrawTextIn(dc, UiLoadingHint(), hint, g_textFont, Rgb(166, 173, 200), DT_CENTER | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }
    if (!hasOpenBrowser) {
        const int browserW = br.right - br.left;
        const int browserH = br.bottom - br.top;
        const bool compactEmpty = browserH < S(460) || browserW < S(720);
        const int panelW = std::min(S(620), std::max(S(420), static_cast<int>(br.right - br.left - S(160))));
        const int panelH = compactEmpty ? S(278) : S(330);
        const int panelLeft = br.left + (static_cast<int>(br.right - br.left) - panelW) / 2;
        const int panelTop = br.top + (static_cast<int>(br.bottom - br.top) - panelH) / 2 - S(10);
        RECT panel { panelLeft, panelTop, panelLeft + panelW, panelTop + panelH };
        FillRoundRectColor(dc, panel, Rgb(28, 30, 43), 10);
        StrokeRoundRectColor(dc, panel, Rgb(72, 82, 112), 10);

        RECT iconBox { panel.left + S(28), panel.top + S(28), panel.left + S(84), panel.top + S(84) };
        FillRoundRectColor(dc, iconBox, Rgb(34, 42, 55), 14);
        StrokeRoundRectColor(dc, iconBox, Rgb(87, 112, 150), 14);
        RECT iconInner { iconBox.left + S(14), iconBox.top + S(14), iconBox.right - S(14), iconBox.bottom - S(14) };
        DrawCardButtonIcon(dc, iconInner, CardButton::Open, Rgb(138, 180, 248));

        RECT empty { panel.left + S(104), panel.top + S(26), panel.right - S(28), panel.top + S(60) };
        DrawTextIn(dc, UiEmptyTitle(), empty, g_heroFont, Rgb(232, 234, 237), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT hint { panel.left + S(104), panel.top + S(64), panel.right - S(28), panel.top + S(106) };
        DrawTextIn(dc, UiEmptyHint(), hint, g_textFont, Rgb(166, 173, 200), DT_LEFT | DT_TOP | DT_WORDBREAK);

        struct EmptyFeature { const wchar_t* title; const wchar_t* desc; COLORREF color; };
        EmptyFeature features[] {
            { L"独立 Profile", L"每个会话使用独立数据目录，适合多账号登录。", Rgb(138, 180, 248) },
            { L"Cookie 迁移", L"通过“更多”导入或导出常见 JSON Cookie。", Rgb(148, 226, 213) },
            { L"关闭不删除", L"关闭浏览器只释放当前窗口，会话和记忆仍保留。", Rgb(249, 226, 175) }
        };
        int rowTop = panel.top + (compactEmpty ? S(118) : S(128));
        const int rowH = compactEmpty ? S(44) : S(54);
        const int rowGap = compactEmpty ? S(10) : S(8);
        for (const auto& feature : features) {
            RECT row { panel.left + S(28), rowTop, panel.right - S(28), rowTop + rowH };
            FillRoundRectColor(dc, row, Rgb(24, 26, 38), 7);
            StrokeRoundRectColor(dc, row, Rgb(50, 54, 74), 7);
            RECT bullet { row.left + S(16), row.top + rowH / 2 - S(5), row.left + S(26), row.top + rowH / 2 + S(5) };
            FillRoundRectColor(dc, bullet, feature.color, 5);
            RECT title { row.left + S(40), row.top + S(5), row.right - S(16), row.top + S(26) };
            DrawTextIn(dc, feature.title, title, g_titleFont, Rgb(232, 234, 237), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (!compactEmpty) {
                RECT desc { row.left + S(40), row.top + S(29), row.right - S(16), row.bottom - S(6) };
                DrawTextIn(dc, feature.desc, desc, g_smallFont, Rgb(166, 173, 200), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
            rowTop += rowH + rowGap;
        }
    }
    if (g_modalDimVisible) {
        BLENDFUNCTION blend { AC_SRC_OVER, 0, 118, 0 };
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, c.right, c.bottom);
        auto oldBmp = SelectObject(mem, bmp);
        RECT overlay { 0, 0, c.right, c.bottom };
        FillRectColor(mem, overlay, Rgb(0, 0, 0));
        AlphaBlend(dc, 0, 0, c.right, c.bottom, mem, 0, 0, c.right, c.bottom, blend);
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
        DeleteDC(mem);
    }
    RECT statusBar { SidebarWidthPx() + S(14), c.bottom - S(kStatusBarHeightDip + 6), c.right - S(14), c.bottom - S(6) };
    FillRoundRectColor(dc, statusBar, Rgb(31, 32, 43), 7);
    StrokeRoundRectColor(dc, statusBar, Rgb(58, 60, 74), 7);
    const bool browserReady = hasOpenBrowser &&
        g_selectedIndex >= 0 &&
        g_selectedIndex < static_cast<int>(g_sessions.size()) &&
        IsBrowserReady(g_sessions[g_selectedIndex].host);
    RECT statusDot { statusBar.left + S(14), statusBar.top + S(12), statusBar.left + S(22), statusBar.top + S(20) };
    FillRoundRectColor(dc, statusDot, browserReady ? Rgb(148, 226, 213) : hasOpenBrowser ? Rgb(249, 226, 175) : Rgb(138, 180, 248), 4);
    const int statusBarWidth = statusBar.right - statusBar.left;
    const bool showStatusTag = statusBarWidth >= S(760);
    RECT statusText { statusBar.left + S(32), statusBar.top, showStatusTag ? statusBar.right - S(228) : statusBar.right - S(14), statusBar.bottom };
    DrawTextIn(dc, g_status.empty() ? UiReadyStatus() : g_status, statusText, g_textFont, Rgb(189, 193, 198), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (showStatusTag) {
        RECT statusTag { statusBar.right - S(214), statusBar.top + S(5), statusBar.right - S(14), statusBar.bottom - S(5) };
        FillRoundRectColor(dc, statusTag, Rgb(34, 42, 55), 10);
        StrokeRoundRectColor(dc, statusTag, Rgb(72, 96, 130), 10);
        DrawTextIn(dc, L"独立会话 · 本地记忆", statusTag, g_smallFont, Rgb(138, 180, 248), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    EndPaint(hwnd, &ps);
}

void DestroyResources() {
    HideTooltip();
    for (auto& s : g_sessions) {
        if (s.host) {
            SaveCookieSnapshot(s);
            CnBrowser_DestroyHost(s.host);
            s.host = nullptr;
        }
    }
    DeleteFonts();
    if (g_browserRuntimeInitialized) {
        CnBrowser_Shutdown();
        g_browserRuntimeInitialized = false;
    }
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        g_main = hwnd;
        ApplyDarkTitleBar(hwnd);
        g_currentDpi = GetDpiForWindow(hwnd);
        RecreateFonts();
        LoadSessions();
        ResetStartupBrowserState();
        if (HasCommandLineSwitch(L"--lingbuilder-export-session-package")) {
            ExportAllSessionsPackage();
        }
        if (HasCommandLineSwitch(L"--lingbuilder-import-session-package")) {
            ImportAllSessionsPackage();
        }
        SetTimer(hwnd, kStatusTimer, 1000, nullptr);
        RegisterHotKey(hwnd, kHotkeyToggleSidebar, MOD_CONTROL | MOD_NOREPEAT, 'B');
        if (HasCommandLineSwitch(L"--lingbuilder-verify-open-welcome")) {
            SetTimer(hwnd, kVerifyOpenWelcomeTimer, 300, nullptr);
        }
        return 0;
    case WM_HOTKEY:
        if (wp == kHotkeyToggleSidebar) {
            ToggleSidebarCollapsed();
            return 0;
        }
        return 0;
    case WM_GETMINMAXINFO:
        {
            auto* info = reinterpret_cast<MINMAXINFO*>(lp);
            if (info) {
                RECT minRect { 0, 0, S(1160), S(640) };
                AdjustWindowRectExForDpi(&minRect,
                    WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                    FALSE,
                    0,
                    Dpi());
                info->ptMinTrackSize.x = minRect.right - minRect.left;
                info->ptMinTrackSize.y = minRect.bottom - minRect.top;
            }
        }
        return 0;
    case WM_DPICHANGED:
        g_currentDpi = HIWORD(wp);
        RecreateFonts();
        if (auto* suggested = reinterpret_cast<RECT*>(lp)) {
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                suggested->right - suggested->left, suggested->bottom - suggested->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
        LayoutBrowsers();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_SIZE:
        ClampScrollOffset();
        LayoutBrowsers();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_MOUSEMOVE:
        {
            POINT pt { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            RECT addRect = AddSessionButtonRect();
            RECT toggleRect = SidebarToggleButtonRect();
            bool hoverToggle = PtInRect(&toggleRect, pt) != 0;
            bool hoverAdd = !g_sidebarCollapsed && PtInRect(&addRect, pt) != 0;
            auto browserButton = HitTestBrowserButton(pt);
            auto hit = HitTestCardButtonOnly(pt);
            if (g_suppressTooltipUntilMove) {
                if (hoverToggle || hoverAdd || hit.index >= 0 || browserButton != BrowserButton::None) {
                    ClearHoverState();
                    return 0;
                }
                g_suppressTooltipUntilMove = false;
            }
            if (browserButton != BrowserButton::None) {
                if (g_hoverBrowserButton != browserButton || g_hoverAddSession || g_hoverSidebarToggle || g_hoverIndex != -1 || g_hoverButton != CardButton::None) {
                    g_hoverBrowserButton = browserButton;
                    g_hoverAddSession = false;
                    g_hoverSidebarToggle = false;
                    g_hoverIndex = -1;
                    g_hoverButton = CardButton::None;
                    auto description = BrowserActionDescription(browserButton);
                    g_status = g_sessions[g_selectedIndex].name + L"：" + description;
                    QueueTooltip(description);
                    InvalidateBrowserHeader();
                    InvalidateStatusBar();
                }
            } else if (hoverToggle) {
                if (!g_hoverSidebarToggle || g_hoverAddSession || g_hoverIndex != -1 || g_hoverButton != CardButton::None || g_hoverBrowserButton != BrowserButton::None) {
                    g_hoverSidebarToggle = true;
                    g_hoverAddSession = false;
                    g_hoverIndex = -1;
                    g_hoverButton = CardButton::None;
                    g_hoverBrowserButton = BrowserButton::None;
                    auto text = g_sidebarCollapsed ? L"展开会话列表（Ctrl+B）" : L"收起会话列表（Ctrl+B）";
                    g_status = text;
                    QueueTooltip(text);
                    InvalidateSidebar();
                    InvalidateStatusBar();
                }
            } else if (hoverAdd) {
                if (!g_hoverAddSession || g_hoverSidebarToggle || g_hoverIndex != -1 || g_hoverButton != CardButton::None) {
                    g_hoverAddSession = true;
                    g_hoverSidebarToggle = false;
                    g_hoverIndex = -1;
                    g_hoverButton = CardButton::None;
                    g_hoverBrowserButton = BrowserButton::None;
                    g_status = L"新增会话：创建一个新的独立浏览器会话。";
                    QueueTooltip(L"新增会话");
                    InvalidateSidebar();
                    InvalidateStatusBar();
                }
            } else if (hit.index != g_hoverIndex || hit.button != g_hoverButton || g_hoverAddSession || g_hoverSidebarToggle || g_hoverBrowserButton != BrowserButton::None) {
                g_hoverAddSession = false;
                g_hoverSidebarToggle = false;
                g_hoverBrowserButton = BrowserButton::None;
                g_hoverIndex = hit.index;
                g_hoverButton = hit.button;
                if (hit.index >= 0 && hit.button != CardButton::None) {
                    auto description = CardActionDescription(hit.button);
                    g_status = g_sessions[hit.index].name + L"：" + description;
                    HideTooltip();
                    InvalidateStatusBar();
                } else {
                    HideTooltip();
                }
                InvalidateSidebar();
            }
            TRACKMOUSEEVENT tme { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
        }
        return 0;
    case WM_MOUSELEAVE:
        g_hoverIndex = -1;
        g_hoverButton = CardButton::None;
        g_hoverAddSession = false;
        g_hoverSidebarToggle = false;
        g_suppressTooltipUntilMove = false;
        HideTooltip();
        InvalidateSidebar();
        return 0;
    case WM_LBUTTONDOWN:
        {
            SuppressTooltipAfterAction();
            POINT pt { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            RECT toggleRect = SidebarToggleButtonRect();
            if (PtInRect(&toggleRect, pt)) {
                ToggleSidebarCollapsed();
                return 0;
            }
            RECT addRect = AddSessionButtonRect();
            if (!g_sidebarCollapsed && PtInRect(&addRect, pt)) {
                AddSession();
                return 0;
            }
            auto browserButton = HitTestBrowserButton(pt);
            if (browserButton != BrowserButton::None) {
                HandleBrowserButton(browserButton);
                return 0;
            }
            if (HandleScrollTrackClick(pt)) return 0;
            auto hit = HitTest(pt);
            if (hit.index >= 0) {
                HandleButton(hit.index, hit.button);
            }
        }
        return 0;
    case WM_MOUSEWHEEL:
        {
            POINT screenPt { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            POINT clientPt = screenPt;
            ScreenToClient(hwnd, &clientPt);
            RECT side { 0, S(kToolbarHeightDip), SidebarWidthPx(), ClientRect().bottom };
            if (!g_sidebarCollapsed && PtInRect(&side, clientPt)) {
                const int delta = GET_WHEEL_DELTA_WPARAM(wp);
                g_scrollOffsetDip -= (delta / WHEEL_DELTA) * 48;
                ClampScrollOffset();
                InvalidateSidebar();
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        }
    case WM_RBUTTONUP:
        {
            POINT pt { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            RECT addRect = AddSessionButtonRect();
            if (!g_sidebarCollapsed && PtInRect(&addRect, pt)) {
                ShowGlobalSessionPackageMenu();
                return 0;
            }
            if (!g_sidebarCollapsed) {
                auto hit = HitTest(pt);
                if (hit.index >= 0) ShowSessionContextMenu(hit.index);
            }
        }
        return 0;
    case WM_TIMER:
        if (wp == kVerifyOpenWelcomeTimer) {
            KillTimer(hwnd, kVerifyOpenWelcomeTimer);
            if (!g_sessions.empty()) OpenSession(0);
            return 0;
        }
        if (wp == kTooltipTimer) {
            KillTimer(hwnd, kTooltipTimer);
            if (!g_pendingTooltipText.empty() &&
                (g_hoverSidebarToggle || g_hoverAddSession || g_hoverBrowserButton != BrowserButton::None ||
                    (g_hoverIndex >= 0 && g_hoverButton != CardButton::None))) {
                ShowTooltipNow(g_pendingTooltipText);
            } else {
                g_pendingTooltipText.clear();
            }
            return 0;
        }
        if (wp == kStatusTimer) {
            bool needsRepaint = false;
            if (g_feedbackBrowserButton != BrowserButton::None && GetTickCount64() >= g_feedbackBrowserButtonUntilTick) {
                g_feedbackBrowserButton = BrowserButton::None;
                g_feedbackBrowserButtonUntilTick = 0;
                needsRepaint = true;
            }
            if (g_feedbackCardButton != CardButton::None && GetTickCount64() >= g_feedbackCardButtonUntilTick) {
                g_feedbackCardIndex = -1;
                g_feedbackCardButton = CardButton::None;
                g_feedbackCardButtonUntilTick = 0;
                needsRepaint = true;
            }
            if (!(g_selectedIndex >= 0 && g_selectedIndex < static_cast<int>(g_sessions.size()) && g_sessions[g_selectedIndex].host)) {
                if (needsRepaint) InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            CnBrowserWebView2Status status {};
            if (CnBrowser_GetWebView2Status(g_sessions[g_selectedIndex].host, &status)) {
                if (GetTickCount64() >= g_statusHoldUntilTick) {
                    g_status = g_sessions[g_selectedIndex].name + (status.controllerCreated ? L"：WebView2 已就绪。" : L"：WebView2 创建中。");
                }
                LayoutBrowsers();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;
    case WM_PAINT:
        Paint(hwnd);
        return 0;
    case WM_DESTROY:
        UnregisterHotKey(hwnd, kHotkeyToggleSidebar);
        SaveSessions();
        DestroyResources();
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    g_instance = instance;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    g_currentDpi = GetDpiForSystem();
    auto root = fs::path(LocalAppDataPath()) / L"LingBuilder" / L"NativeMultiSessionBrowser";
    g_storePath = (root / L"sessions.json").wstring();
    g_profileRoot = (root / L"profiles").wstring();

    WNDCLASSW wc {};
    wc.hInstance = instance;
    wc.lpfnWndProc = WindowProc;
    wc.lpszClassName = L"LingBuilderNativeMultiSessionBrowser";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassW(&wc);

    RECT workArea {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    const int workWidth = static_cast<int>(workArea.right - workArea.left);
    const int workHeight = static_cast<int>(workArea.bottom - workArea.top);
    int targetClientWidth = std::min(S(1440), std::max(S(1220), workWidth - S(72)));
    int targetClientHeight = std::min(S(820), std::max(S(680), workHeight - S(72)));
    if (workWidth < S(1280)) targetClientWidth = std::max(S(980), workWidth - S(64));
    if (workHeight < S(760)) targetClientHeight = std::max(S(600), workHeight - S(64));
    RECT windowRect { 0, 0, targetClientWidth, targetClientHeight };
    AdjustWindowRectExForDpi(&windowRect, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, FALSE, 0, Dpi());
    int windowWidth = windowRect.right - windowRect.left;
    int windowHeight = windowRect.bottom - windowRect.top;
    windowWidth = std::min(windowWidth, std::max(S(900), workWidth - S(64)));
    windowHeight = std::min(windowHeight, std::max(S(560), workHeight - S(64)));
    const int windowX = workArea.left + std::max(0, (workWidth - windowWidth) / 2);
    const int windowY = workArea.top + std::max(0, (workHeight - windowHeight) / 2);

    HWND hwnd = CreateWindowExW(
        0,
        wc.lpszClassName,
        L"LingBuilder 多会话浏览器客户端 Win64",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        windowX,
        windowY,
        windowWidth,
        windowHeight,
        nullptr,
        nullptr,
        instance,
        nullptr);
    if (!hwnd) return 1;
    auto bigIcon = reinterpret_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, S(32), S(32), LR_DEFAULTCOLOR));
    auto smallIcon = reinterpret_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, S(16), S(16), LR_DEFAULTCOLOR));
    if (bigIcon) SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(bigIcon));
    if (smallIcon) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(smallIcon));
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG msg {};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
