#include "UI.h"
#include <dwmapi.h>
#include <algorithm>
#include <sstream>
#include <cmath>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dwmapi.lib")

using namespace Gdiplus;

namespace Palette {
    const Color ObsidianBg(255, 10, 12, 16);
    const Color SidebarBg(255, 15, 18, 23);
    const Color CardBg(255, 22, 26, 34);
    const Color CardElevated(255, 30, 36, 46);
    const Color InputBg(255, 14, 17, 22);
    const Color BorderSubtle(255, 48, 55, 68);
    const Color BorderGold(255, 212, 175, 106);
    const Color ChampagneGold(255, 216, 180, 112);
    const Color ChampagneHover(255, 238, 206, 142);
    const Color IvoryText(255, 246, 243, 236);
    const Color MutedText(255, 166, 175, 190);
    const Color EmeraldSuccess(255, 82, 198, 140);
    const Color CrimsonAlert(255, 232, 98, 98);
    const COLORREF InputBgRef = RGB(14, 17, 22);
    const COLORREF IvoryRef = RGB(246, 243, 236);
    const COLORREF ObsidianRef = RGB(10, 12, 16);
}

enum ControlIds {
    BTN_LOGIN_SUBMIT = 1001,
    BTN_GOTO_REGISTER = 1002,
    BTN_DEMO_FILL = 1003,
    BTN_REGISTER_SUBMIT = 1004,
    BTN_GOTO_LOGIN = 1005,

    NAV_DASHBOARD = 2001,
    NAV_TRANSACTIONS = 2002,
    NAV_LEDGER = 2003,
    NAV_PROFILE = 2004,
    NAV_FOUNDERS = 2006,
    NAV_LOGOUT = 2005,

    TAB_DEPOSIT = 3001,
    TAB_WITHDRAW = 3002,
    TAB_TRANSFER = 3003,
    BTN_EXECUTE_TX = 3004,
    BTN_QUICK_DEPOSIT = 3005,
    BTN_QUICK_TRANSFER = 3006,
    BTN_UPDATE_PROFILE = 3007,
    BTN_QUICK_WITHDRAW = 3008,
    BTN_QUICK_FOUNDERS = 3009,
    BTN_PRESET_1K = 3010,
    BTN_PRESET_5K = 3011,
    BTN_PRESET_25K = 3012,
    BTN_FOUNDERS_LEDGER = 3013,

    EDIT_1 = 4001,
    EDIT_2 = 4002,
    EDIT_3 = 4003,
    EDIT_4 = 4004,
    EDIT_5 = 4005,
    EDIT_6 = 4006,

    TIMER_ANIMATION = 9001
};

namespace {
    // Pre-built soft radial glow sprite (256x256) so we never allocate PathGradientBrush every frame
    Bitmap* CreateGlowSprite() {
        const int sz = 256;
        Bitmap* bmp = new Bitmap(sz, sz, PixelFormat32bppARGB);
        const float half = sz * 0.5f;
        for (int y = 0; y < sz; ++y) {
            float dy = (static_cast<float>(y) + 0.5f - half) / half;
            for (int x = 0; x < sz; ++x) {
                float dx = (static_cast<float>(x) + 0.5f - half) / half;
                float dist = std::sqrt(dx * dx + dy * dy);
                float falloff = 0.0f;
                if (dist < 1.0f) {
                    float inv = 1.0f - dist;
                    falloff = inv * inv * (3.0f - 2.0f * inv);
                }
                BYTE a = static_cast<BYTE>(falloff * 34.0f);
                bmp->SetPixel(x, y, Color(a, 216, 180, 112));
            }
        }
        return bmp;
    }

    Bitmap* gGlowSprite = nullptr;
    DWORD gLastTickMs = 0;
}

namespace {
    LRESULT CALLBACK FilteredEditProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
        WNDPROC prevProc = reinterpret_cast<WNDPROC>(GetPropW(hwnd, L"OrigEditProc"));
        int kind = static_cast<int>(reinterpret_cast<INT_PTR>(GetPropW(hwnd, L"EditInputKind")));

        if (uMsg == WM_CHAR) {
            wchar_t ch = static_cast<wchar_t>(wParam);
            if (ch >= 32) {
                if (kind == 1) {
                    bool ok = (ch >= L'A' && ch <= L'Z') ||
                              (ch >= L'a' && ch <= L'z') ||
                              ch == L' ' || ch == L'-' || ch == L'\'' || ch == L'.';
                    if (!ok) {
                        MessageBeep(MB_ICONWARNING);
                        return 0;
                    }
                } else if (kind == 2) {
                    bool ok = (ch >= L'0' && ch <= L'9') ||
                              ch == L' ' || ch == L'+' || ch == L'-' || ch == L'(' || ch == L')';
                    if (!ok) {
                        MessageBeep(MB_ICONWARNING);
                        return 0;
                    }
                }
            }
        } else if (uMsg == WM_PASTE) {
            if (prevProc) {
                LRESULT res = CallWindowProcW(prevProc, hwnd, uMsg, wParam, lParam);
                int len = GetWindowTextLengthW(hwnd);
                if (len > 0) {
                    std::wstring cur(len + 1, 0);
                    GetWindowTextW(hwnd, &cur[0], len + 1);
                    cur.resize(len);
                    std::wstring cleaned;
                    cleaned.reserve(cur.size());
                    for (wchar_t ch : cur) {
                        if (kind == 1) {
                            if ((ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z') ||
                                ch == L' ' || ch == L'-' || ch == L'\'' || ch == L'.') {
                                cleaned.push_back(ch);
                            }
                        } else if (kind == 2) {
                            if ((ch >= L'0' && ch <= L'9') || ch == L' ' || ch == L'+' ||
                                ch == L'-' || ch == L'(' || ch == L')') {
                                cleaned.push_back(ch);
                            }
                        } else {
                            cleaned.push_back(ch);
                        }
                    }
                    if (cleaned != cur) {
                        SetWindowTextW(hwnd, cleaned.c_str());
                    }
                }
                return res;
            }
        } else if (uMsg == WM_NCDESTROY) {
            RemovePropW(hwnd, L"OrigEditProc");
            RemovePropW(hwnd, L"EditInputKind");
        }

        if (prevProc) {
            return CallWindowProcW(prevProc, hwnd, uMsg, wParam, lParam);
        }
        return DefWindowProcW(hwnd, uMsg, wParam, lParam);
    }
}

NovaBankingUI::NovaBankingUI(HINSTANCE hInst)
    : hwndMain(NULL), hInstance(hInst), currentScreen(AppScreen::LOGIN),
      previousScreen(AppScreen::LOGIN), statusIsError(false), statusTimestamp(0),
      activeActionTab(0), ledgerScrollOffset(0), animTimerId(0), animClock(0.0f),
      screenTransition(1.0f), displayedBalance(0.0f), hasBalanceInitialized(false) {
    hFontInput = CreateFontW(22, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    hBrushInputBg = CreateSolidBrush(Palette::InputBgRef);
    hBrushWindowBg = CreateSolidBrush(Palette::ObsidianRef);
    if (!gGlowSprite) {
        gGlowSprite = CreateGlowSprite();
    }
    gLastTickMs = GetTickCount();
}

NovaBankingUI::~NovaBankingUI() {
    if (hwndMain && animTimerId) {
        KillTimer(hwndMain, animTimerId);
    }
    if (hFontInput) DeleteObject(hFontInput);
    if (hBrushInputBg) DeleteObject(hBrushInputBg);
    if (hBrushWindowBg) DeleteObject(hBrushWindowBg);
    if (gGlowSprite) {
        delete gGlowSprite;
        gGlowSprite = nullptr;
    }
}

float NovaBankingUI::Lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

float NovaBankingUI::Clamp01(float v) {
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

BYTE ScaleAlpha(BYTE baseAlpha, float factor) {
    int val = static_cast<int>(static_cast<float>(baseAlpha) * NovaBankingUI::Clamp01(factor));
    if (val < 0) val = 0;
    if (val > 255) val = 255;
    return static_cast<BYTE>(val);
}

Color WithAlpha(Color c, float factor) {
    return Color(ScaleAlpha(c.GetA(), factor), c.GetR(), c.GetG(), c.GetB());
}

std::wstring NovaBankingUI::ToWide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, NULL, 0);
    if (len <= 1) return L"";
    std::wstring wide(len - 1, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &wide[0], len);
    return wide;
}

std::string NovaBankingUI::ToUtf8(const std::wstring& wide) {
    if (wide.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, NULL, 0, NULL, NULL);
    if (len <= 1) return "";
    std::string utf8(len - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, &utf8[0], len, NULL, NULL);
    return utf8;
}

void NovaBankingUI::FillRoundedRect(Graphics& g, Brush* brush, float x, float y, float w, float h, float r) {
    if (w <= 2.0f * r || h <= 2.0f * r) {
        g.FillRectangle(brush, x, y, w, h);
        return;
    }
    GraphicsPath path;
    float d = r * 2.0f;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    g.FillPath(brush, &path);
}

void NovaBankingUI::DrawRoundedRect(Graphics& g, Pen* pen, float x, float y, float w, float h, float r) {
    if (w <= 2.0f * r || h <= 2.0f * r) {
        g.DrawRectangle(pen, x, y, w, h);
        return;
    }
    GraphicsPath path;
    float d = r * 2.0f;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    g.DrawPath(pen, &path);
}

bool NovaBankingUI::initialize(int nCmdShow) {
    WNDCLASSEXW wc = { 0 };
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = NovaBankingUI::WindowProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = hBrushWindowBg;
    wc.lpszClassName = L"NovaPrivateBankingWndClass";

    if (!RegisterClassExW(&wc)) return false;

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int winW = 1320;
    int winH = 840;
    int posX = (screenW - winW) / 2;
    int posY = (screenH - winH) / 2;

    hwndMain = CreateWindowExW(
        0,
        L"NovaPrivateBankingWndClass",
        L"NOVA PRIVATE BANKING  |  Wealth & Treasury Terminal",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        posX, posY, winW, winH,
        NULL, NULL, hInstance, this
    );

    if (!hwndMain) return false;

    BOOL darkMode = TRUE;
    DwmSetWindowAttribute(hwndMain, 20, &darkMode, sizeof(darkMode));

    // 33ms (~30 FPS) smooth UI timer with real delta-time pacing
    animTimerId = SetTimer(hwndMain, TIMER_ANIMATION, 33, NULL);
    gLastTickMs = GetTickCount();

    rebuildScreenLayout();
    ShowWindow(hwndMain, nCmdShow);
    UpdateWindow(hwndMain);
    return true;
}

int NovaBankingUI::runMessageLoop() {
    MSG msg = { 0 };
    while (GetMessage(&msg, NULL, 0, 0)) {
        if (!IsDialogMessage(hwndMain, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
    return static_cast<int>(msg.wParam);
}

void NovaBankingUI::showStatus(const std::string& msg, bool isError) {
    statusMessage = ToWide(msg);
    statusIsError = isError;
    statusTimestamp = GetTickCount();
    InvalidateRect(hwndMain, NULL, FALSE);
}

void NovaBankingUI::stepAnimations(float dt) {
    // Clamp dt so tab switching or brief freezes never cause huge animation jumps
    float safeDt = (std::min)(0.06f, (std::max)(0.004f, dt));
    animClock += safeDt;

    if (screenTransition < 1.0f) {
        screenTransition = (std::min)(1.0f, screenTransition + safeDt * 5.2f);
    }

    // Smooth frame-rate-independent exponential damping for button hovers
    float hoverAlpha = 1.0f - std::exp(-18.0f * safeDt);
    for (auto& btn : buttons) {
        float target = btn.isHovered ? 1.0f : 0.0f;
        float diff = target - btn.hoverProgress;
        if (std::fabs(diff) > 0.002f) {
            btn.hoverProgress += diff * hoverAlpha;
        } else {
            btn.hoverProgress = target;
        }
    }

    const Account* acc = bank.getCurrentAccount();
    if (acc) {
        double targetBal = acc->getBalance();
        if (!hasBalanceInitialized) {
            displayedBalance = static_cast<float>(targetBal);
            hasBalanceInitialized = true;
        } else {
            float diff = static_cast<float>(targetBal) - displayedBalance;
            if (std::fabs(diff) > 0.01f) {
                float balAlpha = 1.0f - std::exp(-11.0f * safeDt);
                displayedBalance += diff * balAlpha;
            } else {
                displayedBalance = static_cast<float>(targetBal);
            }
        }
    } else {
        hasBalanceInitialized = false;
    }

    if (!statusMessage.empty()) {
        if (GetTickCount() - statusTimestamp > 7000) {
            statusMessage.clear();
        }
    }

    if (hwndMain) {
        InvalidateRect(hwndMain, NULL, FALSE);
    }
}

void NovaBankingUI::drawAnimatedIcon(Graphics& g, AnimatedIconType type, float cx, float cy, float size,
                                   Color color, float hoverBoost, float phase) {
    if (type == AnimatedIconType::NONE) return;

    float scale = 1.0f + hoverBoost * 0.12f;
    float pulse = 0.5f + 0.5f * std::sin(phase * 2.8f);

    GraphicsState st = g.Save();
    g.TranslateTransform(cx, cy);
    g.ScaleTransform(scale, scale);

    float r = size * 0.5f;
    Pen pen(color, 2.0f + hoverBoost * 0.45f);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    SolidBrush fillBrush(color);

    switch (type) {
    case AnimatedIconType::VAULT_SHIELD: {
        float angle = phase * (38.0f + hoverBoost * 90.0f);
        GraphicsState rotSt = g.Save();
        g.RotateTransform(angle);
        g.DrawArc(&pen, -r * 0.85f, -r * 0.85f, r * 1.7f, r * 1.7f, 0.0f, 240.0f);
        g.Restore(rotSt);

        float coreR = r * (0.34f + 0.09f * pulse);
        g.FillEllipse(&fillBrush, -coreR, -coreR, coreR * 2.0f, coreR * 2.0f);
        break;
    }
    case AnimatedIconType::DASHBOARD_GRID: {
        float barW = size * 0.15f;
        float gap = size * 0.06f;
        float startX = -(barW * 2.0f + gap * 1.5f);
        for (int i = 0; i < 4; ++i) {
            float wave = 0.45f + 0.55f * std::sin(phase * 3.0f + i * 0.9f + hoverBoost * 1.2f);
            float bh = r * 1.4f * wave;
            float bx = startX + i * (barW + gap);
            FillRoundedRect(g, &fillBrush, bx, r * 0.65f - bh, barW, bh, 2.0f);
        }
        break;
    }
    case AnimatedIconType::WIRE_FLOW: {
        float shift = std::sin(phase * 2.6f + hoverBoost * 1.8f) * (r * 0.25f);
        g.DrawLine(&pen, -r * 0.75f + shift, -r * 0.25f, r * 0.75f + shift, -r * 0.25f);
        g.DrawLine(&pen, r * 0.35f + shift, -r * 0.60f, r * 0.75f + shift, -r * 0.25f);
        g.DrawLine(&pen, r * 0.35f + shift, r * 0.10f, r * 0.75f + shift, -r * 0.25f);

        g.DrawLine(&pen, r * 0.75f - shift, r * 0.30f, -r * 0.75f - shift, r * 0.30f);
        g.DrawLine(&pen, -r * 0.35f - shift, -r * 0.05f, -r * 0.75f - shift, r * 0.30f);
        g.DrawLine(&pen, -r * 0.35f - shift, r * 0.65f, -r * 0.75f - shift, r * 0.30f);
        break;
    }
    case AnimatedIconType::LEDGER_BOOK: {
        DrawRoundedRect(g, &pen, -r * 0.75f, -r * 0.85f, r * 1.5f, r * 1.7f, 3.0f);
        float lineY = -r * 0.45f + pulse * (r * 0.9f);
        Pen accentPen(WithAlpha(Palette::ChampagneHover, 0.95f), 2.2f);
        g.DrawLine(&accentPen, -r * 0.45f, lineY, r * 0.45f, lineY);
        g.DrawLine(&pen, -r * 0.45f, r * 0.45f, r * 0.25f, r * 0.45f);
        break;
    }
    case AnimatedIconType::PROFILE_CROWN: {
        float floatY = std::sin(phase * 2.5f) * (r * 0.11f);
        g.DrawEllipse(&pen, -r * 0.36f, -r * 0.65f + floatY, r * 0.72f, r * 0.72f);
        g.DrawArc(&pen, -r * 0.72f, r * 0.12f + floatY, r * 1.44f, r * 0.95f, 180.0f, 180.0f);
        break;
    }
    case AnimatedIconType::LOCK_EXIT: {
        float lift = -hoverBoost * (r * 0.22f);
        DrawRoundedRect(g, &pen, -r * 0.62f, -r * 0.1f, r * 1.24f, r * 0.95f, 3.0f);
        g.DrawArc(&pen, -r * 0.38f, -r * 0.75f + lift, r * 0.76f, r * 0.76f, 180.0f, 180.0f);
        g.FillEllipse(&fillBrush, -2.5f, r * 0.25f, 5.0f, 5.0f);
        break;
    }
    case AnimatedIconType::CAPITAL_PULSE: {
        float ringR = r * (0.35f + 0.58f * pulse);
        Pen ringPen(WithAlpha(color, 1.0f - 0.65f * pulse), 1.8f);
        g.DrawEllipse(&ringPen, -ringR, -ringR, ringR * 2.0f, ringR * 2.0f);
        g.FillEllipse(&fillBrush, -r * 0.28f, -r * 0.28f, r * 0.56f, r * 0.56f);
        break;
    }
    case AnimatedIconType::SPARK_GOLD: {
        float rot = phase * 45.0f + hoverBoost * 75.0f;
        GraphicsState s2 = g.Save();
        g.RotateTransform(rot);
        PointF pts[8] = {
            PointF(0.0f, -r * 0.95f), PointF(r * 0.24f, -r * 0.24f),
            PointF(r * 0.95f, 0.0f),  PointF(r * 0.24f, r * 0.24f),
            PointF(0.0f, r * 0.95f),  PointF(-r * 0.24f, r * 0.24f),
            PointF(-r * 0.95f, 0.0f), PointF(-r * 0.24f, -r * 0.24f)
        };
        g.FillPolygon(&fillBrush, pts, 8);
        g.Restore(s2);
        break;
    }
    default:
        break;
    }

    g.Restore(st);
}

void NovaBankingUI::clearControls() {
    for (auto& inp : inputs) {
        if (inp.hwndEdit) {
            DestroyWindow(inp.hwndEdit);
        }
    }
    inputs.clear();
    buttons.clear();
}

HWND NovaBankingUI::createStyledEdit(int id, int x, int y, int w, int h, bool isPassword, const std::wstring& initialText, int inputKind) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
    if (isPassword) style |= ES_PASSWORD;

    HWND hEdit = CreateWindowExW(
        0, L"EDIT", initialText.c_str(), style,
        x + 14, y + 10, w - 28, h - 18,
        hwndMain, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), hInstance, NULL
    );
    SendMessageW(hEdit, WM_SETFONT, reinterpret_cast<WPARAM>(hFontInput), TRUE);
    if (inputKind != 0) {
        WNDPROC prev = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(hEdit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(FilteredEditProc)));
        SetPropW(hEdit, L"OrigEditProc", reinterpret_cast<HANDLE>(prev));
        SetPropW(hEdit, L"EditInputKind", reinterpret_cast<HANDLE>(static_cast<INT_PTR>(inputKind)));
    }
    return hEdit;
}

void NovaBankingUI::rebuildScreenLayout() {
    clearControls();
    RECT rc;
    GetClientRect(hwndMain, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w < 800) w = 1320;
    if (h < 600) h = 840;

    screenTransition = 0.0f;

    if (currentScreen == AppScreen::LOGIN) {
        int cardW = 500;
        int cardH = 510;
        int cx = (w - cardW) / 2;
        int cy = (h - cardH) / 2 + 22;

        RECT rId = { cx + 44, cy + 150, cx + cardW - 44, cy + 196 };
        inputs.push_back({EDIT_1, L"ACCOUNT NUMBER OR EMAIL", L"", rId,
                           createStyledEdit(EDIT_1, rId.left, rId.top, rId.right - rId.left, rId.bottom - rId.top, false), false, 0, nullptr});

        RECT rPass = { cx + 44, cy + 242, cx + cardW - 44, cy + 288 };
        inputs.push_back({EDIT_2, L"SECURITY PASSCODE", L"", rPass,
                           createStyledEdit(EDIT_2, rPass.left, rPass.top, rPass.right - rPass.left, rPass.bottom - rPass.top, true), true, 0, nullptr});

        buttons.push_back({ BTN_LOGIN_SUBMIT, L"ACCESS PRIVATE VAULT", { cx + 44, cy + 318, cx + cardW - 44, cy + 368 },
                           true, false, false, false, false, 0.0f, AnimatedIconType::VAULT_SHIELD });
        buttons.push_back({ BTN_DEMO_FILL, L"Auto-Fill Demo Client (NPB-001001)", { cx + 44, cy + 384, cx + cardW - 44, cy + 424 },
                           false, false, false, false, false, 0.0f, AnimatedIconType::SPARK_GOLD });
        buttons.push_back({ BTN_GOTO_REGISTER, L"Open New Private Client Account", { cx + 44, cy + 436, cx + cardW - 44, cy + 476 },
                           false, false, false, false, false, 0.0f, AnimatedIconType::PROFILE_CROWN });
    }
    else if (currentScreen == AppScreen::REGISTER) {
        int cardW = 740;
        int cardH = 580;
        int cx = (w - cardW) / 2;
        int cy = (h - cardH) / 2 + 16;
        int colW = (cardW - 108) / 2;

        RECT rName = { cx + 44, cy + 132, cx + 44 + colW, cy + 176 };
        inputs.push_back({EDIT_1, L"FULL LEGAL NAME", L"", rName,
                           createStyledEdit(EDIT_1, rName.left, rName.top, colW, 44, false, L"", 1), false, 1, nullptr});

        RECT rEmail = { cx + 64 + colW, cy + 132, cx + cardW - 44, cy + 176 };
        inputs.push_back({EDIT_2, L"EMAIL ADDRESS", L"", rEmail,
                           createStyledEdit(EDIT_2, rEmail.left, rEmail.top, colW, 44, false), false, 0, nullptr});

        RECT rPhone = { cx + 44, cy + 218, cx + 44 + colW, cy + 262 };
        inputs.push_back({EDIT_3, L"PHONE NUMBER", L"", rPhone,
                           createStyledEdit(EDIT_3, rPhone.left, rPhone.top, colW, 44, false, L"", 2), false, 2, nullptr});

        RECT rDeposit = { cx + 64 + colW, cy + 218, cx + cardW - 44, cy + 262 };
        inputs.push_back({EDIT_4, L"INITIAL DEPOSIT (USD)", L"", rDeposit,
                           createStyledEdit(EDIT_4, rDeposit.left, rDeposit.top, colW, 44, false, L"10000.00"), false, 0, nullptr});

        RECT rPass1 = { cx + 44, cy + 304, cx + 44 + colW, cy + 348 };
        inputs.push_back({EDIT_5, L"CREATE PASSCODE (MIN 6 CHARS)", L"", rPass1,
                           createStyledEdit(EDIT_5, rPass1.left, rPass1.top, colW, 44, true), true, 0, nullptr});

        RECT rPass2 = { cx + 64 + colW, cy + 304, cx + cardW - 44, cy + 348 };
        inputs.push_back({EDIT_6, L"CONFIRM PASSCODE", L"", rPass2,
                           createStyledEdit(EDIT_6, rPass2.left, rPass2.top, colW, 44, true), true, 0, nullptr});

        buttons.push_back({ BTN_REGISTER_SUBMIT, L"ESTABLISH PRIVATE ACCOUNT", { cx + 44, cy + 386, cx + cardW - 44, cy + 438 },
                           true, false, false, false, false, 0.0f, AnimatedIconType::VAULT_SHIELD });
        buttons.push_back({ BTN_GOTO_LOGIN, L"Already a Client? Return to Sign In", { cx + 44, cy + 454, cx + cardW - 44, cy + 496 },
                           false, false, false, false, false, 0.0f, AnimatedIconType::LOCK_EXIT });
    }
    else {
        int sideW = 285;
        buttons.push_back({ NAV_DASHBOARD, L"    Portfolio Overview", { 20, 135, sideW - 20, 183 },
                           false, false, true, currentScreen == AppScreen::DASHBOARD, false, 0.0f, AnimatedIconType::DASHBOARD_GRID });
        buttons.push_back({ NAV_TRANSACTIONS, L"    Capital & Transfers", { 20, 193, sideW - 20, 241 },
                           false, false, true, currentScreen == AppScreen::TRANSACTIONS, false, 0.0f, AnimatedIconType::WIRE_FLOW });
        buttons.push_back({ NAV_LEDGER, L"    Transaction Ledger", { 20, 251, sideW - 20, 299 },
                           false, false, true, currentScreen == AppScreen::LEDGER, false, 0.0f, AnimatedIconType::LEDGER_BOOK });
        buttons.push_back({ NAV_PROFILE, L"    Client Profile & Vault", { 20, 309, sideW - 20, 357 },
                           false, false, true, currentScreen == AppScreen::PROFILE, false, 0.0f, AnimatedIconType::PROFILE_CROWN });
        buttons.push_back({ NAV_FOUNDERS, L"    Founders & Governance", { 20, 367, sideW - 20, 415 },
                           false, false, true, currentScreen == AppScreen::FOUNDERS, false, 0.0f, AnimatedIconType::SPARK_GOLD });
        buttons.push_back({ NAV_LOGOUT, L"    Lock & Sign Out", { 20, h - 82, sideW - 20, h - 32 },
                           false, true, true, false, false, 0.0f, AnimatedIconType::LOCK_EXIT });

        int contentX = sideW + 44;
        if (currentScreen == AppScreen::DASHBOARD) {
            int btnY1 = 272;
            int btnY2 = 324;
            buttons.push_back({ BTN_QUICK_DEPOSIT, L"  DEPOSIT CAPITAL", { contentX + 28, btnY1, contentX + 236, btnY1 + 42 },
                               true, false, false, false, false, 0.0f, AnimatedIconType::CAPITAL_PULSE });
            buttons.push_back({ BTN_QUICK_TRANSFER, L"  WIRE TRANSFER", { contentX + 248, btnY1, contentX + 448, btnY1 + 42 },
                               false, false, false, false, false, 0.0f, AnimatedIconType::WIRE_FLOW });
            buttons.push_back({ BTN_QUICK_WITHDRAW, L"  WITHDRAW FUNDS", { contentX + 28, btnY2, contentX + 236, btnY2 + 42 },
                               false, false, false, false, false, 0.0f, AnimatedIconType::LEDGER_BOOK });
            buttons.push_back({ BTN_QUICK_FOUNDERS, L"  FOUNDERS PAGE", { contentX + 248, btnY2, contentX + 448, btnY2 + 42 },
                               false, false, false, false, false, 0.0f, AnimatedIconType::SPARK_GOLD });
        }
        else if (currentScreen == AppScreen::TRANSACTIONS) {
            buttons.push_back({ TAB_DEPOSIT, L"  DEPOSIT FUNDS", { contentX, 122, contentX + 205, 168 },
                               activeActionTab == 0, false, false, false, false, 0.0f, AnimatedIconType::CAPITAL_PULSE });
            buttons.push_back({ TAB_WITHDRAW, L"  WITHDRAW FUNDS", { contentX + 220, 122, contentX + 435, 168 },
                               activeActionTab == 1, false, false, false, false, 0.0f, AnimatedIconType::LEDGER_BOOK });
            buttons.push_back({ TAB_TRANSFER, L"  WIRE TRANSFER", { contentX + 450, 122, contentX + 660, 168 },
                               activeActionTab == 2, false, false, false, false, 0.0f, AnimatedIconType::WIRE_FLOW });

            int formX = contentX + 34;
            int formW = 510;
            if (activeActionTab == 2) {
                RECT rTarget = { formX, 246, formX + formW, 290 };
                inputs.push_back({EDIT_1, L"RECIPIENT ACCOUNT NUMBER (E.G. NPB-001002)", L"", rTarget,
                                   createStyledEdit(EDIT_1, rTarget.left, rTarget.top, formW, 44, false), false, 0, nullptr});

                RECT rAmt = { formX, 330, formX + formW, 374 };
                inputs.push_back({EDIT_2, L"TRANSFER AMOUNT (USD)", L"", rAmt,
                                   createStyledEdit(EDIT_2, rAmt.left, rAmt.top, formW, 44, false), false, 0, nullptr});

                RECT rNote = { formX, 414, formX + formW, 458 };
                inputs.push_back({EDIT_3, L"WIRE REFERENCE / MEMO (OPTIONAL)", L"", rNote,
                                   createStyledEdit(EDIT_3, rNote.left, rNote.top, formW, 44, false), false, 0, nullptr});

                buttons.push_back({ BTN_EXECUTE_TX, L"  AUTHORIZE & EXECUTE WIRE TRANSFER", { formX, 484, formX + formW, 534 },
                                   true, false, false, false, false, 0.0f, AnimatedIconType::WIRE_FLOW });
            } else {
                RECT rAmt = { formX, 248, formX + formW, 292 };
                inputs.push_back({EDIT_1, activeActionTab == 0 ? L"DEPOSIT AMOUNT (USD)" : L"WITHDRAWAL AMOUNT (USD)", L"", rAmt,
                                   createStyledEdit(EDIT_1, rAmt.left, rAmt.top, formW, 44, false), false, 0, nullptr});

                buttons.push_back({ BTN_PRESET_1K, L"+$1,000", { formX, 304, formX + 160, 340 },
                                   false, false, false, false, false, 0.0f, AnimatedIconType::SPARK_GOLD });
                buttons.push_back({ BTN_PRESET_5K, L"+$5,000", { formX + 175, 304, formX + 335, 340 },
                                   false, false, false, false, false, 0.0f, AnimatedIconType::SPARK_GOLD });
                buttons.push_back({ BTN_PRESET_25K, L"+$25,000", { formX + 350, 304, formX + formW, 340 },
                                   false, false, false, false, false, 0.0f, AnimatedIconType::SPARK_GOLD });

                RECT rNote = { formX, 382, formX + formW, 426 };
                inputs.push_back({EDIT_2, L"TRANSACTION REFERENCE / NOTE (OPTIONAL)", L"", rNote,
                                   createStyledEdit(EDIT_2, rNote.left, rNote.top, formW, 44, false), false, 0, nullptr});

                std::wstring btnLabel = (activeActionTab == 0) ? L"  CONFIRM CAPITAL DEPOSIT" : L"  CONFIRM CASH WITHDRAWAL";
                buttons.push_back({ BTN_EXECUTE_TX, btnLabel, { formX, 448, formX + formW, 498 },
                                   true, false, false, false, false, 0.0f, AnimatedIconType::CAPITAL_PULSE });
            }
        }
        else if (currentScreen == AppScreen::PROFILE) {
            const Account* acc = bank.getCurrentAccount();
            if (acc) {
                int formX = contentX + 34;
                int formW = 470;
                RECT rName = { formX, 212, formX + formW, 256 };
                inputs.push_back({EDIT_1, L"CLIENT FULL NAME", L"", rName,
                                   createStyledEdit(EDIT_1, rName.left, rName.top, formW, 44, false, ToWide(acc->getFullName()), 1), false, 1, nullptr});

                RECT rEmail = { formX, 294, formX + formW, 338 };
                inputs.push_back({EDIT_2, L"REGISTERED EMAIL ADDRESS", L"", rEmail,
                                   createStyledEdit(EDIT_2, rEmail.left, rEmail.top, formW, 44, false, ToWide(acc->getEmail())), false, 0, nullptr});

                RECT rPhone = { formX, 376, formX + formW, 420 };
                inputs.push_back({EDIT_3, L"PRIVATE CONTACT TELEPHONE", L"", rPhone,
                                   createStyledEdit(EDIT_3, rPhone.left, rPhone.top, formW, 44, false, ToWide(acc->getPhone()), 2), false, 2, nullptr});

                buttons.push_back({ BTN_UPDATE_PROFILE, L"  SAVE PROFILE CHANGES", { formX, 446, formX + formW, 496 },
                                   true, false, false, false, false, 0.0f, AnimatedIconType::PROFILE_CROWN });
            }
        }
        else if (currentScreen == AppScreen::FOUNDERS) {
            int totalW = w - contentX - 44;
            int actionY = h - 98;
            if (actionY < 620) actionY = 620;
            buttons.push_back({ BTN_FOUNDERS_LEDGER, L"  INSPECT TRANSACTION LEDGER", { contentX + 28, actionY, contentX + 295, actionY + 44 },
                               true, false, false, false, false, 0.0f, AnimatedIconType::LEDGER_BOOK });
            buttons.push_back({ NAV_DASHBOARD, L"  RETURN TO PORTFOLIO", { contentX + 312, actionY, contentX + 550, actionY + 44 },
                               false, false, false, false, false, 0.0f, AnimatedIconType::DASHBOARD_GRID });
            if (totalW > 680) {
                buttons.push_back({ BTN_QUICK_TRANSFER, L"  INITIATE WIRE TRANSFER", { contentX + 567, actionY, contentX + 805, actionY + 44 },
                                   false, false, false, false, false, 0.0f, AnimatedIconType::WIRE_FLOW });
            }
        }
    }
    InvalidateRect(hwndMain, NULL, FALSE);
}

void NovaBankingUI::renderAmbientBackground(Graphics& g, int width, int height, float alpha) {
    SolidBrush bgBrush(WithAlpha(Palette::ObsidianBg, alpha));
    g.FillRectangle(&bgBrush, 0, 0, width, height);

    if (gGlowSprite) {
        float auraX = static_cast<float>(width) * 0.78f + std::sin(animClock * 0.45f) * 32.0f;
        float auraY = static_cast<float>(height) * 0.18f + std::cos(animClock * 0.38f) * 22.0f;
        g.DrawImage(gGlowSprite, auraX - 240.0f, auraY - 240.0f, 480.0f, 480.0f);
    }
}

void NovaBankingUI::render(HDC hdc, int width, int height) {
    if (width <= 0 || height <= 0) return;

    Bitmap backBuffer(width, height, PixelFormat32bppPARGB);
    Graphics g(&backBuffer);
    g.SetCompositingMode(CompositingModeSourceOver);
    g.SetCompositingQuality(CompositingQualityHighSpeed);
    g.SetInterpolationMode(InterpolationModeBilinear);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    float t = Clamp01(screenTransition);
    // Smooth quintic ease-out for silky transition arrival without harsh snapping
    float eased = 1.0f - std::pow(1.0f - t, 4.0f);
    float slideOffset = (1.0f - eased) * 14.0f;

    renderAmbientBackground(g, width, height, 1.0f);

    if (currentScreen == AppScreen::LOGIN || currentScreen == AppScreen::REGISTER) {
        renderAuthScreen(g, width, height, 0.25f + 0.75f * eased, slideOffset);
    } else {
        renderSidebar(g, height, 1.0f);
        renderHeader(g, width, 0.25f + 0.75f * eased, slideOffset);
        if (currentScreen == AppScreen::DASHBOARD) renderDashboardView(g, width, height, 0.25f + 0.75f * eased, slideOffset);
        else if (currentScreen == AppScreen::TRANSACTIONS) renderTransactionsView(g, width, height, 0.25f + 0.75f * eased, slideOffset);
        else if (currentScreen == AppScreen::LEDGER) renderLedgerView(g, width, height, 0.25f + 0.75f * eased, slideOffset);
        else if (currentScreen == AppScreen::PROFILE) renderProfileView(g, width, height, 0.25f + 0.75f * eased, slideOffset);
        else if (currentScreen == AppScreen::FOUNDERS) renderFoundersView(g, width, height, 0.25f + 0.75f * eased, slideOffset);
    }

    renderInputFrames(g, 0.25f + 0.75f * eased, slideOffset);
    renderButtons(g, 0.25f + 0.75f * eased, slideOffset);
    renderToastBanner(g, width);

    Graphics screenGraphics(hdc);
    screenGraphics.SetCompositingMode(CompositingModeSourceCopy);
    screenGraphics.DrawImage(&backBuffer, 0, 0);
}

void NovaBankingUI::renderAuthScreen(Graphics& g, int width, int height, float alpha, float slideOffset) {
    FontFamily serifFamily(L"Georgia");
    FontFamily sansFamily(L"Segoe UI");
    Font brandFont(&serifFamily, 32, FontStyleBold, UnitPixel);
    Font subBrandFont(&sansFamily, 14, FontStyleBold, UnitPixel);
    Font titleFont(&serifFamily, 26, FontStyleRegular, UnitPixel);
    Font hintFont(&sansFamily, 15, FontStyleRegular, UnitPixel);

    SolidBrush goldBrush(WithAlpha(Palette::ChampagneGold, alpha));
    SolidBrush ivoryBrush(WithAlpha(Palette::IvoryText, alpha));
    SolidBrush mutedBrush(WithAlpha(Palette::MutedText, alpha));
    SolidBrush cardBrush(WithAlpha(Palette::CardBg, alpha));
    Pen subtlePen(WithAlpha(Palette::BorderSubtle, alpha), 1.2f);

    StringFormat centerFmt;
    centerFmt.SetAlignment(StringAlignmentCenter);

    bool isLogin = (currentScreen == AppScreen::LOGIN);
    int cardW = isLogin ? 500 : 740;
    int cardH = isLogin ? 510 : 580;
    int cx = (width - cardW) / 2;
    int cy = static_cast<int>((height - cardH) / 2 + (isLogin ? 22 : 16) + slideOffset);

    drawAnimatedIcon(g, AnimatedIconType::SPARK_GOLD, static_cast<float>(width) * 0.5f,
                     static_cast<float>(cy - 102), 24.0f, WithAlpha(Palette::ChampagneGold, alpha), 0.3f, animClock);

    g.DrawString(L"N O V A", -1, &brandFont, RectF(0, static_cast<float>(cy - 82), static_cast<float>(width), 38), &centerFmt, &goldBrush);
    g.DrawString(L"P R I V A T E   B A N K I N G", -1, &subBrandFont, RectF(0, static_cast<float>(cy - 44), static_cast<float>(width), 24), &centerFmt, &mutedBrush);

    FillRoundedRect(g, &cardBrush, static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(cardW), static_cast<float>(cardH), 16.0f);
    DrawRoundedRect(g, &subtlePen, static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(cardW), static_cast<float>(cardH), 16.0f);

    float barW = 100.0f + 12.0f * std::sin(animClock * 1.8f);
    FillRoundedRect(g, &goldBrush, static_cast<float>(cx + cardW / 2) - barW * 0.5f, static_cast<float>(cy), barW, 3.5f, 1.8f);

    std::wstring heading = isLogin ? L"Client Vault Sign In" : L"Private Client Onboarding";
    std::wstring sub = isLogin ? L"Enter your credentials to access your private treasury."
                               : L"Establish an encrypted wealth account with instant account issuance.";

    g.DrawString(heading.c_str(), -1, &titleFont, RectF(static_cast<float>(cx), static_cast<float>(cy + 28), static_cast<float>(cardW), 34), &centerFmt, &ivoryBrush);
    g.DrawString(sub.c_str(), -1, &hintFont, RectF(static_cast<float>(cx + 24), static_cast<float>(cy + 66), static_cast<float>(cardW - 48), 26), &centerFmt, &mutedBrush);
}

void NovaBankingUI::renderSidebar(Graphics& g, int height, float alpha) {
    int sideW = 285;
    SolidBrush sideBrush(WithAlpha(Palette::SidebarBg, alpha));
    Pen borderPen(WithAlpha(Palette::BorderSubtle, alpha), 1.2f);
    g.FillRectangle(&sideBrush, 0, 0, sideW, height);
    g.DrawLine(&borderPen, sideW, 0, sideW, height);

    FontFamily serifFamily(L"Georgia");
    FontFamily sansFamily(L"Segoe UI");
    Font logoFont(&serifFamily, 26, FontStyleBold, UnitPixel);
    Font subFont(&sansFamily, 12, FontStyleBold, UnitPixel);
    Font footFont(&sansFamily, 12, FontStyleRegular, UnitPixel);

    SolidBrush goldBrush(WithAlpha(Palette::ChampagneGold, alpha));
    SolidBrush mutedBrush(WithAlpha(Palette::MutedText, alpha));

    drawAnimatedIcon(g, AnimatedIconType::VAULT_SHIELD, sideW - 38.0f, 48.0f, 22.0f,
                     WithAlpha(Palette::ChampagneGold, alpha), 0.35f, animClock);

    g.DrawString(L"N O V A", -1, &logoFont, PointF(26.0f, 28.0f), &goldBrush);
    g.DrawString(L"P R I V A T E   B A N K I N G", -1, &subFont, PointF(28.0f, 62.0f), &mutedBrush);
    g.DrawLine(&borderPen, 24, 102, sideW - 24, 102);

    if (height > 540) {
        g.DrawString(L"AWAIS AHMAD (01-135262-058)\nHUSSAIN SAJJAD (01-0135262-081)", -1, &footFont,
                     PointF(26.0f, static_cast<float>(height - 132)), &mutedBrush);
    }
}

void NovaBankingUI::renderHeader(Graphics& g, int width, float alpha, float slideOffset) {
    int sideW = 285;
    const Account* acc = bank.getCurrentAccount();
    if (!acc) return;

    FontFamily serifFamily(L"Georgia");
    FontFamily sansFamily(L"Segoe UI");
    Font pageTitleFont(&serifFamily, 28, FontStyleRegular, UnitPixel);
    Font badgeFont(&sansFamily, 14, FontStyleBold, UnitPixel);
    Font subFont(&sansFamily, 14, FontStyleRegular, UnitPixel);

    SolidBrush ivoryBrush(WithAlpha(Palette::IvoryText, alpha));
    SolidBrush goldBrush(WithAlpha(Palette::ChampagneGold, alpha));
    SolidBrush mutedBrush(WithAlpha(Palette::MutedText, alpha));
    SolidBrush badgeBg(WithAlpha(Palette::CardElevated, alpha));
    Pen goldPen(WithAlpha(Palette::BorderGold, alpha), 1.2f);

    std::wstring title = L"Portfolio Overview";
    if (currentScreen == AppScreen::TRANSACTIONS) title = L"Capital & Wire Transfers";
    else if (currentScreen == AppScreen::LEDGER) title = L"Transaction Ledger";
    else if (currentScreen == AppScreen::PROFILE) title = L"Client Profile & Credentials";
    else if (currentScreen == AppScreen::FOUNDERS) title = L"Founders & Institutional Governance";

    g.DrawString(title.c_str(), -1, &pageTitleFont,
                 PointF(static_cast<float>(sideW + 44), 30.0f + slideOffset * 0.4f), &ivoryBrush);

    int pillW = 370;
    int pillX = width - pillW - 44;
    float pillY = 24.0f + slideOffset * 0.4f;
    FillRoundedRect(g, &badgeBg, static_cast<float>(pillX), pillY, static_cast<float>(pillW), 54.0f, 12.0f);
    DrawRoundedRect(g, &goldPen, static_cast<float>(pillX), pillY, static_cast<float>(pillW), 54.0f, 12.0f);

    drawAnimatedIcon(g, AnimatedIconType::CAPITAL_PULSE, static_cast<float>(pillX + pillW - 28), pillY + 27.0f,
                     18.0f, WithAlpha(Palette::EmeraldSuccess, alpha), 0.2f, animClock);

    std::wstring accTag = ToWide(acc->getAccountNumber()) + L"  |  " + ToWide(acc->getAccountTier());
    g.DrawString(accTag.c_str(), -1, &badgeFont, PointF(static_cast<float>(pillX + 18), pillY + 8.0f), &goldBrush);
    g.DrawString(ToWide(acc->getFullName()).c_str(), -1, &subFont, PointF(static_cast<float>(pillX + 18), pillY + 28.0f), &mutedBrush);
}

void NovaBankingUI::renderDashboardView(Graphics& g, int width, int height, float alpha, float slideOffset) {
    const Account* acc = bank.getCurrentAccount();
    if (!acc) return;

    int x = 329;
    int totalW = width - x - 44;
    float yShift = slideOffset;

    FontFamily serifFamily(L"Georgia");
    FontFamily sansFamily(L"Segoe UI");
    Font labelFont(&sansFamily, 13, FontStyleBold, UnitPixel);
    Font balanceFont(&serifFamily, 42, FontStyleBold, UnitPixel);
    Font cardValFont(&sansFamily, 20, FontStyleBold, UnitPixel);
    Font subFont(&sansFamily, 14, FontStyleRegular, UnitPixel);

    SolidBrush cardBrush(WithAlpha(Palette::CardBg, alpha));
    SolidBrush cardElevBrush(WithAlpha(Palette::CardElevated, alpha));
    SolidBrush goldBrush(WithAlpha(Palette::ChampagneGold, alpha));
    SolidBrush ivoryBrush(WithAlpha(Palette::IvoryText, alpha));
    SolidBrush mutedBrush(WithAlpha(Palette::MutedText, alpha));
    SolidBrush greenBrush(WithAlpha(Palette::EmeraldSuccess, alpha));
    SolidBrush redBrush(WithAlpha(Palette::CrimsonAlert, alpha));
    Pen goldPen(WithAlpha(Palette::BorderGold, alpha), 1.4f);
    Pen subtlePen(WithAlpha(Palette::BorderSubtle, alpha), 1.2f);

    auto txs = bank.getCurrentUserTransactions();
    double totalIn = 0.0;
    double totalOut = 0.0;
    for (const auto& t : txs) {
        if (t.getType() == "DEPOSIT" || t.getType() == "TRANSFER_IN") totalIn += t.getAmount();
        else totalOut += t.getAmount();
    }

    int heroW = static_cast<int>(totalW * 0.44);
    float heroY = 108.0f + yShift;
    float topRowH = 278.0f;
    FillRoundedRect(g, &cardBrush, static_cast<float>(x), heroY, static_cast<float>(heroW), topRowH, 16.0f);
    DrawRoundedRect(g, &goldPen, static_cast<float>(x), heroY, static_cast<float>(heroW), topRowH, 16.0f);

    drawAnimatedIcon(g, AnimatedIconType::CAPITAL_PULSE, static_cast<float>(x + heroW - 34), heroY + 32.0f,
                     22.0f, WithAlpha(Palette::ChampagneGold, alpha), 0.35f, animClock);

    g.DrawString(L"TOTAL AVAILABLE LIQUID BALANCE (USD)", -1, &labelFont,
                 PointF(static_cast<float>(x + 28), heroY + 22.0f), &goldBrush);
    std::wstring balStr = ToWide(BankingSystem::formatCurrency(static_cast<double>(displayedBalance)));
    g.DrawString(balStr.c_str(), -1, &balanceFont,
                 PointF(static_cast<float>(x + 26), heroY + 50.0f), &ivoryBrush);

    g.DrawString(L"Status: Active & Verified  •  Clearing: NOVAUS33XXX", -1, &subFont,
                 PointF(static_cast<float>(x + 28), heroY + 108.0f), &mutedBrush);
    g.DrawString(L"Instant Treasury Actions:", -1, &labelFont,
                 PointF(static_cast<float>(x + 28), heroY + 136.0f), &goldBrush);

    int midX = x + heroW + 18;
    int midW = static_cast<int>(totalW * 0.28);
    FillRoundedRect(g, &cardBrush, static_cast<float>(midX), heroY, static_cast<float>(midW), topRowH, 16.0f);
    DrawRoundedRect(g, &subtlePen, static_cast<float>(midX), heroY, static_cast<float>(midW), topRowH, 16.0f);

    drawAnimatedIcon(g, AnimatedIconType::VAULT_SHIELD, static_cast<float>(midX + midW - 30), heroY + 32.0f,
                     20.0f, WithAlpha(Palette::ChampagneGold, alpha), 0.25f, animClock);

    g.DrawString(L"ACCOUNT CREDENTIALS", -1, &labelFont,
                 PointF(static_cast<float>(midX + 22), heroY + 22.0f), &goldBrush);
    g.DrawString(L"Account Number", -1, &subFont,
                 PointF(static_cast<float>(midX + 22), heroY + 56.0f), &mutedBrush);
    g.DrawString(ToWide(acc->getAccountNumber()).c_str(), -1, &cardValFont,
                 PointF(static_cast<float>(midX + 22), heroY + 78.0f), &ivoryBrush);

    g.DrawString(L"Membership Tier", -1, &subFont,
                 PointF(static_cast<float>(midX + 22), heroY + 122.0f), &mutedBrush);
    g.DrawString(ToWide(acc->getAccountTier()).c_str(), -1, &cardValFont,
                 PointF(static_cast<float>(midX + 22), heroY + 144.0f), &goldBrush);

    g.DrawString(L"Member Since", -1, &subFont,
                 PointF(static_cast<float>(midX + 22), heroY + 188.0f), &mutedBrush);
    g.DrawString(ToWide(acc->getCreatedDate()).c_str(), -1, &cardValFont,
                 PointF(static_cast<float>(midX + 22), heroY + 210.0f), &ivoryBrush);

    int rightX = midX + midW + 18;
    int rightW = totalW - heroW - midW - 36;
    if (rightW > 180) {
        FillRoundedRect(g, &cardBrush, static_cast<float>(rightX), heroY, static_cast<float>(rightW), topRowH, 16.0f);
        DrawRoundedRect(g, &subtlePen, static_cast<float>(rightX), heroY, static_cast<float>(rightW), topRowH, 16.0f);

        drawAnimatedIcon(g, AnimatedIconType::DASHBOARD_GRID, static_cast<float>(rightX + rightW - 30), heroY + 32.0f,
                         20.0f, WithAlpha(Palette::ChampagneGold, alpha), 0.25f, animClock);

        g.DrawString(L"CASHFLOW TELEMETRY", -1, &labelFont,
                     PointF(static_cast<float>(rightX + 22), heroY + 22.0f), &goldBrush);
        g.DrawString(L"Total Inflows", -1, &subFont,
                     PointF(static_cast<float>(rightX + 22), heroY + 56.0f), &mutedBrush);
        g.DrawString((L"+ " + ToWide(BankingSystem::formatCurrency(totalIn))).c_str(), -1, &cardValFont,
                     PointF(static_cast<float>(rightX + 22), heroY + 78.0f), &greenBrush);

        g.DrawString(L"Total Outflows", -1, &subFont,
                     PointF(static_cast<float>(rightX + 22), heroY + 122.0f), &mutedBrush);
        g.DrawString((L"- " + ToWide(BankingSystem::formatCurrency(totalOut))).c_str(), -1, &cardValFont,
                     PointF(static_cast<float>(rightX + 22), heroY + 144.0f), &redBrush);

        g.DrawString(L"Recorded Entries", -1, &subFont,
                     PointF(static_cast<float>(rightX + 22), heroY + 188.0f), &mutedBrush);
        g.DrawString((std::to_wstring(txs.size()) + L" Verified Records").c_str(), -1, &cardValFont,
                     PointF(static_cast<float>(rightX + 22), heroY + 210.0f), &ivoryBrush);
    }

    float tableY = heroY + topRowH + 20.0f;
    float tableH = static_cast<float>(height) - tableY - 34.0f;
    if (tableH < 140.0f) tableH = 140.0f;

    FillRoundedRect(g, &cardBrush, static_cast<float>(x), tableY, static_cast<float>(totalW), tableH, 16.0f);
    DrawRoundedRect(g, &subtlePen, static_cast<float>(x), tableY, static_cast<float>(totalW), tableH, 16.0f);

    drawAnimatedIcon(g, AnimatedIconType::LEDGER_BOOK, static_cast<float>(x + 34), tableY + 30.0f,
                     18.0f, WithAlpha(Palette::ChampagneGold, alpha), 0.2f, animClock);
    g.DrawString(L"RECENT TREASURY ACTIVITY", -1, &labelFont,
                 PointF(static_cast<float>(x + 56), tableY + 22.0f), &goldBrush);

    float rowY = tableY + 58.0f;
    if (txs.empty()) {
        g.DrawString(L"No transactions recorded yet.", -1, &subFont,
                     PointF(static_cast<float>(x + 32), rowY + 10.0f), &mutedBrush);
    } else {
        int maxRows = static_cast<int>((tableH - 72.0f) / 52.0f);
        if (maxRows < 1) maxRows = 1;
        int count = (std::min)(static_cast<int>(txs.size()), maxRows);
        for (int i = 0; i < count; ++i) {
            const auto& tx = txs[i];
            if (i % 2 == 0) {
                g.FillRectangle(&cardElevBrush, static_cast<float>(x + 16), rowY, static_cast<float>(totalW - 32), 44.0f);
            }
            bool isCredit = (tx.getType() == "DEPOSIT" || tx.getType() == "TRANSFER_IN");
            std::wstring sign = isCredit ? L"+ " : L"- ";
            std::wstring amtText = sign + ToWide(BankingSystem::formatCurrency(tx.getAmount()));

            g.DrawString(ToWide(tx.getTransactionId()).c_str(), -1, &subFont,
                         PointF(static_cast<float>(x + 28), rowY + 12.0f), &mutedBrush);
            g.DrawString(ToWide(tx.getType()).c_str(), -1, &labelFont,
                         PointF(static_cast<float>(x + 155), rowY + 14.0f), &goldBrush);
            g.DrawString(ToWide(tx.getNote()).c_str(), -1, &subFont,
                         PointF(static_cast<float>(x + 310), rowY + 12.0f), &ivoryBrush);
            g.DrawString(ToWide(tx.getTimestamp()).c_str(), -1, &subFont,
                         PointF(static_cast<float>(x + totalW - 340), rowY + 12.0f), &mutedBrush);
            g.DrawString(amtText.c_str(), -1, &cardValFont,
                         PointF(static_cast<float>(x + totalW - 175), rowY + 10.0f), isCredit ? &greenBrush : &redBrush);
            rowY += 52.0f;
        }
    }
}

void NovaBankingUI::renderTransactionsView(Graphics& g, int width, int height, float alpha, float slideOffset) {
    const Account* acc = bank.getCurrentAccount();
    if (!acc) return;

    int x = 329;
    int totalW = width - x - 44;
    float cardY = 186.0f + slideOffset;
    float cardH = (std::min)(435.0f, static_cast<float>(height) - cardY - 34.0f);

    FontFamily serifFamily(L"Georgia");
    FontFamily sansFamily(L"Segoe UI");
    Font labelFont(&sansFamily, 13, FontStyleBold, UnitPixel);
    Font balFont(&serifFamily, 32, FontStyleBold, UnitPixel);
    Font subFont(&sansFamily, 15, FontStyleRegular, UnitPixel);
    Font boldSubFont(&sansFamily, 15, FontStyleBold, UnitPixel);

    SolidBrush cardBrush(WithAlpha(Palette::CardBg, alpha));
    SolidBrush goldBrush(WithAlpha(Palette::ChampagneGold, alpha));
    SolidBrush ivoryBrush(WithAlpha(Palette::IvoryText, alpha));
    SolidBrush mutedBrush(WithAlpha(Palette::MutedText, alpha));
    Pen subtlePen(WithAlpha(Palette::BorderSubtle, alpha), 1.2f);
    Pen goldPen(WithAlpha(Palette::BorderGold, alpha), 1.2f);

    int formCardW = 580;
    FillRoundedRect(g, &cardBrush, static_cast<float>(x), cardY, static_cast<float>(formCardW), cardH, 16.0f);
    DrawRoundedRect(g, &subtlePen, static_cast<float>(x), cardY, static_cast<float>(formCardW), cardH, 16.0f);

    int infoX = x + formCardW + 24;
    int infoW = totalW - formCardW - 24;
    if (infoW > 220) {
        FillRoundedRect(g, &cardBrush, static_cast<float>(infoX), cardY, static_cast<float>(infoW), cardH, 16.0f);
        DrawRoundedRect(g, &goldPen, static_cast<float>(infoX), cardY, static_cast<float>(infoW), cardH, 16.0f);

        drawAnimatedIcon(g, AnimatedIconType::WIRE_FLOW, static_cast<float>(infoX + infoW - 38), cardY + 34.0f,
                         22.0f, WithAlpha(Palette::ChampagneGold, alpha), 0.35f, animClock);

        g.DrawString(L"AVAILABLE LIQUIDITY", -1, &labelFont, PointF(static_cast<float>(infoX + 26), cardY + 26.0f), &goldBrush);
        g.DrawString(ToWide(BankingSystem::formatCurrency(acc->getBalance())).c_str(), -1, &balFont,
                     PointF(static_cast<float>(infoX + 26), cardY + 58.0f), &ivoryBrush);

        g.DrawString(L"WIRE DIRECTORY TIP", -1, &labelFont, PointF(static_cast<float>(infoX + 26), cardY + 128.0f), &goldBrush);
        g.DrawString(L"Test instant transfers using:", -1, &subFont, PointF(static_cast<float>(infoX + 26), cardY + 156.0f), &mutedBrush);
        g.DrawString(L"• NPB-001001 (A. Sterling)", -1, &boldSubFont, PointF(static_cast<float>(infoX + 26), cardY + 184.0f), &ivoryBrush);
        g.DrawString(L"• NPB-001002 (V. Vance)", -1, &boldSubFont, PointF(static_cast<float>(infoX + 26), cardY + 210.0f), &ivoryBrush);
        g.DrawString(L"Or any newly registered account.", -1, &subFont, PointF(static_cast<float>(infoX + 26), cardY + 242.0f), &mutedBrush);

        g.DrawString(L"SETTLEMENT & GOVERNANCE", -1, &labelFont, PointF(static_cast<float>(infoX + 26), cardY + 286.0f), &goldBrush);
        g.DrawString(L"All entries persist to Data/accounts.dat\nand Data/transactions.dat in real time.", -1, &subFont,
                     PointF(static_cast<float>(infoX + 26), cardY + 314.0f), &mutedBrush);
    }
}

void NovaBankingUI::renderLedgerView(Graphics& g, int width, int height, float alpha, float slideOffset) {
    int x = 329;
    int totalW = width - x - 44;
    float summaryY = 108.0f + slideOffset;
    float summaryH = 62.0f;
    float tableY = summaryY + summaryH + 14.0f;
    float tableH = static_cast<float>(height) - tableY - 34.0f;
    if (tableH < 160.0f) tableH = 160.0f;

    FontFamily sansFamily(L"Segoe UI");
    Font headerFont(&sansFamily, 13, FontStyleBold, UnitPixel);
    Font rowFont(&sansFamily, 15, FontStyleRegular, UnitPixel);
    Font amtFont(&sansFamily, 16, FontStyleBold, UnitPixel);
    Font sumFont(&sansFamily, 15, FontStyleBold, UnitPixel);

    SolidBrush cardBrush(WithAlpha(Palette::CardBg, alpha));
    SolidBrush headerBg(WithAlpha(Palette::CardElevated, alpha));
    SolidBrush goldBrush(WithAlpha(Palette::ChampagneGold, alpha));
    SolidBrush ivoryBrush(WithAlpha(Palette::IvoryText, alpha));
    SolidBrush mutedBrush(WithAlpha(Palette::MutedText, alpha));
    SolidBrush greenBrush(WithAlpha(Palette::EmeraldSuccess, alpha));
    SolidBrush redBrush(WithAlpha(Palette::CrimsonAlert, alpha));
    Pen subtlePen(WithAlpha(Palette::BorderSubtle, alpha), 1.2f);

    auto txs = bank.getCurrentUserTransactions();
    double credits = 0.0, debits = 0.0;
    for (const auto& t : txs) {
        if (t.getType() == "DEPOSIT" || t.getType() == "TRANSFER_IN") credits += t.getAmount();
        else debits += t.getAmount();
    }

    FillRoundedRect(g, &cardBrush, static_cast<float>(x), summaryY, static_cast<float>(totalW), summaryH, 12.0f);
    DrawRoundedRect(g, &subtlePen, static_cast<float>(x), summaryY, static_cast<float>(totalW), summaryH, 12.0f);

    g.DrawString((L"CREDITS: + " + ToWide(BankingSystem::formatCurrency(credits))).c_str(), -1, &sumFont,
                 PointF(static_cast<float>(x + 24), summaryY + 20.0f), &greenBrush);
    g.DrawString((L"DEBITS: - " + ToWide(BankingSystem::formatCurrency(debits))).c_str(), -1, &sumFont,
                 PointF(static_cast<float>(x + 275), summaryY + 20.0f), &redBrush);
    g.DrawString((L"ENTRIES: " + std::to_wstring(txs.size())).c_str(), -1, &sumFont,
                 PointF(static_cast<float>(x + 520), summaryY + 20.0f), &goldBrush);
    g.DrawString(L"Scroll: Mouse Wheel", -1, &rowFont,
                 PointF(static_cast<float>(x + totalW - 185), summaryY + 20.0f), &mutedBrush);

    FillRoundedRect(g, &cardBrush, static_cast<float>(x), tableY, static_cast<float>(totalW), tableH, 16.0f);
    DrawRoundedRect(g, &subtlePen, static_cast<float>(x), tableY, static_cast<float>(totalW), tableH, 16.0f);

    g.FillRectangle(&headerBg, static_cast<float>(x + 1), tableY + 1.0f, static_cast<float>(totalW - 2), 50.0f);
    g.DrawString(L"TXN ID", -1, &headerFont, PointF(static_cast<float>(x + 24), tableY + 17.0f), &goldBrush);
    g.DrawString(L"TYPE", -1, &headerFont, PointF(static_cast<float>(x + 150), tableY + 17.0f), &goldBrush);
    g.DrawString(L"COUNTERPARTY / DETAILS", -1, &headerFont, PointF(static_cast<float>(x + 295), tableY + 17.0f), &goldBrush);
    g.DrawString(L"DATE & TIME", -1, &headerFont, PointF(static_cast<float>(x + totalW - 420), tableY + 17.0f), &goldBrush);
    g.DrawString(L"AMOUNT", -1, &headerFont, PointF(static_cast<float>(x + totalW - 265), tableY + 17.0f), &goldBrush);
    g.DrawString(L"BALANCE", -1, &headerFont, PointF(static_cast<float>(x + totalW - 130), tableY + 17.0f), &goldBrush);

    int maxVisible = static_cast<int>((tableH - 64.0f) / 52.0f);
    if (maxVisible < 1) maxVisible = 1;
    if (ledgerScrollOffset > static_cast<int>(txs.size()) - maxVisible) {
        ledgerScrollOffset = (std::max)(0, static_cast<int>(txs.size()) - maxVisible);
    }

    float rowY = tableY + 60.0f;
    for (int i = ledgerScrollOffset; i < static_cast<int>(txs.size()) && (i - ledgerScrollOffset) < maxVisible; ++i) {
        const auto& tx = txs[i];
        g.DrawLine(&subtlePen, static_cast<float>(x + 16), rowY + 46.0f, static_cast<float>(x + totalW - 16), rowY + 46.0f);

        bool isCredit = (tx.getType() == "DEPOSIT" || tx.getType() == "TRANSFER_IN");
        std::wstring amtStr = (isCredit ? L"+ " : L"- ") + ToWide(BankingSystem::formatCurrency(tx.getAmount()));

        g.DrawString(ToWide(tx.getTransactionId()).c_str(), -1, &rowFont, PointF(static_cast<float>(x + 24), rowY + 13.0f), &mutedBrush);
        g.DrawString(ToWide(tx.getType()).c_str(), -1, &headerFont, PointF(static_cast<float>(x + 150), rowY + 15.0f), &goldBrush);

        std::wstring detail = ToWide(tx.getCounterparty() + " — " + tx.getNote());
        if (detail.length() > 34) detail = detail.substr(0, 31) + L"...";
        g.DrawString(detail.c_str(), -1, &rowFont, PointF(static_cast<float>(x + 295), rowY + 13.0f), &ivoryBrush);

        g.DrawString(ToWide(tx.getTimestamp()).c_str(), -1, &rowFont, PointF(static_cast<float>(x + totalW - 420), rowY + 13.0f), &mutedBrush);
        g.DrawString(amtStr.c_str(), -1, &amtFont, PointF(static_cast<float>(x + totalW - 265), rowY + 12.0f), isCredit ? &greenBrush : &redBrush);
        g.DrawString(ToWide(BankingSystem::formatCurrency(tx.getBalanceAfter())).c_str(), -1, &rowFont,
                     PointF(static_cast<float>(x + totalW - 130), rowY + 13.0f), &ivoryBrush);

        rowY += 52.0f;
    }
}

void NovaBankingUI::renderProfileView(Graphics& g, int width, int height, float alpha, float slideOffset) {
    const Account* acc = bank.getCurrentAccount();
    if (!acc) return;

    int x = 329;
    int totalW = width - x - 44;
    float cardY = 114.0f + slideOffset;
    float cardH = (std::min)(490.0f, static_cast<float>(height) - cardY - 34.0f);

    FontFamily serifFamily(L"Georgia");
    FontFamily sansFamily(L"Segoe UI");
    Font titleFont(&serifFamily, 22, FontStyleRegular, UnitPixel);
    Font labelFont(&sansFamily, 13, FontStyleBold, UnitPixel);
    Font valFont(&sansFamily, 18, FontStyleBold, UnitPixel);
    Font noteFont(&sansFamily, 14, FontStyleRegular, UnitPixel);

    SolidBrush cardBrush(WithAlpha(Palette::CardBg, alpha));
    SolidBrush goldBrush(WithAlpha(Palette::ChampagneGold, alpha));
    SolidBrush ivoryBrush(WithAlpha(Palette::IvoryText, alpha));
    SolidBrush mutedBrush(WithAlpha(Palette::MutedText, alpha));
    SolidBrush greenBrush(WithAlpha(Palette::EmeraldSuccess, alpha));
    Pen subtlePen(WithAlpha(Palette::BorderSubtle, alpha), 1.2f);
    Pen goldPen(WithAlpha(Palette::BorderGold, alpha), 1.2f);

    int leftW = 540;
    FillRoundedRect(g, &cardBrush, static_cast<float>(x), cardY, static_cast<float>(leftW), cardH, 16.0f);
    DrawRoundedRect(g, &subtlePen, static_cast<float>(x), cardY, static_cast<float>(leftW), cardH, 16.0f);
    g.DrawString(L"Personal & Contact Information", -1, &titleFont, PointF(static_cast<float>(x + 34), cardY + 24.0f), &ivoryBrush);

    int rightX = x + leftW + 24;
    int rightW = totalW - leftW - 24;
    if (rightW > 220) {
        FillRoundedRect(g, &cardBrush, static_cast<float>(rightX), cardY, static_cast<float>(rightW), cardH, 16.0f);
        DrawRoundedRect(g, &goldPen, static_cast<float>(rightX), cardY, static_cast<float>(rightW), cardH, 16.0f);

        drawAnimatedIcon(g, AnimatedIconType::PROFILE_CROWN, static_cast<float>(rightX + rightW - 38), cardY + 38.0f,
                         22.0f, WithAlpha(Palette::ChampagneGold, alpha), 0.35f, animClock);

        g.DrawString(L"Official Account Certificate", -1, &titleFont, PointF(static_cast<float>(rightX + 30), cardY + 24.0f), &goldBrush);

        g.DrawString(L"UNIQUE ACCOUNT NUMBER", -1, &labelFont, PointF(static_cast<float>(rightX + 30), cardY + 86.0f), &mutedBrush);
        g.DrawString(ToWide(acc->getAccountNumber()).c_str(), -1, &valFont, PointF(static_cast<float>(rightX + 30), cardY + 108.0f), &ivoryBrush);

        g.DrawString(L"MEMBERSHIP TIER", -1, &labelFont, PointF(static_cast<float>(rightX + 30), cardY + 156.0f), &mutedBrush);
        g.DrawString(ToWide(acc->getAccountTier()).c_str(), -1, &valFont, PointF(static_cast<float>(rightX + 30), cardY + 178.0f), &goldBrush);

        g.DrawString(L"ACCOUNT OPENED", -1, &labelFont, PointF(static_cast<float>(rightX + 30), cardY + 226.0f), &mutedBrush);
        g.DrawString(ToWide(acc->getCreatedDate()).c_str(), -1, &valFont, PointF(static_cast<float>(rightX + 30), cardY + 248.0f), &ivoryBrush);

        g.DrawString(L"SECURITY & VAULT STATUS", -1, &labelFont, PointF(static_cast<float>(rightX + 30), cardY + 296.0f), &mutedBrush);
        g.DrawString(L"Salted Hash Vault  •  Verified", -1, &valFont, PointF(static_cast<float>(rightX + 30), cardY + 318.0f), &greenBrush);

        g.DrawString(L"1st semester BS-IT student at Bahria University.\nAccount and ledger records are saved locally.",
                     -1, &noteFont, PointF(static_cast<float>(rightX + 30), cardY + 368.0f), &mutedBrush);
    }
}

void NovaBankingUI::renderFoundersView(Graphics& g, int width, int height, float alpha, float slideOffset) {
    int x = 329;
    int totalW = width - x - 44;
    float yShift = slideOffset;

    FontFamily serifFamily(L"Georgia");
    FontFamily sansFamily(L"Segoe UI");
    Font roleFont(&sansFamily, 13, FontStyleBold, UnitPixel);
    Font nameFont(&serifFamily, 23, FontStyleBold, UnitPixel);
    Font secTitleFont(&serifFamily, 20, FontStyleRegular, UnitPixel);
    Font bodyFont(&sansFamily, 15, FontStyleRegular, UnitPixel);

    SolidBrush cardBrush(WithAlpha(Palette::CardBg, alpha));
    SolidBrush goldBrush(WithAlpha(Palette::ChampagneGold, alpha));
    SolidBrush ivoryBrush(WithAlpha(Palette::IvoryText, alpha));
    SolidBrush mutedBrush(WithAlpha(Palette::MutedText, alpha));
    Pen goldPen(WithAlpha(Palette::BorderGold, alpha), 1.3f);
    Pen subtlePen(WithAlpha(Palette::BorderSubtle, alpha), 1.2f);

    float topY = 112.0f + yShift;
    float cardH = 225.0f;
    int gap = 22;
    int colW = (totalW - gap) / 2;

    FillRoundedRect(g, &cardBrush, static_cast<float>(x), topY, static_cast<float>(colW), cardH, 16.0f);
    DrawRoundedRect(g, &goldPen, static_cast<float>(x), topY, static_cast<float>(colW), cardH, 16.0f);
    drawAnimatedIcon(g, AnimatedIconType::PROFILE_CROWN, static_cast<float>(x + colW - 36), topY + 36.0f,
                     22.0f, WithAlpha(Palette::ChampagneGold, alpha), 0.35f, animClock);

    g.DrawString(L"FOUNDER & LEAD ARCHITECT", -1, &roleFont, PointF(static_cast<float>(x + 28), topY + 24.0f), &goldBrush);
    g.DrawString(L"Awais Ahmad (01-135262-058)", -1, &nameFont, PointF(static_cast<float>(x + 28), topY + 48.0f), &ivoryBrush);
    StringFormat wrapFmt;
    wrapFmt.SetTrimming(StringTrimmingEllipsisCharacter);
    g.DrawString(L"1st semester BS-IT student at Bahria University, working on C++ banking systems and core programming.",
                 -1, &bodyFont, RectF(static_cast<float>(x + 28), topY + 92.0f, static_cast<float>(colW - 56), 110.0f), &wrapFmt, &mutedBrush);

    int coX = x + colW + gap;
    FillRoundedRect(g, &cardBrush, static_cast<float>(coX), topY, static_cast<float>(colW), cardH, 16.0f);
    DrawRoundedRect(g, &goldPen, static_cast<float>(coX), topY, static_cast<float>(colW), cardH, 16.0f);
    drawAnimatedIcon(g, AnimatedIconType::SPARK_GOLD, static_cast<float>(coX + colW - 36), topY + 36.0f,
                     22.0f, WithAlpha(Palette::ChampagneGold, alpha), 0.35f, animClock);

    g.DrawString(L"CO-FOUNDER & SYSTEMS OPERATIONS", -1, &roleFont, PointF(static_cast<float>(coX + 28), topY + 24.0f), &goldBrush);
    g.DrawString(L"Hussain Sajjad (01-0135262-081)", -1, &nameFont, PointF(static_cast<float>(coX + 28), topY + 48.0f), &ivoryBrush);
    g.DrawString(L"1st semester BS-IT student at Bahria University, collaborating on systems logic and application flow.",
                 -1, &bodyFont, RectF(static_cast<float>(coX + 28), topY + 92.0f, static_cast<float>(colW - 56), 110.0f), &wrapFmt, &mutedBrush);

    float lowerY = topY + cardH + 20.0f;
    float lowerH = static_cast<float>(height) - lowerY - 118.0f;
    if (lowerH < 140.0f) lowerH = 140.0f;

    FillRoundedRect(g, &cardBrush, static_cast<float>(x), lowerY, static_cast<float>(totalW), lowerH, 16.0f);
    DrawRoundedRect(g, &subtlePen, static_cast<float>(x), lowerY, static_cast<float>(totalW), lowerH, 16.0f);
    drawAnimatedIcon(g, AnimatedIconType::VAULT_SHIELD, static_cast<float>(x + 36), lowerY + 34.0f,
                     20.0f, WithAlpha(Palette::ChampagneGold, alpha), 0.25f, animClock);

    g.DrawString(L"Institutional Charter & Technical Governance", -1, &secTitleFont,
                 PointF(static_cast<float>(x + 60), lowerY + 20.0f), &goldBrush);
    g.DrawString(L"Developed as a 1st semester BS-IT project at Bahria University to demonstrate object-oriented C++, "
                 L"account management, transaction tracking, and persistent local storage in a desktop banking interface.",
                 -1, &bodyFont, RectF(static_cast<float>(x + 28), lowerY + 60.0f, static_cast<float>(totalW - 56), lowerH - 74.0f), &wrapFmt, &ivoryBrush);
}

void NovaBankingUI::renderInputFrames(Graphics& g, float alpha, float slideOffset) {
    FontFamily sansFamily(L"Segoe UI");
    Font labelFont(&sansFamily, 13, FontStyleBold, UnitPixel);
    SolidBrush labelBrush(WithAlpha(Palette::MutedText, alpha));
    SolidBrush inputBg(WithAlpha(Palette::InputBg, alpha));
    Pen borderPen(WithAlpha(Palette::BorderSubtle, alpha), 1.4f);

    for (const auto& inp : inputs) {
        float x = static_cast<float>(inp.bounds.left);
        float y = static_cast<float>(inp.bounds.top) + slideOffset;
        float w = static_cast<float>(inp.bounds.right - inp.bounds.left);
        float h = static_cast<float>(inp.bounds.bottom - inp.bounds.top);

        g.DrawString(inp.label.c_str(), -1, &labelFont, PointF(x, y - 24.0f), &labelBrush);
        FillRoundedRect(g, &inputBg, x, y, w, h, 9.0f);
        DrawRoundedRect(g, &borderPen, x, y, w, h, 9.0f);
    }
}

void NovaBankingUI::renderButtons(Graphics& g, float alpha, float slideOffset) {
    FontFamily sansFamily(L"Segoe UI");
    Font btnFont(&sansFamily, 15, FontStyleBold, UnitPixel);

    StringFormat centerFmt;
    centerFmt.SetAlignment(StringAlignmentCenter);
    centerFmt.SetLineAlignment(StringAlignmentCenter);

    StringFormat leftFmt;
    leftFmt.SetAlignment(StringAlignmentNear);
    leftFmt.SetLineAlignment(StringAlignmentCenter);

    for (const auto& btn : buttons) {
        float x = static_cast<float>(btn.bounds.left);
        float y = static_cast<float>(btn.bounds.top) + (btn.isNav ? 0.0f : slideOffset);
        float w = static_cast<float>(btn.bounds.right - btn.bounds.left);
        float h = static_cast<float>(btn.bounds.bottom - btn.bounds.top);
        float hv = btn.hoverProgress;

        if (btn.isPrimary) {
            Color fillCol(ScaleAlpha(255, alpha),
                          static_cast<BYTE>(Lerp(216.0f, 240.0f, hv)),
                          static_cast<BYTE>(Lerp(180.0f, 208.0f, hv)),
                          static_cast<BYTE>(Lerp(112.0f, 146.0f, hv)));
            SolidBrush fillBrush(fillCol);
            SolidBrush textBrush(WithAlpha(Palette::ObsidianBg, alpha));

            FillRoundedRect(g, &fillBrush, x, y, w, h, 10.0f);

            float iconSize = 18.0f;
            float iconX = x + 26.0f;
            drawAnimatedIcon(g, btn.iconType, iconX, y + h * 0.5f, iconSize,
                             WithAlpha(Palette::ObsidianBg, alpha), hv, animClock);
            g.DrawString(btn.label.c_str(), -1, &btnFont, RectF(x + 28.0f, y, w - 34.0f, h), &centerFmt, &textBrush);
        }
        else if (btn.isNav) {
            if (btn.isActiveNav) {
                SolidBrush activeBg(WithAlpha(Color(52, 216, 180, 112), alpha));
                Pen goldPen(WithAlpha(Palette::BorderGold, alpha), 1.3f);
                SolidBrush goldText(WithAlpha(Palette::ChampagneGold, alpha));
                FillRoundedRect(g, &activeBg, x, y, w, h, 10.0f);
                DrawRoundedRect(g, &goldPen, x, y, w, h, 10.0f);

                drawAnimatedIcon(g, btn.iconType, x + 26.0f, y + h * 0.5f, 18.0f,
                                 WithAlpha(Palette::ChampagneGold, alpha), 0.4f + hv * 0.6f, animClock);
                g.DrawString(btn.label.c_str(), -1, &btnFont, RectF(x + 36.0f, y, w - 42.0f, h), &leftFmt, &goldText);
            } else {
                if (hv > 0.01f) {
                    SolidBrush hoverBg(WithAlpha(Color(static_cast<BYTE>(hv * 95.0f), 36, 43, 55), alpha));
                    FillRoundedRect(g, &hoverBg, x, y, w, h, 10.0f);
                }
                Color baseCol = btn.isDanger ? Palette::CrimsonAlert : Palette::MutedText;
                SolidBrush textBrush(WithAlpha(baseCol, alpha));
                drawAnimatedIcon(g, btn.iconType, x + 26.0f, y + h * 0.5f, 18.0f,
                                 WithAlpha(btn.isDanger ? Palette::CrimsonAlert : Palette::ChampagneGold, alpha), hv, animClock);
                g.DrawString(btn.label.c_str(), -1, &btnFont, RectF(x + 36.0f, y, w - 42.0f, h), &leftFmt, &textBrush);
            }
        }
        else {
            SolidBrush fillBrush(WithAlpha(hv > 0.5f ? Palette::CardElevated : Palette::CardBg, alpha));
            Pen borderPen(WithAlpha(hv > 0.5f ? Palette::BorderGold : Palette::BorderSubtle, alpha), 1.2f);
            SolidBrush textBrush(WithAlpha(hv > 0.5f ? Palette::ChampagneGold : Palette::IvoryText, alpha));

            FillRoundedRect(g, &fillBrush, x, y, w, h, 10.0f);
            DrawRoundedRect(g, &borderPen, x, y, w, h, 10.0f);

            drawAnimatedIcon(g, btn.iconType, x + 26.0f, y + h * 0.5f, 17.0f,
                             WithAlpha(Palette::ChampagneGold, alpha), hv, animClock);
            g.DrawString(btn.label.c_str(), -1, &btnFont, RectF(x + 28.0f, y, w - 34.0f, h), &centerFmt, &textBrush);
        }
    }
}

void NovaBankingUI::renderToastBanner(Graphics& g, int width) {
    if (statusMessage.empty()) return;
    DWORD elapsed = GetTickCount() - statusTimestamp;
    if (elapsed > 7000) {
        statusMessage.clear();
        return;
    }

    float fade = 1.0f;
    if (elapsed < 220) fade = static_cast<float>(elapsed) / 220.0f;
    else if (elapsed > 6500) fade = static_cast<float>(7000 - elapsed) / 500.0f;

    int bannerW = 680;
    int bx = (width - bannerW) / 2;
    float by = 18.0f - (1.0f - Clamp01(fade)) * 10.0f;

    FontFamily sansFamily(L"Segoe UI");
    Font msgFont(&sansFamily, 15, FontStyleBold, UnitPixel);

    Color accent = statusIsError ? Palette::CrimsonAlert : Palette::EmeraldSuccess;
    SolidBrush bgBrush(WithAlpha(Palette::CardElevated, fade));
    Pen borderPen(WithAlpha(accent, fade), 1.6f);
    SolidBrush textBrush(WithAlpha(accent, fade));

    StringFormat centerFmt;
    centerFmt.SetAlignment(StringAlignmentCenter);
    centerFmt.SetLineAlignment(StringAlignmentCenter);

    FillRoundedRect(g, &bgBrush, static_cast<float>(bx), by, static_cast<float>(bannerW), 46.0f, 12.0f);
    DrawRoundedRect(g, &borderPen, static_cast<float>(bx), by, static_cast<float>(bannerW), 46.0f, 12.0f);
    drawAnimatedIcon(g, AnimatedIconType::CAPITAL_PULSE, static_cast<float>(bx + 26), by + 23.0f,
                     16.0f, WithAlpha(accent, fade), 0.3f, animClock);
    g.DrawString(statusMessage.c_str(), -1, &msgFont,
                 RectF(static_cast<float>(bx + 36), by, static_cast<float>(bannerW - 48), 46.0f), &centerFmt, &textBrush);
}

void NovaBankingUI::handleMouseMove(int x, int y) {
    POINT pt = { x, y };
    bool anyHover = false;
    bool hoverChanged = false;
    for (auto& btn : buttons) {
        bool nowHovered = PtInRect(&btn.bounds, pt) != FALSE;
        if (btn.isHovered != nowHovered) {
            btn.isHovered = nowHovered;
            hoverChanged = true;
        }
        if (nowHovered) anyHover = true;
    }
    SetCursor(LoadCursor(NULL, anyHover ? IDC_HAND : IDC_ARROW));
    if (hoverChanged && hwndMain) {
        InvalidateRect(hwndMain, NULL, FALSE);
    }
}

void NovaBankingUI::handleMouseClick(int x, int y) {
    POINT pt = { x, y };
    for (const auto& btn : buttons) {
        if (PtInRect(&btn.bounds, pt)) {
            handleButtonClick(btn.id);
            return;
        }
    }
}

void NovaBankingUI::handleMouseWheel(int delta) {
    if (currentScreen == AppScreen::LEDGER) {
        if (delta < 0) ledgerScrollOffset++;
        else if (ledgerScrollOffset > 0) ledgerScrollOffset--;
        InvalidateRect(hwndMain, NULL, FALSE);
    }
}

void NovaBankingUI::handleButtonClick(int buttonId) {
    auto getEditText = [&](int editId) -> std::string {
        for (const auto& inp : inputs) {
            if (inp.id == editId && inp.hwndEdit) {
                int len = GetWindowTextLengthW(inp.hwndEdit);
                std::wstring buf(len + 1, 0);
                GetWindowTextW(inp.hwndEdit, &buf[0], len + 1);
                buf.resize(len);
                return ToUtf8(buf);
            }
        }
        return "";
    };

    auto setEditText = [&](int editId, const wchar_t* text) {
        for (const auto& inp : inputs) {
            if (inp.id == editId && inp.hwndEdit) {
                SetWindowTextW(inp.hwndEdit, text);
            }
        }
    };

    switch (buttonId) {
    case BTN_DEMO_FILL: {
        setEditText(EDIT_1, L"NPB-001001");
        setEditText(EDIT_2, L"Nova1234");
        showStatus("Demo credentials loaded. Click 'ACCESS PRIVATE VAULT' to sign in.", false);
        break;
    }
    case BTN_LOGIN_SUBMIT: {
        std::string id = getEditText(EDIT_1);
        std::string pass = getEditText(EDIT_2);
        OperationResult res = bank.login(id, pass);
        if (res.success) {
            previousScreen = currentScreen;
            currentScreen = AppScreen::DASHBOARD;
            hasBalanceInitialized = false;
            rebuildScreenLayout();
            showStatus(res.message, false);
        } else {
            showStatus(res.message, true);
        }
        break;
    }
    case BTN_GOTO_REGISTER:
        previousScreen = currentScreen;
        currentScreen = AppScreen::REGISTER;
        statusMessage.clear();
        rebuildScreenLayout();
        break;

    case BTN_GOTO_LOGIN:
        previousScreen = currentScreen;
        currentScreen = AppScreen::LOGIN;
        statusMessage.clear();
        rebuildScreenLayout();
        break;

    case BTN_REGISTER_SUBMIT: {
        std::string name = getEditText(EDIT_1);
        std::string email = getEditText(EDIT_2);
        std::string phone = getEditText(EDIT_3);
        std::string depStr = getEditText(EDIT_4);
        std::string pass1 = getEditText(EDIT_5);
        std::string pass2 = getEditText(EDIT_6);

        double initialDep = 0.0;
        if (!BankingSystem::parseAmount(depStr, initialDep)) {
            showStatus("Please enter a valid numeric initial deposit amount.", true);
            return;
        }
        std::string createdAccNum;
        OperationResult res = bank.registerUser(name, email, phone, pass1, pass2, "Obsidian Private", initialDep, createdAccNum);
        if (res.success) {
            previousScreen = currentScreen;
            currentScreen = AppScreen::DASHBOARD;
            hasBalanceInitialized = false;
            rebuildScreenLayout();
            showStatus(res.message, false);
        } else {
            showStatus(res.message, true);
        }
        break;
    }
    case NAV_DASHBOARD:
        if (currentScreen != AppScreen::DASHBOARD) {
            previousScreen = currentScreen;
            currentScreen = AppScreen::DASHBOARD;
            rebuildScreenLayout();
        }
        break;

    case NAV_TRANSACTIONS:
        if (currentScreen != AppScreen::TRANSACTIONS) {
            previousScreen = currentScreen;
            currentScreen = AppScreen::TRANSACTIONS;
            rebuildScreenLayout();
        }
        break;

    case NAV_LEDGER:
        ledgerScrollOffset = 0;
        if (currentScreen != AppScreen::LEDGER) {
            previousScreen = currentScreen;
            currentScreen = AppScreen::LEDGER;
            rebuildScreenLayout();
        }
        break;

    case NAV_PROFILE:
        if (currentScreen != AppScreen::PROFILE) {
            previousScreen = currentScreen;
            currentScreen = AppScreen::PROFILE;
            rebuildScreenLayout();
        }
        break;

    case NAV_FOUNDERS:
        if (currentScreen != AppScreen::FOUNDERS) {
            previousScreen = currentScreen;
            currentScreen = AppScreen::FOUNDERS;
            rebuildScreenLayout();
        }
        break;

    case NAV_LOGOUT:
        bank.logout();
        previousScreen = currentScreen;
        currentScreen = AppScreen::LOGIN;
        hasBalanceInitialized = false;
        rebuildScreenLayout();
        showStatus("Vault locked. You have securely signed out.", false);
        break;

    case BTN_QUICK_DEPOSIT:
        activeActionTab = 0;
        previousScreen = currentScreen;
        currentScreen = AppScreen::TRANSACTIONS;
        rebuildScreenLayout();
        break;

    case BTN_QUICK_WITHDRAW:
        activeActionTab = 1;
        previousScreen = currentScreen;
        currentScreen = AppScreen::TRANSACTIONS;
        rebuildScreenLayout();
        break;

    case BTN_QUICK_TRANSFER:
        activeActionTab = 2;
        previousScreen = currentScreen;
        currentScreen = AppScreen::TRANSACTIONS;
        rebuildScreenLayout();
        break;

    case BTN_QUICK_FOUNDERS:
        previousScreen = currentScreen;
        currentScreen = AppScreen::FOUNDERS;
        rebuildScreenLayout();
        break;

    case BTN_FOUNDERS_LEDGER:
        ledgerScrollOffset = 0;
        previousScreen = currentScreen;
        currentScreen = AppScreen::LEDGER;
        rebuildScreenLayout();
        break;

    case BTN_PRESET_1K:
        setEditText(EDIT_1, L"1000.00");
        break;

    case BTN_PRESET_5K:
        setEditText(EDIT_1, L"5000.00");
        break;

    case BTN_PRESET_25K:
        setEditText(EDIT_1, L"25000.00");
        break;

    case TAB_DEPOSIT:
        activeActionTab = 0;
        rebuildScreenLayout();
        break;

    case TAB_WITHDRAW:
        activeActionTab = 1;
        rebuildScreenLayout();
        break;

    case TAB_TRANSFER:
        activeActionTab = 2;
        rebuildScreenLayout();
        break;

    case BTN_EXECUTE_TX: {
        if (activeActionTab == 0) {
            double amt = 0.0;
            if (!BankingSystem::parseAmount(getEditText(EDIT_1), amt)) {
                showStatus("Please enter a valid deposit amount.", true);
                return;
            }
            OperationResult res = bank.deposit(amt, getEditText(EDIT_2));
            if (res.success) rebuildScreenLayout();
            showStatus(res.message, !res.success);
        }
        else if (activeActionTab == 1) {
            double amt = 0.0;
            if (!BankingSystem::parseAmount(getEditText(EDIT_1), amt)) {
                showStatus("Please enter a valid withdrawal amount.", true);
                return;
            }
            OperationResult res = bank.withdraw(amt, getEditText(EDIT_2));
            if (res.success) rebuildScreenLayout();
            showStatus(res.message, !res.success);
        }
        else if (activeActionTab == 2) {
            std::string target = getEditText(EDIT_1);
            double amt = 0.0;
            if (!BankingSystem::parseAmount(getEditText(EDIT_2), amt)) {
                showStatus("Please enter a valid transfer amount.", true);
                return;
            }
            OperationResult res = bank.transfer(target, amt, getEditText(EDIT_3));
            if (res.success) rebuildScreenLayout();
            showStatus(res.message, !res.success);
        }
        break;
    }
    case BTN_UPDATE_PROFILE: {
        OperationResult res = bank.updateProfile(getEditText(EDIT_1), getEditText(EDIT_2), getEditText(EDIT_3));
        if (res.success) rebuildScreenLayout();
        showStatus(res.message, !res.success);
        break;
    }
    }
}

LRESULT CALLBACK NovaBankingUI::WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    NovaBankingUI* pThis = nullptr;
    if (uMsg == WM_NCCREATE) {
        CREATESTRUCT* pCreate = reinterpret_cast<CREATESTRUCT*>(lParam);
        pThis = reinterpret_cast<NovaBankingUI*>(pCreate->lpCreateParams);
        SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pThis));
        pThis->hwndMain = hwnd;
    } else {
        pThis = reinterpret_cast<NovaBankingUI*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
    }

    if (pThis) {
        switch (uMsg) {
        case WM_TIMER:
            if (wParam == TIMER_ANIMATION) {
                DWORD now = GetTickCount();
                float dt = static_cast<float>(now - gLastTickMs) / 1000.0f;
                gLastTickMs = now;
                pThis->stepAnimations(dt);
            }
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            pThis->render(hdc, rc.right - rc.left, rc.bottom - rc.top);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;

        case WM_SIZE:
            pThis->rebuildScreenLayout();
            return 0;

        case WM_MOUSEMOVE:
            pThis->handleMouseMove(LOWORD(lParam), HIWORD(lParam));
            return 0;

        case WM_LBUTTONDOWN:
            pThis->handleMouseClick(LOWORD(lParam), HIWORD(lParam));
            return 0;

        case WM_MOUSEWHEEL:
            pThis->handleMouseWheel(GET_WHEEL_DELTA_WPARAM(wParam));
            return 0;

        case WM_CTLCOLOREDIT: {
            HDC hdcEdit = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdcEdit, Palette::IvoryRef);
            SetBkColor(hdcEdit, Palette::InputBgRef);
            return reinterpret_cast<INT_PTR>(pThis->hBrushInputBg);
        }
        case WM_DESTROY:
            if (pThis->animTimerId) {
                KillTimer(hwnd, pThis->animTimerId);
                pThis->animTimerId = 0;
            }
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}
