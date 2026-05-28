/*
 * demo.c - Glass UI Module Test / Demo Program
 *
 * A single-window app that demonstrates all glass effects.
 * Click buttons or press keys 1-8 to switch effects in real time.
 *
 * Build (MinGW-w64):
 *   gcc -o demo.exe demo.c glass_ui.c -lgdi32 -ldwmapi -lcomctl32 -mwindows -municode
 *
 * Build (MSVC):
 *   cl demo.c glass_ui.c /Fe:demo.exe /link user32.lib gdi32.lib dwmapi.lib comctl32.lib
 */

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <dwmapi.h>
#include <commctrl.h>
#include <stdio.h>
#include "glass_ui.h"

#pragma comment(lib, "comctl32.lib")

/* Enable Visual Styles (Common Controls 6.0) */
#pragma comment(linker, \
    "\"/manifestdependency:type='win32' " \
    "name='Microsoft.Windows.Common-Controls' version='6.0.0.0' " \
    "processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

/* ---- Constants ---- */

#define WINDOW_WIDTH    1200
#define WINDOW_HEIGHT   860
#define BUTTON_HEIGHT   46
#define BUTTON_WIDTH    140
#define CARD_PADDING    20
#define CARD_WIDTH      260
#define CARD_HEIGHT     240
#define STATUS_HEIGHT   28

/* Color palette */
#define COLOR_BG_DARK       RGB(18,  18,  18)
#define COLOR_CARD_BG       RGB(38,  38,  48)
#define COLOR_ACCENT        RGB(80,  140, 240)
#define COLOR_ACCENT2       RGB(200, 80,  120)
#define COLOR_ACCENT3       RGB(60,  200, 140)
#define COLOR_TEXT_PRIMARY  RGB(240, 240, 240)
#define COLOR_TEXT_SECONDARY RGB(170, 170, 180)
#define COLOR_BUTTON_BG     RGB(50,  50,  60)
#define COLOR_BUTTON_HOVER  RGB(70,  70,  85)
#define COLOR_BUTTON_ACTIVE RGB(80,  140, 240)

/* ---- Button definition ---- */

typedef struct _DemoButton {
    RECT rect;
    const wchar_t *text;
    GLASS_EFFECT effect;
    BOOL hover;
} DemoButton;

#define MAX_BUTTONS 8

/* ---- Global state ---- */

static DemoButton  g_Buttons[MAX_BUTTONS];
static int         g_ButtonCount = 0;
static GLASS_EFFECT g_CurrentEffect = GLASS_EFFECT_ACRYLIC;
static HFONT       g_hTitleFont = NULL;
static HFONT       g_hBodyFont = NULL;
static HFONT       g_hSmallFont = NULL;
static HFONT       g_hMonoFont = NULL;
static HWND        g_hStatusBar = NULL;
static HWND        g_hMainWnd = NULL;

/* ---- Forward declarations ---- */

static void CreateButtons(HWND hWnd);
static void DrawContent(HWND hWnd, HDC hdc, RECT *rcClient);
static void DrawCard(HDC hdc, RECT *rc, const wchar_t *title,
                     const wchar_t *line1, const wchar_t *line2,
                     COLORREF accent);
static void DrawRoundedRect(HDC hdc, RECT *rc, int radius,
                            COLORREF fill, COLORREF border);
static void DrawButtons(HDC hdc);
static void ApplyEffectToWindow(HWND hWnd, GLASS_EFFECT effect);
static void OnResize(HWND hWnd, int width, int height);

/* ---- WinMain & Window Proc ---- */

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg)
    {
    case WM_CREATE: {
        g_hMainWnd = hWnd;

        /* Init glass UI */
        GlassUI_Initialize();

        /* Load fonts */
        g_hTitleFont = CreateFontW(38, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                    CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                    DEFAULT_PITCH, L"Segoe UI");
        g_hBodyFont = CreateFontW(22, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                   CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH, L"Segoe UI");
        g_hSmallFont = CreateFontW(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                    CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                    DEFAULT_PITCH, L"Segoe UI");
        g_hMonoFont = CreateFontW(20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                   CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                   DEFAULT_PITCH, L"Consolas");

        /* Dark mode for title bar */
        GlassUI_SetDarkMode(hWnd, TRUE);
        GlassUI_EnableRoundedCorners(hWnd, TRUE);

        /* Extend frame for modern title bar look */
        GlassUI_ExtendFrame(hWnd, 0, 1, 0, 0);

        /* Apply initial effect */
        ApplyEffectToWindow(hWnd, GLASS_EFFECT_ACRYLIC);

        /* Create effect-switch buttons */
        CreateButtons(hWnd);

        /* Status bar */
        g_hStatusBar = CreateWindowW(L"STATIC", L"",
                                      WS_CHILD | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE,
                                      0, 0, 0, 0, hWnd, NULL,
                                      GetModuleHandle(NULL), NULL);

        SetTimer(hWnd, 1, 50, NULL); /* For hover animation */
        return 0;
    }

    case WM_SIZE: {
        RECT rc;
        GetClientRect(hWnd, &rc);
        OnResize(hWnd, rc.right, rc.bottom);
        return 0;
    }

    case WM_TIMER: {
        /* Track mouse for button hover effects */
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(hWnd, &pt);
        BOOL needRedraw = FALSE;
        for (int i = 0; i < g_ButtonCount; i++) {
            BOOL wasHover = g_Buttons[i].hover;
            g_Buttons[i].hover = PtInRect(&g_Buttons[i].rect, pt);
            if (wasHover != g_Buttons[i].hover) needRedraw = TRUE;
            /* Hand cursor on hover */
            if (g_Buttons[i].hover) {
                SetCursor(LoadCursorW(NULL, IDC_HAND));
            }
        }
        if (needRedraw) {
            InvalidateRect(hWnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_LBUTTONDOWN: {
        POINT pt = {LOWORD(lp), HIWORD(lp)};
        for (int i = 0; i < g_ButtonCount; i++) {
            if (PtInRect(&g_Buttons[i].rect, pt)) {
                ApplyEffectToWindow(hWnd, g_Buttons[i].effect);
                InvalidateRect(hWnd, NULL, TRUE);
                break;
            }
        }
        return 0;
    }

    case WM_KEYDOWN: {
        switch (wp) {
        case '1': ApplyEffectToWindow(hWnd, GLASS_EFFECT_ACRYLIC); break;
        case '2': ApplyEffectToWindow(hWnd, GLASS_EFFECT_ACRYLIC_THIN); break;
        case '3': ApplyEffectToWindow(hWnd, GLASS_EFFECT_MICA); break;
        case '4': ApplyEffectToWindow(hWnd, GLASS_EFFECT_MICA_ALT); break;
        case '5': ApplyEffectToWindow(hWnd, GLASS_EFFECT_BLUR); break;
        case '6': ApplyEffectToWindow(hWnd, GLASS_EFFECT_TRANSPARENT); break;
        case '7': ApplyEffectToWindow(hWnd, GLASS_EFFECT_FROSTED); break;
        case '8': ApplyEffectToWindow(hWnd, GLASS_EFFECT_NONE); break;
        case VK_ESCAPE: DestroyWindow(hWnd); break;
        }
        InvalidateRect(hWnd, NULL, TRUE);
        return 0;
    }

    case WM_CTLCOLORSTATIC: {
        if ((HWND)lp == g_hStatusBar) {
            HDC hdc = (HDC)wp;
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, COLOR_TEXT_SECONDARY);
            return (LRESULT)GetStockObject(NULL_BRUSH);
        }
        return 0;
    }

    case WM_ERASEBKGND:
        /* We handle all painting in WM_PAINT */
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        RECT rc;
        GetClientRect(hWnd, &rc);

        /* Double-buffer to avoid flicker */
        HDC hdcMem = CreateCompatibleDC(hdc);
        HBITMAP hBmpMem = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
        HBITMAP hBmpOld = (HBITMAP)SelectObject(hdcMem, hBmpMem);

        /* Fill with a semi-transparent dark color.
         * For acrylic/mica, this dark fill becomes the translucent layer. */
        HBRUSH hBrBg = CreateSolidBrush(RGB(18, 18, 20));
        FillRect(hdcMem, &rc, hBrBg);
        DeleteObject(hBrBg);

        /* Draw content */
        DrawContent(hWnd, hdcMem, &rc);

        /* Draw buttons */
        DrawButtons(hdcMem);

        /* Blit to screen */
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, hdcMem, 0, 0, SRCCOPY);

        SelectObject(hdcMem, hBmpOld);
        DeleteObject(hBmpMem);
        DeleteDC(hdcMem);

        EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        KillTimer(hWnd, 1);
        if (g_hTitleFont) DeleteObject(g_hTitleFont);
        if (g_hBodyFont)  DeleteObject(g_hBodyFont);
        if (g_hSmallFont) DeleteObject(g_hSmallFont);
        if (g_hMonoFont)  DeleteObject(g_hMonoFont);
        GlassUI_Cleanup();
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hWnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR lpCmd, int nShow)
{
    /* Enable Per-Monitor DPI Awareness v2 for crisp rendering */
    typedef BOOL (WINAPI *fnSetProcessDpiAwarenessContext)(DPI_AWARENESS_CONTEXT);
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    fnSetProcessDpiAwarenessContext pSetDpi =
        (fnSetProcessDpiAwarenessContext)
        GetProcAddress(hUser32, "SetProcessDpiAwarenessContext");
    if (pSetDpi) {
        pSetDpi(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    } else {
        SetProcessDPIAware();
    }

    /* Register window class */
    WNDCLASSEXW wc = {0};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"GlassUIDemoWindow";
    wc.hIcon         = LoadIconW(NULL, IDI_APPLICATION);

    if (!RegisterClassExW(&wc)) return 1;

    /* Create window */
    HWND hWnd = CreateWindowExW(
        0,
        L"GlassUIDemoWindow",
        L"Glass UI Demo  |  Acrylic / Mica / Blur / Frosted Glass",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        WINDOW_WIDTH, WINDOW_HEIGHT,
        NULL, NULL, hInst, NULL);

    if (!hWnd) return 1;

    ShowWindow(hWnd, nShow);
    UpdateWindow(hWnd);

    /* Message loop */
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return (int)msg.wParam;
}

/* ---- Button Setup ---- */

static void CreateButtons(HWND hWnd)
{
    GLASS_EFFECT effects[] = {
        GLASS_EFFECT_ACRYLIC,
        GLASS_EFFECT_ACRYLIC_THIN,
        GLASS_EFFECT_MICA,
        GLASS_EFFECT_MICA_ALT,
        GLASS_EFFECT_BLUR,
        GLASS_EFFECT_FROSTED,
        GLASS_EFFECT_TRANSPARENT,
        GLASS_EFFECT_NONE,
    };

    g_ButtonCount = MAX_BUTTONS;
    for (int i = 0; i < MAX_BUTTONS; i++) {
        g_Buttons[i].effect = effects[i];
        g_Buttons[i].hover = FALSE;
        g_Buttons[i].text = NULL;
        switch (effects[i]) {
        case GLASS_EFFECT_ACRYLIC:       g_Buttons[i].text = L"Acrylic (1)"; break;
        case GLASS_EFFECT_ACRYLIC_THIN:  g_Buttons[i].text = L"Thin (2)"; break;
        case GLASS_EFFECT_MICA:          g_Buttons[i].text = L"Mica (3)"; break;
        case GLASS_EFFECT_MICA_ALT:      g_Buttons[i].text = L"Mica Alt (4)"; break;
        case GLASS_EFFECT_BLUR:          g_Buttons[i].text = L"Blur (5)"; break;
        case GLASS_EFFECT_FROSTED:       g_Buttons[i].text = L"Frosted (7)"; break;
        case GLASS_EFFECT_TRANSPARENT:   g_Buttons[i].text = L"Alpha (6)"; break;
        case GLASS_EFFECT_NONE:          g_Buttons[i].text = L"None (8)"; break;
        default: break;
        }
    }
}

static void OnResize(HWND hWnd, int width, int height)
{
    /* Layout buttons at the bottom */
    int totalButtonsWidth = g_ButtonCount * (BUTTON_WIDTH + 8) - 8;
    int startX = (width - totalButtonsWidth) / 2;
    int y = height - BUTTON_HEIGHT - 20;

    for (int i = 0; i < g_ButtonCount; i++) {
        g_Buttons[i].rect.left   = startX + i * (BUTTON_WIDTH + 8);
        g_Buttons[i].rect.top    = y;
        g_Buttons[i].rect.right  = g_Buttons[i].rect.left + BUTTON_WIDTH;
        g_Buttons[i].rect.bottom = y + BUTTON_HEIGHT;
    }

    /* Status bar at the very bottom */
    SetWindowPos(g_hStatusBar, NULL, 0, height - STATUS_HEIGHT,
                 width, STATUS_HEIGHT, SWP_NOZORDER);
}

/* ---- Helpers ---- */

static DWORD GetWinBuildNumber(void)
{
    HMODULE hNt = GetModuleHandleW(L"ntdll.dll");
    if (!hNt) return 0;
    typedef LONG (WINAPI *fnRtlGetVersion)(PRTL_OSVERSIONINFOW);
    fnRtlGetVersion pFn = (fnRtlGetVersion)GetProcAddress(hNt, "RtlGetVersion");
    if (!pFn) return 0;
    RTL_OSVERSIONINFOW osvi = {0};
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    if (pFn(&osvi) != 0) return 0;
    return osvi.dwBuildNumber;
}

static int PopCount(DWORD x)
{
    int n = 0;
    while (x) { n++; x &= x - 1; }
    return n;
}

/* ---- Effect Application ---- */

static void ApplyEffectToWindow(HWND hWnd, GLASS_EFFECT effect)
{
    if (!GlassUI_IsEffectSupported(effect)) {
        wchar_t msg[256];
        swprintf(msg, 256, L"Effect \"%hs\" is not supported on this Windows version.",
                 GlassUI_GetEffectName(effect));
        SetWindowTextW(g_hStatusBar, msg);
        return;
    }

    g_CurrentEffect = effect;
    GlassUI_ApplyEffect(hWnd, effect);

    /* Update status */
    DWORD supported = GlassUI_GetSupportedEffects();
    wchar_t status[256];
    const char *name = GlassUI_GetEffectName(effect);
    swprintf(status, 256,
             L"  Current: %hs  |  Win Build: %lu  |  %ls  |  Press 1-8 to switch effects  ",
             name, GetWinBuildNumber(),
             (supported & GLASS_SUPPORT_MICA) ? L"Mica OK" : L"Mica N/A");
    SetWindowTextW(g_hStatusBar, status);

    /* Force DWM to re-evaluate */
    SetWindowPos(hWnd, NULL, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                 SWP_NOACTIVATE | SWP_FRAMECHANGED);
    InvalidateRect(hWnd, NULL, TRUE);
}

/* ---- Drawing ---- */

static void DrawRoundedRect(HDC hdc, RECT *rc, int radius,
                            COLORREF fill, COLORREF border)
{
    HPEN hPen = CreatePen(PS_SOLID, 1, border);
    HBRUSH hBr = CreateSolidBrush(fill);
    HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);
    HBRUSH hOldBr = (HBRUSH)SelectObject(hdc, hBr);

    RoundRect(hdc, rc->left, rc->top, rc->right, rc->bottom, radius, radius);

    SelectObject(hdc, hOldPen);
    SelectObject(hdc, hOldBr);
    DeleteObject(hPen);
    DeleteObject(hBr);
}

static void DrawCard(HDC hdc, RECT *rc, const wchar_t *title,
                     const wchar_t *line1, const wchar_t *line2,
                     COLORREF accent)
{
    /* Card background with slight transparency */
    DrawRoundedRect(hdc, rc, 12, RGB(32, 32, 42), RGB(55, 55, 70));

    /* Accent bar at top */
    RECT bar = *rc;
    bar.bottom = bar.top + 4;
    DrawRoundedRect(hdc, &bar, 0, accent, accent);

    /* Accent dot */
    RECT dot = {rc->left + 14, rc->top + 14, rc->left + 24, rc->top + 24};
    HBRUSH hDot = CreateSolidBrush(accent);
    FillRect(hdc, &dot, hDot);
    DeleteObject(hDot);

    /* Title */
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, COLOR_TEXT_PRIMARY);
    SelectObject(hdc, g_hBodyFont);
    RECT tr = {rc->left + 32, rc->top + 12, rc->right - 16, rc->top + 40};
    DrawTextW(hdc, title, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* Body lines */
    SetTextColor(hdc, COLOR_TEXT_SECONDARY);
    SelectObject(hdc, g_hSmallFont);
    RECT lr1 = {rc->left + 18, rc->top + 48, rc->right - 18, rc->top + 90};
    DrawTextW(hdc, line1, -1, &lr1, DT_LEFT | DT_WORDBREAK);

    RECT lr2 = {rc->left + 18, rc->top + 90, rc->right - 18, rc->bottom - 14};
    DrawTextW(hdc, line2, -1, &lr2, DT_LEFT | DT_WORDBREAK);
}

static void DrawContent(HWND hWnd, HDC hdc, RECT *rcClient)
{
    int w = rcClient->right;
    int buttonAreaTop = rcClient->bottom - BUTTON_HEIGHT - 30;

    /* ---- Title area ---- */
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, COLOR_TEXT_PRIMARY);
    SelectObject(hdc, g_hTitleFont);

    RECT titleRect = {30, 8, w - 30, 52};
    DrawTextW(hdc, L"Glass UI  ✦  效果演示", -1, &titleRect,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* Subtitle with build info */
    SetTextColor(hdc, COLOR_TEXT_SECONDARY);
    SelectObject(hdc, g_hSmallFont);

    const char *effName = GlassUI_GetEffectName(g_CurrentEffect);
    DWORD supported = GlassUI_GetSupportedEffects();
    wchar_t subtitle[256];
    swprintf(subtitle, 256,
             L"当前效果: %hs  |  Windows Build %lu  |  Acrylic: %ls  Mica: %ls",
             effName, GetWinBuildNumber(),
             (supported & GLASS_SUPPORT_ACRYLIC) ? L"✓" : L"✗",
             (supported & GLASS_SUPPORT_MICA) ? L"✓" : L"✗");

    RECT subRect = {34, 48, w - 30, 70};
    DrawTextW(hdc, subtitle, -1, &subRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* Separator line */
    RECT sep = {30, 72, w - 30, 74};
    HBRUSH hSep = CreateSolidBrush(RGB(60, 60, 75));
    FillRect(hdc, &sep, hSep);
    DeleteObject(hSep);

    /* ---- Cards (top row) ---- */
    int cardY = 120;
    int availW = w - 2 * CARD_PADDING;
    int cardW = (availW - 2 * CARD_PADDING) / 3;
    if (cardW > CARD_WIDTH) cardW = CARD_WIDTH;
    int totalCW = 3 * cardW + 2 * CARD_PADDING;
    int cardStartX = (w - totalCW) / 2;

    /* Card 1 - Effect Info */
    {
        RECT cr = {cardStartX, cardY,
                   cardStartX + cardW, cardY + CARD_HEIGHT};
        const wchar_t *effDesc;
        switch (g_CurrentEffect) {
        case GLASS_EFFECT_ACRYLIC:
            effDesc = L"Acrylic 提供强烈的背景模糊和噪点纹理，\n是 Fluent Design 的核心材质。\n\n适用: 侧边栏、导航面板、\n临时浮层 Surface。";
            break;
        case GLASS_EFFECT_MICA:
            effDesc = L"Mica 仅采样一次桌面壁纸作为\n背景色调，不实时模糊后方内容。\n\n适用: 应用标题栏、主窗口背景，\n性能开销极低。";
            break;
        case GLASS_EFFECT_BLUR:
            effDesc = L"DWM 经典高斯模糊，随窗口后方\n内容实时变化。\n\n适用: 通知区域、任务栏缩略图，\nWin7+ 即可使用。";
            break;
        case GLASS_EFFECT_FROSTED:
            effDesc = L"自定义磨砂玻璃效果，通过捕获\n屏幕后做 Box Blur 实现。\n\n适用: 所有 Windows 版本，\nCPU 实现，可控模糊强度。";
            break;
        default:
            effDesc = L"半透明叠加效果，\n后方内容依稀可见。\n\n适合需要轻微透明度的\n小窗口或工具提示。";
            break;
        }
        DrawCard(hdc, &cr, L"ℹ  Effect Info",
                 effDesc, L"", COLOR_ACCENT);
    }

    /* Card 2 - Performance */
    {
        RECT cr = {cardStartX + cardW + CARD_PADDING, cardY,
                   cardStartX + 2 * cardW + CARD_PADDING, cardY + CARD_HEIGHT};
        DrawCard(hdc, &cr, L"⚡  Performance",
                 L"GPU 合成:\n  Acrylic, Mica, Blur 使用 DWM\n  GPU 合成，零 CPU 开销。\n\nCPU 实现:\n  Frosted Glass 使用 Box Blur\n  约 3-5ms (960x680, 半径 5px)",
                 L"", COLOR_ACCENT2);
    }

    /* Card 3 - Quick Stats */
    {
        RECT cr = {cardStartX + 2 * (cardW + CARD_PADDING), cardY,
                   cardStartX + 2 * (cardW + CARD_PADDING) + cardW, cardY + CARD_HEIGHT};
        wchar_t stats[256];
        swprintf(stats, 256,
                 L"模块 API 数量: 10\n"
                 L"支持效果数: %d\n"
                 L"Windows 10 (1803+) 可用 Acrylic\n"
                 L"Windows 11 可用 Mica / Mica Alt\n"
                 L"全平台可用 Blur / Frosted / Alpha",
                 PopCount(supported));
        DrawCard(hdc, &cr, L"≡  Quick Stats",
                 stats, L"", COLOR_ACCENT3);
    }

    /* ---- Bottom content area ---- */
    int infoY = cardY + CARD_HEIGHT + 16;
    int infoH = buttonAreaTop - infoY - 8;

    if (infoH > 60) {
        RECT infoRect = {30, infoY, w - 30, infoY + infoH};
        DrawRoundedRect(hdc, &infoRect, 10,
                        RGB(25, 25, 35), RGB(50, 50, 62));

        /* Code snippet style info */
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, g_hMonoFont);

        RECT codeRect = {infoRect.left + 16, infoRect.top + 10,
                         infoRect.right - 16, infoRect.bottom - 10};

        char codeText[512];
        const char *effConst;
        switch (g_CurrentEffect) {
        case GLASS_EFFECT_ACRYLIC:      effConst = "GLASS_EFFECT_ACRYLIC"; break;
        case GLASS_EFFECT_ACRYLIC_THIN: effConst = "GLASS_EFFECT_ACRYLIC_THIN"; break;
        case GLASS_EFFECT_MICA:         effConst = "GLASS_EFFECT_MICA"; break;
        case GLASS_EFFECT_MICA_ALT:     effConst = "GLASS_EFFECT_MICA_ALT"; break;
        case GLASS_EFFECT_BLUR:         effConst = "GLASS_EFFECT_BLUR"; break;
        case GLASS_EFFECT_FROSTED:      effConst = "GLASS_EFFECT_FROSTED"; break;
        case GLASS_EFFECT_TRANSPARENT:  effConst = "GLASS_EFFECT_TRANSPARENT"; break;
        case GLASS_EFFECT_NONE:         effConst = "GLASS_EFFECT_NONE"; break;
        default:                        effConst = "???"; break;
        }

        snprintf(codeText, sizeof(codeText),
                 "// C API Usage Example\n"
                 "GlassUI_Initialize();\n"
                 "GlassUI_ApplyEffect(hWnd, %s);\n"
                 "GlassUI_SetTint(hWnd, 32, 32, 32, 200);\n"
                 "GlassUI_SetDarkMode(hWnd, TRUE);\n"
                 "GlassUI_EnableRoundedCorners(hWnd, TRUE);\n"
                 "\n"
                 "// Check support before applying\n"
                 "if (GlassUI_IsEffectSupported(GLASS_EFFECT_MICA)) {\n"
                 "    GlassUI_ApplyEffect(hWnd, GLASS_EFFECT_MICA);\n"
                 "}\n",
                 effConst);

        SetTextColor(hdc, RGB(120, 200, 120));
        /* Draw code line by line */
        char *line = codeText;
        char *next;
        int lineY = codeRect.top;
        while (line && *line && lineY < codeRect.bottom - 20) {
            next = strchr(line, '\n');
            if (next) *next = '\0';

            RECT lr = {codeRect.left, lineY, codeRect.right, lineY + 20};
            if (line[0] == '/' && line[1] == '/') {
                SetTextColor(hdc, RGB(120, 140, 120)); /* comment color */
            } else {
                SetTextColor(hdc, RGB(200, 210, 200)); /* code color */
            }
            DrawTextA(hdc, line, -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            if (next) {
                *next = '\n';
                line = next + 1;
            } else {
                break;
            }
            lineY += 20;
        }
    }
}

static void DrawButtons(HDC hdc)
{
    for (int i = 0; i < g_ButtonCount; i++) {
        DemoButton *btn = &g_Buttons[i];
        BOOL isActive = (btn->effect == g_CurrentEffect);

        COLORREF bg, border, textCol;
        if (isActive) {
            bg = COLOR_BUTTON_ACTIVE;
            border = RGB(120, 170, 255);
            textCol = RGB(255, 255, 255);
        } else if (btn->hover) {
            bg = COLOR_BUTTON_HOVER;
            border = RGB(100, 100, 120);
            textCol = COLOR_TEXT_PRIMARY;
        } else {
            bg = COLOR_BUTTON_BG;
            border = RGB(65, 65, 78);
            textCol = COLOR_TEXT_SECONDARY;
        }

        DrawRoundedRect(hdc, &btn->rect, 8, bg, border);

        /* Button text */
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, textCol);
        SelectObject(hdc, g_hSmallFont);

        /* Check support and indicate */
        if (!GlassUI_IsEffectSupported(btn->effect)) {
            SetTextColor(hdc, RGB(80, 80, 85));
        }

        RECT textRect = btn->rect;
        textRect.top += 1;
        DrawTextW(hdc, btn->text, -1, &textRect,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}
