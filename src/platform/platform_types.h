#ifndef WORLD_SIM_PLATFORM_TYPES_H
#define WORLD_SIM_PLATFORM_TYPES_H

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#else

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <wchar.h>

typedef uint8_t BYTE;
typedef uint32_t DWORD;
typedef int32_t LONG;
typedef int64_t LONGLONG;
typedef uint32_t COLORREF;
typedef unsigned int UINT;
typedef uintptr_t UINT_PTR;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef intptr_t LRESULT;
typedef int BOOL;
typedef wchar_t WCHAR;
typedef void *HMODULE;
typedef void *FARPROC;
typedef uintptr_t ULONG_PTR;
typedef void *HWND;
typedef void (*TIMERPROC)(HWND, UINT, UINT_PTR, DWORD);
typedef struct SdlGdiContext *HDC;
typedef struct SdlGdiObject *HGDIOBJ;
typedef struct SdlGdiObject *HBRUSH;
typedef struct SdlGdiObject *HPEN;
typedef struct SdlGdiObject *HFONT;
typedef struct SdlGdiObject *HBITMAP;
typedef struct SdlGdiObject *HRGN;

typedef struct {
    int left;
    int top;
    int right;
    int bottom;
} RECT;

typedef struct {
    int x;
    int y;
} POINT;

typedef struct {
    int cx;
    int cy;
} SIZE;

typedef struct {
    DWORD BlendOp;
    DWORD BlendFlags;
    BYTE SourceConstantAlpha;
    BYTE AlphaFormat;
} BLENDFUNCTION;

typedef struct {
    DWORD biSize;
    LONG biWidth;
    LONG biHeight;
    uint16_t biPlanes;
    uint16_t biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG biXPelsPerMeter;
    LONG biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
} BITMAPINFOHEADER;

typedef struct {
    BITMAPINFOHEADER bmiHeader;
} BITMAPINFO;

typedef struct {
    uint16_t bfType;
    DWORD bfSize;
    uint16_t bfReserved1;
    uint16_t bfReserved2;
    DWORD bfOffBits;
} BITMAPFILEHEADER;

typedef struct { LONG tmHeight; } TEXTMETRICA;
typedef struct { LONG tmHeight; } TEXTMETRICW;
typedef struct { LONGLONG QuadPart; } LARGE_INTEGER;
typedef struct { UINT lbStyle; COLORREF lbColor; ULONG_PTR lbHatch; } LOGBRUSH;

static inline void SetRectEmpty(RECT *rect) {
    if (!rect) return;
    rect->left = rect->top = rect->right = rect->bottom = 0;
}

static inline int IsRectEmpty(const RECT *rect) {
    return !rect || rect->right <= rect->left || rect->bottom <= rect->top;
}

static inline BOOL IntersectRect(RECT *dst, const RECT *a, const RECT *b) {
    if (!dst || !a || !b) return 0;
    dst->left = a->left > b->left ? a->left : b->left;
    dst->top = a->top > b->top ? a->top : b->top;
    dst->right = a->right < b->right ? a->right : b->right;
    dst->bottom = a->bottom < b->bottom ? a->bottom : b->bottom;
    if (IsRectEmpty(dst)) {
        SetRectEmpty(dst);
        return 0;
    }
    return 1;
}

#define RGB(r, g, b) ((COLORREF)(((uint8_t)(r)) | ((uint32_t)((uint8_t)(g)) << 8) | ((uint32_t)((uint8_t)(b)) << 16)))
#define GetRValue(rgb) ((BYTE)((rgb) & 0xff))
#define GetGValue(rgb) ((BYTE)(((rgb) >> 8) & 0xff))
#define GetBValue(rgb) ((BYTE)(((rgb) >> 16) & 0xff))
#define TRUE 1
#define FALSE 0
#define CP_UTF8 65001
#define MAX_PATH 260
#define TRANSPARENT 1
#define OPAQUE 2
#define SRCCOPY 0x00cc0020u
#define BI_RGB 0
#define DIB_RGB_COLORS 0
#define AC_SRC_OVER 0
#define AC_SRC_ALPHA 1
#define HALFTONE 4
#define COLORONCOLOR 3
#define BS_SOLID 0
#define PS_SOLID 0
#define PS_DOT 2
#define PS_GEOMETRIC 0x00010000
#define PS_ENDCAP_ROUND 0x00000000
#define PS_ENDCAP_FLAT 0x00000200
#define PS_JOIN_ROUND 0x00000000
#define ERROR 0
#define MM_TEXT 1
#define BLACKNESS 0x00000042u
#define CLR_INVALID 0xffffffffu
#define HGDI_ERROR ((HGDIOBJ)(intptr_t)-1)
#define DC_BRUSH 18
#define DC_PEN 19
#define FW_NORMAL 400
#define FW_SEMIBOLD 600
#define FW_BOLD 700
#define DEFAULT_CHARSET 1
#define OUT_DEFAULT_PRECIS 0
#define CLIP_DEFAULT_PRECIS 0
#define DEFAULT_QUALITY 0
#define ANTIALIASED_QUALITY 4
#define CLEARTYPE_NATURAL_QUALITY 6
#define DEFAULT_PITCH 0
#define FF_SWISS 32
#define NULL_BRUSH 5
#define HOLLOW_BRUSH NULL_BRUSH
#define NULL_PEN 8
#define BLACK_PEN 7
#define BLACK_BRUSH 4
#define GRAY_BRUSH 2
#define OBJ_FONT 6
#define DEFAULT_GUI_FONT 17
#define MB_OK 0
#define MB_ICONINFORMATION 0x40
#define MB_ICONERROR 0x10
#define MB_ICONWARNING 0x30
#define VK_LBUTTON 0x01
#define DT_LEFT 0x0000
#define DT_CENTER 0x0001
#define DT_RIGHT 0x0002
#define DT_VCENTER 0x0004
#define DT_SINGLELINE 0x0020
#define DT_WORDBREAK 0x0010
#define DT_TOP 0x0000
#define DT_BOTTOM 0x0008
#define DT_CALCRECT 0x0400
#define DT_END_ELLIPSIS 0x8000
#define DT_NOPREFIX 0x0800
#ifndef min
#define min(a, b) ((a) < (b) ? (a) : (b))
#endif
#ifndef max
#define max(a, b) ((a) > (b) ? (a) : (b))
#endif

static inline DWORD GetTickCount(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (DWORD)((uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u);
}

static inline uint64_t GetTickCount64(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static inline BOOL QueryPerformanceCounter(LARGE_INTEGER *counter) {
    struct timespec ts;
    if (!counter) return FALSE;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    counter->QuadPart = (LONGLONG)ts.tv_sec * 1000000000LL + (LONGLONG)ts.tv_nsec;
    return TRUE;
}

static inline BOOL QueryPerformanceFrequency(LARGE_INTEGER *frequency) {
    if (!frequency) return FALSE;
    frequency->QuadPart = 1000000000LL;
    return TRUE;
}

static inline void OutputDebugStringA(const char *text) {
    if (text) fputs(text, stderr);
}

static inline int lstrlenW(const WCHAR *text) {
    return text ? (int)wcslen(text) : 0;
}

static inline char *lstrcpynA(char *dst, const char *src, int dst_len) {
    if (!dst || dst_len <= 0) return dst;
    if (!src) src = "";
    strncpy(dst, src, (size_t)dst_len - 1u);
    dst[dst_len - 1] = '\0';
    return dst;
}

int InflateRect(RECT *rect, int dx, int dy);
HBRUSH CreateSolidBrush(COLORREF color);
HPEN CreatePen(int style, int width, COLORREF color);
static inline HPEN ExtCreatePen(DWORD style, DWORD width, const LOGBRUSH *brush,
                                DWORD style_count, const DWORD *styles) {
    (void)style_count;
    (void)styles;
    return CreatePen((int)style, (int)width, brush ? brush->lbColor : RGB(0, 0, 0));
}
HFONT CreateFontW(int height, int width, int escapement, int orientation, int weight,
                  BOOL italic, BOOL underline, BOOL strikeout, DWORD charset,
                  DWORD out_precision, DWORD clip_precision, DWORD quality,
                  DWORD pitch_and_family, const WCHAR *face_name);
HDC CreateCompatibleDC(HDC hdc);
HBITMAP CreateCompatibleBitmap(HDC hdc, int width, int height);
HBITMAP CreateDIBSection(HDC hdc, const BITMAPINFO *info, UINT usage,
                         void **bits, void *section, DWORD offset);
HRGN CreateRectRgn(int left, int top, int right, int bottom);
HGDIOBJ SelectObject(HDC hdc, HGDIOBJ object);
HGDIOBJ GetStockObject(int object_id);
int DeleteObject(HGDIOBJ object);
int DeleteDC(HDC hdc);
int FillRect(HDC hdc, const RECT *rect, HBRUSH brush);
int FrameRect(HDC hdc, const RECT *rect, HBRUSH brush);
int SetBkMode(HDC hdc, int mode);
COLORREF SetTextColor(HDC hdc, COLORREF color);
int TextOutW(HDC hdc, int x, int y, const WCHAR *text, int len);
int DrawTextW(HDC hdc, const WCHAR *text, int len, RECT *rect, UINT format);
int DrawTextA(HDC hdc, const char *text, int len, RECT *rect, UINT format);
int GetTextExtentPoint32W(HDC hdc, const WCHAR *text, int len, SIZE *size);
BOOL GetTextMetricsA(HDC hdc, TEXTMETRICA *metrics);
BOOL GetTextMetricsW(HDC hdc, TEXTMETRICW *metrics);
HGDIOBJ GetCurrentObject(HDC hdc, UINT object_type);
int MultiByteToWideChar(UINT code_page, DWORD flags, const char *src, int src_len,
                        WCHAR *dst, int dst_len);
int BitBlt(HDC dst, int x, int y, int width, int height, HDC src, int sx, int sy, DWORD rop);
int StretchBlt(HDC dst, int x, int y, int width, int height, HDC src,
               int sx, int sy, int sw, int sh, DWORD rop);
int TransparentBlt(HDC dst, int x, int y, int width, int height, HDC src,
                   int sx, int sy, int sw, int sh, COLORREF transparent);
int AlphaBlend(HDC dst, int x, int y, int width, int height, HDC src,
               int sx, int sy, int sw, int sh, BLENDFUNCTION blend);
int SaveDC(HDC hdc);
int RestoreDC(HDC hdc, int saved);
int IntersectClipRect(HDC hdc, int left, int top, int right, int bottom);
static inline int ExcludeClipRect(HDC hdc, int left, int top, int right, int bottom) {
    (void)hdc;
    (void)left;
    (void)top;
    (void)right;
    (void)bottom;
    return 1;
}
int SelectClipRgn(HDC hdc, HRGN region);
int SetStretchBltMode(HDC hdc, int mode);
static inline int SetMapMode(HDC hdc, int mode) { (void)hdc; return mode; }
static inline BOOL SetWindowOrgEx(HDC hdc, int x, int y, POINT *old_point) {
    (void)hdc;
    if (old_point) *old_point = (POINT){0, 0};
    (void)x;
    (void)y;
    return TRUE;
}
static inline BOOL SetViewportOrgEx(HDC hdc, int x, int y, POINT *old_point) {
    (void)hdc;
    if (old_point) *old_point = (POINT){0, 0};
    (void)x;
    (void)y;
    return TRUE;
}
int SetBrushOrgEx(HDC hdc, int x, int y, void *point);
COLORREF GetDCBrushColor(HDC hdc);
COLORREF SetDCBrushColor(HDC hdc, COLORREF color);
COLORREF SetDCPenColor(HDC hdc, COLORREF color);
int MoveToEx(HDC hdc, int x, int y, POINT *old_point);
int LineTo(HDC hdc, int x, int y);
int Polyline(HDC hdc, const POINT *points, int count);
int Polygon(HDC hdc, const POINT *points, int count);
int Arc(HDC hdc, int left, int top, int right, int bottom,
        int start_x, int start_y, int end_x, int end_y);
static inline int Pie(HDC hdc, int left, int top, int right, int bottom,
                      int start_x, int start_y, int end_x, int end_y) {
    return Arc(hdc, left, top, right, bottom, start_x, start_y, end_x, end_y);
}
int Rectangle(HDC hdc, int left, int top, int right, int bottom);
int RoundRect(HDC hdc, int left, int top, int right, int bottom, int ellipse_w, int ellipse_h);
int Ellipse(HDC hdc, int left, int top, int right, int bottom);
int OffsetRect(RECT *rect, int dx, int dy);
BOOL InvalidateRect(HWND hwnd, const RECT *rect, BOOL erase);
BOOL UpdateWindow(HWND hwnd);
BOOL GetClientRect(HWND hwnd, RECT *rect);
HDC GetDC(HWND hwnd);
int ReleaseDC(HWND hwnd, HDC hdc);
HWND SetCapture(HWND hwnd);
HWND GetCapture(void);
BOOL ReleaseCapture(void);
int MessageBoxW(HWND hwnd, const WCHAR *text, const WCHAR *title, UINT flags);
BOOL MessageBeep(UINT type);
UINT_PTR SetTimer(HWND hwnd, UINT_PTR timer_id, UINT elapsed_ms, TIMERPROC callback);
BOOL KillTimer(HWND hwnd, UINT_PTR timer_id);
BOOL GdiFlush(void);
int PatBlt(HDC hdc, int x, int y, int width, int height, DWORD rop);
int SetTextCharacterExtra(HDC hdc, int extra);
BOOL SetPixelV(HDC hdc, int x, int y, COLORREF color);
short GetKeyState(int key);
static inline BOOL GetCursorPos(POINT *point) {
    if (point) *point = (POINT){0, 0};
    return FALSE;
}
static inline BOOL ScreenToClient(HWND hwnd, POINT *point) {
    (void)hwnd;
    (void)point;
    return TRUE;
}

#endif

#endif
