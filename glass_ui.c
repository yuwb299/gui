/*
 * glass_ui.c - Windows Modern UI Effects Implementation
 *
 * Uses DWM composition APIs, undocumented SetWindowCompositionAttribute
 * for acrylic, and DwmSetWindowAttribute for Mica/dark-mode/rounded-corners.
 */

#include "glass_ui.h"
#include <dwmapi.h>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

/* ======================================================================
 * Internal constants (not in public SDK headers)
 * ====================================================================== */

/* Accent states for SetWindowCompositionAttribute (undocumented) */
#define ACCENT_ENABLE_GRADIENT             1
#define ACCENT_ENABLE_TRANSPARENTGRADIENT  2
#define ACCENT_ENABLE_BLURBEHIND           3
#define ACCENT_ENABLE_ACRYLICBLURBEHIND    4
#define ACCENT_ENABLE_HOSTBACKDROP         5
#define ACCENT_INVALID_STATE               0

/* Accent flags */
#define ACCENT_FLAG_DRAW_LEFT_BORDER   0x20
#define ACCENT_FLAG_DRAW_TOP_BORDER    0x40
#define ACCENT_FLAG_DRAW_RIGHT_BORDER  0x80
#define ACCENT_FLAG_DRAW_BOTTOM_BORDER 0x100
#define ACCENT_FLAG_DRAW_ALL_BORDERS   (ACCENT_FLAG_DRAW_LEFT_BORDER  | \
                                        ACCENT_FLAG_DRAW_TOP_BORDER   | \
                                        ACCENT_FLAG_DRAW_RIGHT_BORDER | \
                                        ACCENT_FLAG_DRAW_BOTTOM_BORDER)

/* DWM window attributes (may not be present in older SDKs) */
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE    20
#endif

#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE        38
#endif

#ifndef DWMWA_MICA
#define DWMWA_MICA                       1029
#endif

#ifndef DWMWA_CORNER_PREFERENCE
#define DWMWA_CORNER_PREFERENCE          33
#endif

#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR               34
#endif

#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR              35
#endif

#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR                 36
#endif

/* Corner preference values */
#define DWMWCP_DEFAULT     0
#define DWMWCP_DONOTROUND  1
#define DWMWCP_ROUND       2
#define DWMWCP_ROUNDSMALL  3

/* System backdrop types for DWMWA_SYSTEMBACKDROP_TYPE */
#define DWM_SBT_NONE            0
#define DWM_SBT_DISABLE         1
#define DWM_SBT_MAINWINDOW      2  /* Mica               */
#define DWM_SBT_TRANSIENTWINDOW 3  /* Acrylic (system)   */
#define DWM_SBT_TABBEDWINDOW    4  /* Mica Alt / Tabbed  */

/* ======================================================================
 * Internal types
 * ====================================================================== */

typedef struct _ACCENT_POLICY {
    DWORD AccentState;
    DWORD AccentFlags;
    DWORD GradientColor;   /* ABGR format: 0xAABBGGRR */
    DWORD AnimationId;
} ACCENT_POLICY;

typedef struct _WINCOMPATTRDATA {
    DWORD  Attribute;       /* WCA_ACCENT_POLICY = 19 */
    PVOID  Data;
    ULONG  DataSize;
} WINCOMPATTRDATA;

/* Known window composition attributes */
#define WCA_ACCENT_POLICY 19

typedef BOOL (WINAPI *fnSetWindowCompositionAttribute)(HWND, WINCOMPATTRDATA *);
typedef BOOL (WINAPI *fnGetWindowCompositionAttribute)(HWND, WINCOMPATTRDATA *);

/* ======================================================================
 * Internal state
 * ====================================================================== */

static fnSetWindowCompositionAttribute  pSetWindowCompositionAttribute = NULL;
static fnGetWindowCompositionAttribute  pGetWindowCompositionAttribute = NULL;

static DWORD  g_BuildNumber  = 0;
static BOOL   g_IsWin11      = FALSE;
static DWORD  g_Supported    = 0;

/* Per-window effect tracking: stored via SetProp */
#define PROP_EFFECT  "GlassUI_Effect"
#define PROP_TINT    "GlassUI_Tint"

/* Frosted glass state */
typedef struct _FROSTED_STATE {
    HBITMAP hBitmap;
    SIZE    size;
    BYTE    tintR, tintG, tintB, tintA;
} FROSTED_STATE;

#define PROP_FROSTED "GlassUI_Frosted"

/* ======================================================================
 * Helpers
 * ====================================================================== */

static DWORD GetWindowsBuildNumber(void)
{
    /* Use RtlGetVersion via ntdll to avoid GetVersionEx lies */
    HMODULE hNtDll = GetModuleHandleW(L"ntdll.dll");
    if (!hNtDll) return 0;

    typedef LONG (WINAPI *fnRtlGetVersion)(PRTL_OSVERSIONINFOW);
    fnRtlGetVersion pRtlGetVersion =
        (fnRtlGetVersion)GetProcAddress(hNtDll, "RtlGetVersion");
    if (!pRtlGetVersion) return 0;

    RTL_OSVERSIONINFOW osvi = {0};
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    if (pRtlGetVersion(&osvi) != 0) return 0;

    g_IsWin11 = (osvi.dwMajorVersion >= 10 && osvi.dwBuildNumber >= 22000);
    return osvi.dwBuildNumber;
}

static void ClearAccent(HWND hWnd)
{
    if (!pSetWindowCompositionAttribute) return;

    ACCENT_POLICY accent = {0};
    accent.AccentState = ACCENT_INVALID_STATE;

    WINCOMPATTRDATA data = {0};
    data.Attribute = WCA_ACCENT_POLICY;
    data.Data = &accent;
    data.DataSize = sizeof(accent);

    pSetWindowCompositionAttribute(hWnd, &data);
}

static void ClearDwmBackdrop(HWND hWnd)
{
    /* Reset DWM backdrop to none */
    DWORD backdrop = DWM_SBT_NONE;
    DwmSetWindowAttribute(hWnd, DWMWA_SYSTEMBACKDROP_TYPE,
                          &backdrop, sizeof(backdrop));
    /* Also reset older MICA attribute */
    BOOL micaFalse = FALSE;
    DwmSetWindowAttribute(hWnd, DWMWA_MICA, &micaFalse, sizeof(micaFalse));

    /* Disable blur behind */
    DWM_BLURBEHIND bb = {0};
    bb.dwFlags = DWM_BB_ENABLE;
    bb.fEnable = FALSE;
    DwmEnableBlurBehindWindow(hWnd, &bb);
}

static COLORREF RgbaToAbgr(BYTE r, BYTE g, BYTE b, BYTE a)
{
    return ((DWORD)a << 24) | ((DWORD)b << 16) | ((DWORD)g << 8) | (DWORD)r;
}

/* ======================================================================
 * Public API
 * ====================================================================== */

BOOL GlassUI_Initialize(void)
{
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (hUser32) {
        pSetWindowCompositionAttribute =
            (fnSetWindowCompositionAttribute)
            GetProcAddress(hUser32, "SetWindowCompositionAttribute");
        /* GetWindowCompositionAttribute is available Win10 1803+ */
        pGetWindowCompositionAttribute =
            (fnGetWindowCompositionAttribute)
            GetProcAddress(hUser32, "GetWindowCompositionAttribute");
    }

    g_BuildNumber = GetWindowsBuildNumber();

    /* Determine which effects are available */
    g_Supported = GLASS_SUPPORT_BLUR | GLASS_SUPPORT_TRANSPARENT |
                  GLASS_SUPPORT_FROSTED;

    if (g_BuildNumber >= 17134) {
        /* Win10 1803+: acrylic via SetWindowCompositionAttribute */
        g_Supported |= GLASS_SUPPORT_ACRYLIC | GLASS_SUPPORT_ACRYLIC_THIN;
    }

    if (g_BuildNumber >= 22000) {
        /* Win11 21H2: Mica */
        g_Supported |= GLASS_SUPPORT_MICA;
    }

    if (g_BuildNumber >= 22621) {
        /* Win11 22H2: Mica Alt */
        g_Supported |= GLASS_SUPPORT_MICA_ALT;
    }

    return TRUE;
}

void GlassUI_Cleanup(void)
{
    pSetWindowCompositionAttribute = NULL;
    pGetWindowCompositionAttribute = NULL;
    g_BuildNumber = 0;
    g_Supported = 0;
    g_IsWin11 = FALSE;
}

BOOL GlassUI_ApplyEffect(HWND hWnd, GLASS_EFFECT effect)
{
    if (!hWnd || !IsWindow(hWnd)) return FALSE;

    /* Clear all existing effects first */
    ClearAccent(hWnd);
    ClearDwmBackdrop(hWnd);

    /* Remove layered style unless we're setting it below */
    LONG_PTR exStyle = GetWindowLongPtr(hWnd, GWL_EXSTYLE);
    if (exStyle & WS_EX_LAYERED) {
        SetWindowLongPtr(hWnd, GWL_EXSTYLE, exStyle & ~WS_EX_LAYERED);
    }

    BOOL result = TRUE;

    switch (effect) {
    case GLASS_EFFECT_NONE:
        /* Already cleared above */
        break;

    case GLASS_EFFECT_BLUR: {
        DWM_BLURBEHIND bb = {0};
        bb.dwFlags = DWM_BB_ENABLE | DWM_BB_TRANSITIONONMAXIMIZED;
        bb.fEnable = TRUE;
        bb.fTransitionOnMaximized = TRUE;
        result = SUCCEEDED(DwmEnableBlurBehindWindow(hWnd, &bb));
        break;
    }

    case GLASS_EFFECT_ACRYLIC: {
        if (!pSetWindowCompositionAttribute) return FALSE;
        ACCENT_POLICY accent = {0};
        accent.AccentState  = ACCENT_ENABLE_ACRYLICBLURBEHIND;
        accent.AccentFlags  = ACCENT_FLAG_DRAW_ALL_BORDERS;
        accent.GradientColor = RgbaToAbgr(32, 32, 32, 200);
        WINCOMPATTRDATA data = {0};
        data.Attribute = WCA_ACCENT_POLICY;
        data.Data = &accent;
        data.DataSize = sizeof(accent);
        result = pSetWindowCompositionAttribute(hWnd, &data);
        break;
    }

    case GLASS_EFFECT_ACRYLIC_THIN: {
        if (!pSetWindowCompositionAttribute) return FALSE;
        ACCENT_POLICY accent = {0};
        accent.AccentState  = ACCENT_ENABLE_ACRYLICBLURBEHIND;
        accent.AccentFlags  = 0; /* thinner borders */
        accent.GradientColor = RgbaToAbgr(32, 32, 32, 120);
        WINCOMPATTRDATA data = {0};
        data.Attribute = WCA_ACCENT_POLICY;
        data.Data = &accent;
        data.DataSize = sizeof(accent);
        result = pSetWindowCompositionAttribute(hWnd, &data);
        break;
    }

    case GLASS_EFFECT_MICA: {
        DWORD backdrop = DWM_SBT_MAINWINDOW;
        HRESULT hr = DwmSetWindowAttribute(hWnd, DWMWA_SYSTEMBACKDROP_TYPE,
                                           &backdrop, sizeof(backdrop));
        /* Fallback: use older DWMWA_MICA attribute */
        if (FAILED(hr)) {
            BOOL micaTrue = TRUE;
            hr = DwmSetWindowAttribute(hWnd, DWMWA_MICA,
                                       &micaTrue, sizeof(micaTrue));
        }
        result = SUCCEEDED(hr);
        break;
    }

    case GLASS_EFFECT_MICA_ALT: {
        DWORD backdrop = DWM_SBT_TABBEDWINDOW;
        HRESULT hr = DwmSetWindowAttribute(hWnd, DWMWA_SYSTEMBACKDROP_TYPE,
                                           &backdrop, sizeof(backdrop));
        result = SUCCEEDED(hr);
        break;
    }

    case GLASS_EFFECT_TRANSPARENT: {
        SetWindowLongPtr(hWnd, GWL_EXSTYLE,
                         exStyle | WS_EX_LAYERED);
        SetLayeredWindowAttributes(hWnd, 0, 200, LWA_ALPHA);
        result = TRUE;
        break;
    }

    case GLASS_EFFECT_FROSTED: {
        /* Frosted glass uses a layered window with a custom blur pass.
         * The actual blur is applied in the WM_PAINT handler; the window
         * must be created with WS_EX_LAYERED and call
         * SetLayeredWindowAttributes(hWnd, 0, 240, LWA_ALPHA)
         * OR use UpdateLayeredWindow with a pre-blurred bitmap.
         *
         * For this implementation we set up the layered style and
         * let the caller handle WM_PAINT with the helper below.
         */
        SetWindowLongPtr(hWnd, GWL_EXSTYLE, exStyle | WS_EX_LAYERED);
        SetLayeredWindowAttributes(hWnd, 0, 220, LWA_ALPHA);
        result = TRUE;
        break;
    }
    }

    /* Track the effect on the window */
    if (result) {
        SetPropA(hWnd, PROP_EFFECT, (HANDLE)(UINT_PTR)(effect + 1));
    }

    return result;
}

GLASS_EFFECT GlassUI_GetEffect(HWND hWnd)
{
    if (!hWnd) return GLASS_EFFECT_NONE;
    HANDLE prop = GetPropA(hWnd, PROP_EFFECT);
    if (!prop) return GLASS_EFFECT_NONE;
    return (GLASS_EFFECT)((UINT_PTR)prop - 1);
}

BOOL GlassUI_SetTint(HWND hWnd, BYTE r, BYTE g, BYTE b, BYTE a)
{
    if (!hWnd || !IsWindow(hWnd)) return FALSE;
    if (!pSetWindowCompositionAttribute) return FALSE;

    GLASS_EFFECT eff = GlassUI_GetEffect(hWnd);
    if (eff != GLASS_EFFECT_ACRYLIC && eff != GLASS_EFFECT_ACRYLIC_THIN) {
        /* Tint only applies to acrylic effects */
        return FALSE;
    }

    ACCENT_POLICY accent = {0};
    accent.AccentState  = ACCENT_ENABLE_ACRYLICBLURBEHIND;
    accent.AccentFlags  = (eff == GLASS_EFFECT_ACRYLIC_THIN) ? 0
                         : ACCENT_FLAG_DRAW_ALL_BORDERS;
    accent.GradientColor = RgbaToAbgr(r, g, b, a);

    WINCOMPATTRDATA data = {0};
    data.Attribute = WCA_ACCENT_POLICY;
    data.Data = &accent;
    data.DataSize = sizeof(accent);

    return pSetWindowCompositionAttribute(hWnd, &data);
}

BOOL GlassUI_SetDarkMode(HWND hWnd, BOOL enable)
{
    if (g_BuildNumber < 17763) return FALSE; /* Win10 1809+ */

    BOOL value = enable;
    HRESULT hr = DwmSetWindowAttribute(hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE,
                                       &value, sizeof(value));
    if (FAILED(hr)) return FALSE;

    /* Force a repaint of the non-client area */
    SetWindowPos(hWnd, NULL, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                 SWP_NOACTIVATE | SWP_FRAMECHANGED);
    return TRUE;
}

BOOL GlassUI_ExtendFrame(HWND hWnd, int left, int top, int right, int bottom)
{
    MARGINS margins = {left, right, top, bottom};
    HRESULT hr = DwmExtendFrameIntoClientArea(hWnd, &margins);
    return SUCCEEDED(hr);
}

BOOL GlassUI_EnableRoundedCorners(HWND hWnd, BOOL enable)
{
    if (g_BuildNumber < 22000) return FALSE; /* Win11 only */

    DWORD corner = enable ? DWMWCP_ROUND : DWMWCP_DONOTROUND;
    HRESULT hr = DwmSetWindowAttribute(hWnd, DWMWA_CORNER_PREFERENCE,
                                       &corner, sizeof(corner));
    return SUCCEEDED(hr);
}

DWORD GlassUI_GetSupportedEffects(void)
{
    return g_Supported;
}

BOOL GlassUI_IsEffectSupported(GLASS_EFFECT effect)
{
    if (effect == GLASS_EFFECT_NONE) return TRUE;
    if (effect > GLASS_EFFECT_FROSTED) return FALSE;
    return (g_Supported & (1 << effect)) != 0;
}

const char *GlassUI_GetEffectName(GLASS_EFFECT effect)
{
    switch (effect) {
    case GLASS_EFFECT_NONE:          return "None";
    case GLASS_EFFECT_BLUR:          return "Blur (DWM)";
    case GLASS_EFFECT_ACRYLIC:       return "Acrylic";
    case GLASS_EFFECT_ACRYLIC_THIN:  return "Acrylic Thin";
    case GLASS_EFFECT_MICA:          return "Mica";
    case GLASS_EFFECT_MICA_ALT:      return "Mica Alt";
    case GLASS_EFFECT_TRANSPARENT:   return "Transparent";
    case GLASS_EFFECT_FROSTED:       return "Frosted Glass";
    default:                         return "Unknown";
    }
}

/* ======================================================================
 * Frosted Glass Helper
 *
 * Captures the screen behind the window, applies a fast box blur,
 * and returns an HBITMAP the caller can use with UpdateLayeredWindow.
 * Caller must DeleteObject the returned bitmap.
 * ====================================================================== */

HBITMAP GlassUI_CreateFrostedBackground(HWND hWnd, int blurRadius,
                                        BYTE tintR, BYTE tintG, BYTE tintB)
{
    if (!hWnd || blurRadius < 1) return NULL;

    RECT rc;
    GetWindowRect(hWnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return NULL;

    /* Capture screen behind the window */
    HDC hdcScreen = GetDC(NULL);
    HDC hdcCapture = CreateCompatibleDC(hdcScreen);
    HBITMAP hBmpCapture = CreateCompatibleBitmap(hdcScreen, w, h);
    HBITMAP hBmpOld = (HBITMAP)SelectObject(hdcCapture, hBmpCapture);

    BitBlt(hdcCapture, 0, 0, w, h, hdcScreen, rc.left, rc.top, SRCCOPY);

    /* Box blur: average over a (2*radius+1) x (2*radius+1) kernel.
     * Separable implementation: horizontal pass, then vertical pass. */
    int r = blurRadius;

    /* Get pixel data */
    BITMAPINFO bmi = {0};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;   /* top-down */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    int rowBytes = ((w * 32 + 31) / 32) * 4;
    BYTE *pixels = (BYTE *)malloc(rowBytes * h);
    if (!pixels) {
        SelectObject(hdcCapture, hBmpOld);
        DeleteObject(hBmpCapture);
        DeleteDC(hdcCapture);
        ReleaseDC(NULL, hdcScreen);
        return NULL;
    }

    GetDIBits(hdcCapture, hBmpCapture, 0, h, pixels, &bmi, DIB_RGB_COLORS);

    /* Temporary buffer for intermediate result */
    BYTE *temp = (BYTE *)malloc(rowBytes * h);
    if (!temp) {
        free(pixels);
        SelectObject(hdcCapture, hBmpOld);
        DeleteObject(hBmpCapture);
        DeleteDC(hdcCapture);
        ReleaseDC(NULL, hdcScreen);
        return NULL;
    }

    int x, y, kx, ky, sumB, sumG, sumR, count, px, py;

    /* Horizontal blur pass */
    for (y = 0; y < h; y++) {
        BYTE *srcRow = pixels + y * rowBytes;
        BYTE *dstRow = temp + y * rowBytes;
        for (x = 0; x < w; x++) {
            sumB = sumG = sumR = count = 0;
            for (kx = -r; kx <= r; kx++) {
                px = x + kx;
                if (px < 0) px = 0;
                if (px >= w) px = w - 1;
                BYTE *sp = srcRow + px * 4;
                sumB += sp[0]; sumG += sp[1]; sumR += sp[2];
                count++;
            }
            BYTE *dp = dstRow + x * 4;
            dp[0] = (BYTE)(sumB / count);
            dp[1] = (BYTE)(sumG / count);
            dp[2] = (BYTE)(sumR / count);
            dp[3] = 255;  /* opaque for now, alpha applied on blend */
        }
    }

    /* Vertical blur pass + tint blend back into pixels */
    for (y = 0; y < h; y++) {
        BYTE *dstRow = pixels + y * rowBytes;
        for (x = 0; x < w; x++) {
            sumB = sumG = sumR = count = 0;
            for (ky = -r; ky <= r; ky++) {
                py = y + ky;
                if (py < 0) py = 0;
                if (py >= h) py = h - 1;
                BYTE *sp = temp + py * rowBytes + x * 4;
                sumB += sp[0]; sumG += sp[1]; sumR += sp[2];
                count++;
            }
            BYTE *dp = dstRow + x * 4;
            /* Blend blurred background with tint color */
            dp[0] = (BYTE)((sumB / count) * (255 - tintR) / 255 + tintR * tintR / 255);
            dp[1] = (BYTE)((sumG / count) * (255 - tintG) / 255 + tintG * tintG / 255);
            dp[2] = (BYTE)((sumR / count) * (255 - tintB) / 255 + tintB * tintB / 255);
            dp[3] = 255;
        }
    }

    free(temp);

    /* Create the result bitmap */
    HBITMAP hResult = CreateCompatibleBitmap(hdcScreen, w, h);
    SetDIBits(hdcCapture, hResult, 0, h, pixels, &bmi, DIB_RGB_COLORS);

    free(pixels);
    SelectObject(hdcCapture, hBmpOld);
    DeleteObject(hBmpCapture);
    DeleteDC(hdcCapture);
    ReleaseDC(NULL, hdcScreen);

    return hResult;
}
