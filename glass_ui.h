/*
 * glass_ui.h - Windows Modern UI Effects Module
 *
 * Provides acrylic, mica, blur, transparency, and frosted glass effects
 * for Windows applications using DWM and composition APIs.
 *
 * Supported effects by Windows version:
 *   Win7+   : Blur (DwmEnableBlurBehindWindow), Transparency, Frosted Glass
 *   Win10   : Acrylic (build 17134+), Dark Mode (build 17763+)
 *   Win11   : Mica (build 22000+), Mica Alt (build 22621+)
 *
 * Build:  gcc -c glass_ui.c -o glass_ui.o
 *         cl /c glass_ui.c
 *
 * Link:   -ldwmapi -lgdi32 -luser32
 */

#ifndef GLASS_UI_H
#define GLASS_UI_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Types ---- */

typedef enum _GLASS_EFFECT {
    GLASS_EFFECT_NONE = 0,       /* Remove all effects, opaque window      */
    GLASS_EFFECT_BLUR,           /* Classic DWM blur-behind                */
    GLASS_EFFECT_ACRYLIC,        /* Win10 acrylic (strong blur + noise)    */
    GLASS_EFFECT_ACRYLIC_THIN,   /* Win10 thin acrylic (subtle blur)       */
    GLASS_EFFECT_MICA,           /* Win11 Mica (desktop wallpaper tinted)  */
    GLASS_EFFECT_MICA_ALT,       /* Win11 Mica Alt (stronger tint)         */
    GLASS_EFFECT_TRANSPARENT,    /* Simple alpha transparency              */
    GLASS_EFFECT_FROSTED,        /* Custom frosted glass (layered window)  */
} GLASS_EFFECT;

/* Bitmask of supported effects returned by GlassUI_GetSupportedEffects() */
#define GLASS_SUPPORT_BLUR            (1 << GLASS_EFFECT_BLUR)
#define GLASS_SUPPORT_ACRYLIC         (1 << GLASS_EFFECT_ACRYLIC)
#define GLASS_SUPPORT_ACRYLIC_THIN    (1 << GLASS_EFFECT_ACRYLIC_THIN)
#define GLASS_SUPPORT_MICA            (1 << GLASS_EFFECT_MICA)
#define GLASS_SUPPORT_MICA_ALT        (1 << GLASS_EFFECT_MICA_ALT)
#define GLASS_SUPPORT_TRANSPARENT     (1 << GLASS_EFFECT_TRANSPARENT)
#define GLASS_SUPPORT_FROSTED         (1 << GLASS_EFFECT_FROSTED)

/* ---- Lifecycle ---- */

/* Initialize the glass UI system. Call once at startup. Returns TRUE on success. */
BOOL GlassUI_Initialize(void);

/* Release resources. Call once at shutdown. */
void GlassUI_Cleanup(void);

/* ---- Effects ---- */

/* Apply a glass effect to the target window.
 * For acrylic/mica effects, the window's background brush should be
 * a color with alpha (e.g., RGB(32,32,32) with the high byte as alpha).
 * Returns TRUE on success. */
BOOL GlassUI_ApplyEffect(HWND hWnd, GLASS_EFFECT effect);

/* Get the effect currently applied to a window. */
GLASS_EFFECT GlassUI_GetEffect(HWND hWnd);

/* Set the tint/color for the current effect.
 * r,g,b: 0-255, a: 0-255 (alpha, 0 = fully transparent). */
BOOL GlassUI_SetTint(HWND hWnd, BYTE r, BYTE g, BYTE b, BYTE a);

/* ---- Window Attributes ---- */

/* Enable or disable immersive dark mode for the target window (Win10 1809+).
 * This affects the title bar and system context menus. */
BOOL GlassUI_SetDarkMode(HWND hWnd, BOOL enable);

/* Extend the glass frame into the client area by the given margins.
 * Pass 0 for all margins to reset. This lets the title-bar glass effect
 * bleed into the client area. */
BOOL GlassUI_ExtendFrame(HWND hWnd, int left, int top, int right, int bottom);

/* Enable or disable rounded corners (Win11 only). */
BOOL GlassUI_EnableRoundedCorners(HWND hWnd, BOOL enable);

/* ---- Queries ---- */

/* Return a bitmask of GLASS_SUPPORT_* flags indicating which effects are
 * available on the current system. Call after GlassUI_Initialize(). */
DWORD GlassUI_GetSupportedEffects(void);

/* Check if a specific effect is supported on the current system. */
BOOL GlassUI_IsEffectSupported(GLASS_EFFECT effect);

/* Return a human-readable name for an effect. */
const char *GlassUI_GetEffectName(GLASS_EFFECT effect);

#ifdef __cplusplus
}
#endif

#endif /* GLASS_UI_H */
