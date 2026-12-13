#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include "Banking.h"

enum class AppScreen {
    LOGIN,
    REGISTER,
    DASHBOARD,
    TRANSACTIONS,
    LEDGER,
    PROFILE,
    FOUNDERS
};

enum class AnimatedIconType {
    NONE,
    VAULT_SHIELD,
    DASHBOARD_GRID,
    WIRE_FLOW,
    LEDGER_BOOK,
    PROFILE_CROWN,
    LOCK_EXIT,
    CAPITAL_PULSE,
    SPARK_GOLD
};

struct LuxuryButton {
    int id;
    std::wstring label;
    RECT bounds;
    bool isPrimary;
    bool isDanger;
    bool isNav;
    bool isActiveNav;
    bool isHovered;
    float hoverProgress;
    AnimatedIconType iconType;
};

struct InputFieldSpec {
    int id;
    std::wstring label;
    std::wstring placeholder;
    RECT bounds;
    HWND hwndEdit;
    bool isPassword;
    int inputKind;
    WNDPROC origEditProc;
};

class NovaBankingUI {
private:
    HWND hwndMain;
    HINSTANCE hInstance;
    BankingSystem bank;

    AppScreen currentScreen;
    AppScreen previousScreen;
    std::vector<LuxuryButton> buttons;
    std::vector<InputFieldSpec> inputs;

    HFONT hFontInput;
    HBRUSH hBrushInputBg;
    HBRUSH hBrushWindowBg;

    std::wstring statusMessage;
    bool statusIsError;
    DWORD statusTimestamp;

    int activeActionTab;
    int ledgerScrollOffset;

    UINT_PTR animTimerId;
    float animClock;
    float screenTransition;
    float displayedBalance;
    bool hasBalanceInitialized;

    static void FillRoundedRect(Gdiplus::Graphics& g, Gdiplus::Brush* brush, float x, float y, float w, float h, float r);
    static void DrawRoundedRect(Gdiplus::Graphics& g, Gdiplus::Pen* pen, float x, float y, float w, float h, float r);
    static float Lerp(float a, float b, float t);
public:
    static float Clamp01(float v);
private:
    static std::wstring ToWide(const std::string& utf8);
    static std::string ToUtf8(const std::wstring& wide);

    void drawAnimatedIcon(Gdiplus::Graphics& g, AnimatedIconType type, float cx, float cy, float size,
                          Gdiplus::Color color, float hoverBoost, float phase);

    void clearControls();
    void rebuildScreenLayout();
    HWND createStyledEdit(int id, int x, int y, int w, int h, bool isPassword, const std::wstring& initialText = L"", int inputKind = 0);
    void showStatus(const std::string& msg, bool isError);
    void stepAnimations(float dt);

    void render(HDC hdc, int width, int height);
    void renderAmbientBackground(Gdiplus::Graphics& g, int width, int height, float alpha);
    void renderAuthScreen(Gdiplus::Graphics& g, int width, int height, float alpha, float slideOffset);
    void renderSidebar(Gdiplus::Graphics& g, int height, float alpha);
    void renderHeader(Gdiplus::Graphics& g, int width, float alpha, float slideOffset);
    void renderDashboardView(Gdiplus::Graphics& g, int width, int height, float alpha, float slideOffset);
    void renderTransactionsView(Gdiplus::Graphics& g, int width, int height, float alpha, float slideOffset);
    void renderLedgerView(Gdiplus::Graphics& g, int width, int height, float alpha, float slideOffset);
    void renderProfileView(Gdiplus::Graphics& g, int width, int height, float alpha, float slideOffset);
    void renderFoundersView(Gdiplus::Graphics& g, int width, int height, float alpha, float slideOffset);
    void renderButtons(Gdiplus::Graphics& g, float alpha, float slideOffset);
    void renderInputFrames(Gdiplus::Graphics& g, float alpha, float slideOffset);
    void renderToastBanner(Gdiplus::Graphics& g, int width);

    void handleButtonClick(int buttonId);
    void handleMouseMove(int x, int y);
    void handleMouseClick(int x, int y);
    void handleMouseWheel(int delta);

public:
    NovaBankingUI(HINSTANCE hInst);
    ~NovaBankingUI();

    bool initialize(int nCmdShow);
    int runMessageLoop();

    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
};
