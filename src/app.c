/*
 * app.c — C言語ラボ のフォーム (Win32 API だけで作るウィンドウ)
 *
 *  ┌────────┬──────────────────────────────┐
 *  │レッスン│ タイトル / 解説                                  │
 *  │ 一覧   │ 入力欄 [実行 F5] [既定値]                         │
 *  │        │ コード            │ 実行結果                     │
 *  │        │ メモリマップ (1 マス = 1 バイト)                  │
 *  └────────┴──────────────────────────────┘
 *
 * コマンドライン:
 *   CLangLab.exe                         通常起動
 *   CLangLab.exe --lesson ptr            指定レッスンを開いて起動
 *   CLangLab.exe --shot all <フォルダ>    全レッスンを実行して BMP に保存し終了
 *   CLangLab.exe --shot ptr <フォルダ>    1 レッスンだけ保存
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "lessons.h"
#include "bmp.h"

/* ---- コントロール ID ---- */
enum {
    IDC_LIST = 100, IDC_TITLE, IDC_EXPLAIN, IDC_PARAM_LABEL, IDC_PARAM, IDC_RUN, IDC_RESET,
    IDC_CODE_LABEL, IDC_OUT_LABEL, IDC_CODE, IDC_OUT, IDC_MAP, IDC_STATUS,
    IDM_SAVE_BMP = 200, IDM_EXIT, IDM_RUN, IDM_PREV, IDM_NEXT, IDM_ABOUT,
};
#define TIMER_STATUS 1

/* ---- 色 ---- */
#define RGB_CODE_BG  RGB(0xF5, 0xF7, 0xFA)
#define RGB_OUT_BG   RGB(0x1E, 0x1E, 0x1E)
#define RGB_OUT_FG   RGB(0xD4, 0xD4, 0xD4)
#define RGB_TITLE    RGB(0x1F, 0x3A, 0x6E)
#define RGB_WINDOW   RGB(0xFF, 0xFF, 0xFF)

static const COLORREF kCellFill[CELL_KIND_COUNT] = {
    RGB(0xCD, 0xE8, 0xC8),  /* DATA  緑 */
    RGB(0xE4, 0xE4, 0xE4),  /* PAD   灰 */
    RGB(0xF6, 0xC4, 0xC4),  /* NUL   赤 */
    RGB(0xCB, 0xDD, 0xF7),  /* PTR   青 */
    RGB(0xFB, 0xE6, 0xB0),  /* ALT   黄 */
    RGB(0xFF, 0xB0, 0x66),  /* WARN  橙 */
};
static const COLORREF kCellLine[CELL_KIND_COUNT] = {
    RGB(0x3A, 0x7D, 0x32), RGB(0x9A, 0x9A, 0x9A), RGB(0xB0, 0x30, 0x30),
    RGB(0x2E, 0x5C, 0xA8), RGB(0xA8, 0x7A, 0x10), RGB(0xC0, 0x50, 0x00),
};
static const wchar_t *const kCellName[CELL_KIND_COUNT] = {
    L"値", L"隙間・未使用", L"終端 \\0", L"ポインタ", L"値(別の要素)", L"壊れた・注意",
};

/* ---- 状態 ---- */
typedef struct {
    HWND wnd, list, title, explain, param_label, param, run, reset;
    HWND code_label, out_label, code, out, map, status;
    HFONT f_ui, f_title, f_mono, f_small, f_cell;
    HBRUSH br_code, br_out, br_window;
    HACCEL accel;
    int dpi;
    int current;
    Out result;   /* レッスンの実行結果 */
} App;

static App g;

static int S(int px) { return MulDiv(px, g.dpi, 96); }

/* ------------------------------------------------------------------ */
/* 文字コード変換: レッスンは UTF-8、Win32 (W 版 API) は UTF-16          */
/* ------------------------------------------------------------------ */
static wchar_t *utf8_to_wide_crlf(const char *s)
{
    if (!s) s = "";
    /* 先に \n → \r\n に置き換える (エディットコントロールは \r\n でないと改行しない) */
    size_t n = strlen(s), lf = 0;
    for (size_t i = 0; i < n; i++) if (s[i] == '\n' && (i == 0 || s[i - 1] != '\r')) lf++;
    char *tmp = malloc(n + lf + 1);
    if (!tmp) return NULL;
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\n' && (i == 0 || s[i - 1] != '\r')) tmp[k++] = '\r';
        tmp[k++] = s[i];
    }
    tmp[k] = '\0';

    int wn = MultiByteToWideChar(CP_UTF8, 0, tmp, -1, NULL, 0);
    wchar_t *w = wn > 0 ? malloc((size_t)wn * sizeof *w) : NULL;
    if (w) MultiByteToWideChar(CP_UTF8, 0, tmp, -1, w, wn);
    free(tmp);
    return w;
}

static char *wide_to_utf8(const wchar_t *w)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *s = n > 0 ? malloc((size_t)n) : NULL;
    if (s) WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    return s;
}

static void set_text_utf8(HWND h, const char *s)
{
    wchar_t *w = utf8_to_wide_crlf(s);
    SetWindowTextW(h, w ? w : L"");
    free(w);
}

/* ------------------------------------------------------------------ */
/* フォント                                                            */
/* ------------------------------------------------------------------ */
static HFONT make_font(const wchar_t *face, int pt, int weight)
{
    return CreateFontW(-MulDiv(pt, g.dpi, 72), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
}

static void delete_fonts(void)
{
    HFONT *fs[] = { &g.f_ui, &g.f_title, &g.f_mono, &g.f_small, &g.f_cell };
    for (size_t i = 0; i < sizeof fs / sizeof fs[0]; i++)
        if (*fs[i]) { DeleteObject(*fs[i]); *fs[i] = NULL; }
}

static void create_fonts(void)
{
    delete_fonts();
    g.f_ui    = make_font(L"Yu Gothic UI", 10, FW_NORMAL);
    g.f_title = make_font(L"Yu Gothic UI", 14, FW_BOLD);
    /* コードと結果は欧文フォント: 日本語フォントだとバックスラッシュが円記号で表示されるため */
    g.f_mono  = make_font(L"Cascadia Mono", 10, FW_NORMAL);
    g.f_small = make_font(L"Segoe UI", 8, FW_NORMAL);       /* マスの名前 (英数字が中心) */
    g.f_cell  = make_font(L"Consolas", 10, FW_BOLD);

    HWND ui[] = { g.list, g.explain, g.param_label, g.param, g.run, g.reset,
                  g.code_label, g.out_label, g.status };
    for (size_t i = 0; i < sizeof ui / sizeof ui[0]; i++) SendMessageW(ui[i], WM_SETFONT, (WPARAM)g.f_ui, TRUE);
    SendMessageW(g.title, WM_SETFONT, (WPARAM)g.f_title, TRUE);
    SendMessageW(g.code, WM_SETFONT, (WPARAM)g.f_mono, TRUE);
    SendMessageW(g.out, WM_SETFONT, (WPARAM)g.f_mono, TRUE);
}

/* ------------------------------------------------------------------ */
/* レイアウト                                                          */
/* ------------------------------------------------------------------ */
static void layout(void)
{
    RECT rc;
    GetClientRect(g.wnd, &rc);
    SendMessageW(g.status, WM_SIZE, 0, 0);
    RECT rs;
    GetWindowRect(g.status, &rs);
    int status_h = rs.bottom - rs.top;

    const int m = S(8);
    const int W = rc.right, H = rc.bottom - status_h;
    const int list_w = S(270);
    const int x0 = m + list_w + m;
    const int rw = W - x0 - m;

    MoveWindow(g.list, m, m, list_w, H - 2 * m, TRUE);

    int y = m;
    MoveWindow(g.title, x0, y, rw, S(30), TRUE);              y += S(32);
    MoveWindow(g.explain, x0, y, rw, S(132), TRUE);           y += S(132) + S(6);

    const int row_h = S(28);
    MoveWindow(g.param_label, x0, y + S(5), S(210), row_h, TRUE);
    MoveWindow(g.param, x0 + S(212), y, S(260), row_h, TRUE);
    MoveWindow(g.run, x0 + S(480), y, S(110), row_h, TRUE);
    MoveWindow(g.reset, x0 + S(596), y, S(90), row_h, TRUE);
    y += row_h + S(8);

    const int map_h = g.result.ncells > 0 ? S(178) : S(34);   /* 図が無いときは細くする */
    const int label_h = S(20);
    const int half = (rw - m) / 2;
    const int body_h = H - m - map_h - m - y - label_h;
    MoveWindow(g.code_label, x0, y, half, label_h, TRUE);
    MoveWindow(g.out_label, x0 + half + m, y, rw - half - m, label_h, TRUE);
    y += label_h;
    MoveWindow(g.code, x0, y, half, body_h, TRUE);
    MoveWindow(g.out, x0 + half + m, y, rw - half - m, body_h, TRUE);
    y += body_h + m;
    MoveWindow(g.map, x0, y, rw, map_h, TRUE);
}

/* ------------------------------------------------------------------ */
/* メモリマップ (自前で描く子ウィンドウ)                                */
/* ------------------------------------------------------------------ */
static void paint_map(HWND h, HDC dc)
{
    RECT rc;
    GetClientRect(h, &rc);
    HBRUSH bg = CreateSolidBrush(RGB(0xFB, 0xFB, 0xFD));
    FillRect(dc, &rc, bg);
    DeleteObject(bg);
    FrameRect(dc, &rc, GetSysColorBrush(COLOR_3DSHADOW));
    SetBkMode(dc, TRANSPARENT);

    /* 見出しと凡例 */
    HFONT old = SelectObject(dc, g.f_ui);
    SetTextColor(dc, RGB_TITLE);
    RECT tr = { S(8), S(4), rc.right - S(8), S(24) };
    if (g.result.ncells == 0) {
        DrawTextW(dc, L"メモリマップ: このレッスンではバイト列の図はありません", -1, &tr,
                  DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(dc, old);
        return;
    }
    wchar_t *title = utf8_to_wide_crlf(g.result.vis_title);
    wchar_t head[256];
    swprintf(head, 256, L"メモリマップ (1 マス = 1 バイト, 16 進表示): %ls", title ? title : L"");
    free(title);
    DrawTextW(dc, head, -1, &tr, DT_LEFT | DT_NOPREFIX | DT_SINGLELINE | DT_END_ELLIPSIS);

    /* 実際に使われている種類だけを凡例に出す */
    bool used[CELL_KIND_COUNT] = {0};
    for (int i = 0; i < g.result.ncells; i++) used[g.result.cells[i].kind] = true;
    SelectObject(dc, g.f_small);
    SetTextColor(dc, RGB(0x44, 0x44, 0x44));
    int lx = S(8);
    for (int k = 0; k < CELL_KIND_COUNT; k++) {
        if (!used[k]) continue;
        RECT sw = { lx, S(28), lx + S(12), S(40) };
        HBRUSH b = CreateSolidBrush(kCellFill[k]);
        FillRect(dc, &sw, b);
        DeleteObject(b);
        RECT lt = { lx + S(16), S(26), lx + S(120), S(42) };
        DrawTextW(dc, kCellName[k], -1, &lt, DT_LEFT | DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER);
        SIZE ts;
        GetTextExtentPoint32W(dc, kCellName[k], (int)wcslen(kCellName[k]), &ts);
        lx += S(16) + ts.cx + S(14);
    }

    /* マス目 */
    const int cw = S(46), box_h = S(20), lab_h = S(13), ch = box_h + lab_h + S(3);
    const int left = S(8), top = S(46);
    int per_row = (rc.right - 2 * left) / cw;
    if (per_row < 4) per_row = 4;
    if (per_row > 32) per_row = 32;
    if (per_row > 16 && g.result.ncells <= 32) per_row = 16;   /* 少ないときは 16 ずつで読みやすく */

    for (int i = 0; i < g.result.ncells; i++) {
        const MemCell *c = &g.result.cells[i];
        int col = i % per_row, rowi = i / per_row;
        int x = left + col * cw, y = top + rowi * ch;
        if (y + box_h > rc.bottom) break;
        RECT box = { x, y, x + cw - S(3), y + box_h };
        HBRUSH fb = CreateSolidBrush(kCellFill[c->kind]);
        FillRect(dc, &box, fb);
        DeleteObject(fb);
        HBRUSH lb = CreateSolidBrush(kCellLine[c->kind]);
        FrameRect(dc, &box, lb);
        DeleteObject(lb);

        wchar_t hex[4];
        swprintf(hex, 4, L"%02X", c->value);
        SelectObject(dc, g.f_cell);
        SetTextColor(dc, RGB(0x20, 0x20, 0x20));
        DrawTextW(dc, hex, -1, &box, DT_CENTER | DT_NOPREFIX | DT_VCENTER | DT_SINGLELINE);

        if (c->label[0]) {
            wchar_t *lw = utf8_to_wide_crlf(c->label);
            RECT lr = { x - S(2), y + box_h + S(1), x + cw + S(14), y + box_h + lab_h + S(2) };
            SelectObject(dc, g.f_small);
            SetTextColor(dc, kCellLine[c->kind]);
            DrawTextW(dc, lw ? lw : L"", -1, &lr, DT_LEFT | DT_NOPREFIX | DT_SINGLELINE | DT_NOCLIP);
            free(lw);
        }
    }
    SelectObject(dc, old);
}

static LRESULT CALLBACK MapProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        /* ちらつき防止: メモリ上の画像に描いてから一度に転送する (ダブルバッファ) */
        RECT rc;
        GetClientRect(h, &rc);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        HGDIOBJ ob = SelectObject(mem, bmp);
        paint_map(h, mem);
        BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, ob);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_PRINTCLIENT:
        paint_map(h, (HDC)wp);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

/* ------------------------------------------------------------------ */
/* レッスンの表示と実行                                                */
/* ------------------------------------------------------------------ */
static void update_status(void)
{
    const Lesson *L = lesson_at(g.current);
    wchar_t s[256];
    wchar_t *cat = utf8_to_wide_crlf(L ? L->category : "");
    swprintf(s, 256, L" 分類: %ls   |   レッスン %d / %d   |   MSVC %d  C %ldL   |   受信メッセージ %lu",
             cat ? cat : L"", g.current + 1, g_lesson_count, _MSC_VER, (long)__STDC_VERSION__,
             g_app_stats.total);
    free(cat);
    SendMessageW(g.status, SB_SETTEXTW, 0, (LPARAM)s);
}

static void run_current(void)
{
    const Lesson *L = lesson_at(g.current);
    if (!L) return;

    wchar_t wparam[512];
    GetWindowTextW(g.param, wparam, 512);
    char *param = wide_to_utf8(wparam);

    out_reset(&g.result);
    L->run(&g.result, L->param_label ? param : NULL);   /* ← レッスンの C コードがここで動く */
    free(param);

    set_text_utf8(g.out, g.result.buf);
    layout();                       /* 図の有無でメモリマップの高さが変わる */
    InvalidateRect(g.map, NULL, TRUE);
    update_status();
}

static void select_lesson(int idx)
{
    const Lesson *L = lesson_at(idx);
    if (!L) return;
    g.current = idx;
    SendMessageW(g.list, LB_SETCURSEL, (WPARAM)idx, 0);

    set_text_utf8(g.title, L->title);
    set_text_utf8(g.explain, L->explain);
    set_text_utf8(g.code, L->code);

    bool has_param = L->param_label != NULL;
    set_text_utf8(g.param_label, has_param ? L->param_label : "入力なし");
    set_text_utf8(g.param, has_param ? L->param_default : "");
    EnableWindow(g.param, has_param);
    EnableWindow(g.reset, has_param);
    run_current();
}

/* ------------------------------------------------------------------ */
/* 画面を BMP に保存 (PrintWindow で自分自身を描かせる)                 */
/* ------------------------------------------------------------------ */
static bool capture_window_bmp(const wchar_t *path)
{
    RECT rc;
    GetWindowRect(g.wnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;

    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;            /* 負 = 上の行から並ぶ */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    HDC screen = GetDC(NULL);
    void *bits = NULL;
    HBITMAP dib = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HDC mem = CreateCompatibleDC(screen);
    HGDIOBJ old = SelectObject(mem, dib);
    BOOL printed = PrintWindow(g.wnd, mem, PW_RENDERFULLCONTENT);
    GdiFlush();
    bool ok = printed && bits && bmp_write_24(path, w, h, bits);
    SelectObject(mem, old);
    DeleteDC(mem);
    DeleteObject(dib);
    ReleaseDC(NULL, screen);
    return ok;
}

static void save_bmp_dialog(void)
{
    wchar_t path[MAX_PATH] = L"CLangLab.bmp";
    OPENFILENAMEW ofn = {0};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = g.wnd;
    ofn.lpstrFilter = L"ビットマップ (*.bmp)\0*.bmp\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"bmp";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;
    if (capture_window_bmp(path))
        MessageBoxW(g.wnd, L"画面を保存しました。", L"C言語ラボ", MB_ICONINFORMATION);
    else
        MessageBoxW(g.wnd, L"保存に失敗しました。", L"C言語ラボ", MB_ICONERROR);
}

static void show_about(void)
{
    wchar_t s[512];
    swprintf(s, 512,
             L"C言語ラボ — C 言語ならではの仕組みを動かして学ぶフォームアプリ\n\n"
             L"・C 言語 + Win32 API のみで作成 (外部ライブラリなし)\n"
             L"・コンパイラ: MSVC _MSC_VER=%d (/std:clatest)\n"
             L"・__STDC_VERSION__ = %ldL\n"
             L"・ポインタ幅 %zu バイト / レッスン %d 本\n\n"
             L"F5: 実行   Ctrl+↑↓: 前後のレッスン   Ctrl+S: 画面を BMP 保存",
             _MSC_VER, (long)__STDC_VERSION__, sizeof(void *), g_lesson_count);
    MessageBoxW(g.wnd, s, L"このアプリについて", MB_ICONINFORMATION);
}

/* ------------------------------------------------------------------ */
/* 入力欄で Enter を押したら実行する (サブクラス化)                    */
/* ------------------------------------------------------------------ */
static LRESULT CALLBACK ParamProc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    if (msg == WM_KEYDOWN && wp == VK_RETURN) { run_current(); return 0; }
    if (msg == WM_CHAR && wp == '\r') return 0;          /* ビープ音を出さない */
    return DefSubclassProc(h, msg, wp, lp);
}

/* ------------------------------------------------------------------ */
/* メインウィンドウ                                                    */
/* ------------------------------------------------------------------ */
static HWND make_child(const wchar_t *cls, const wchar_t *text, DWORD style, DWORD ex, int id)
{
    return CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10,
                           g.wnd, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
}

static void create_menu(void)
{
    HMENU bar = CreateMenu(), file = CreatePopupMenu(), lesson = CreatePopupMenu(), help = CreatePopupMenu();
    AppendMenuW(file, MF_STRING, IDM_SAVE_BMP, L"画面を BMP で保存(&S)\tCtrl+S");
    AppendMenuW(file, MF_SEPARATOR, 0, NULL);
    AppendMenuW(file, MF_STRING, IDM_EXIT, L"終了(&X)");
    AppendMenuW(lesson, MF_STRING, IDM_RUN, L"実行(&R)\tF5");
    AppendMenuW(lesson, MF_STRING, IDM_PREV, L"前のレッスン(&P)\tCtrl+↑");
    AppendMenuW(lesson, MF_STRING, IDM_NEXT, L"次のレッスン(&N)\tCtrl+↓");
    AppendMenuW(help, MF_STRING, IDM_ABOUT, L"このアプリについて(&A)");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)file, L"ファイル(&F)");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)lesson, L"レッスン(&L)");
    AppendMenuW(bar, MF_POPUP, (UINT_PTR)help, L"ヘルプ(&H)");
    SetMenu(g.wnd, bar);

    ACCEL acc[] = {
        { FVIRTKEY, VK_F5, IDM_RUN },
        { FVIRTKEY | FCONTROL, 'S', IDM_SAVE_BMP },
        { FVIRTKEY | FCONTROL, VK_UP, IDM_PREV },
        { FVIRTKEY | FCONTROL, VK_DOWN, IDM_NEXT },
    };
    g.accel = CreateAcceleratorTableW(acc, (int)(sizeof acc / sizeof acc[0]));
}

static void on_create(HWND h)
{
    g.wnd = h;
    g.dpi = (int)GetDpiForWindow(h);
    if (g.dpi <= 0) g.dpi = 96;
    g.br_code = CreateSolidBrush(RGB_CODE_BG);
    g.br_out = CreateSolidBrush(RGB_OUT_BG);
    g.br_window = CreateSolidBrush(RGB_WINDOW);

    g.list = make_child(L"LISTBOX", L"", WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                        WS_EX_CLIENTEDGE, IDC_LIST);
    g.title = make_child(L"STATIC", L"", SS_LEFT | SS_NOPREFIX | SS_CENTERIMAGE, 0, IDC_TITLE);
    g.explain = make_child(L"EDIT", L"", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                           WS_EX_CLIENTEDGE, IDC_EXPLAIN);
    g.param_label = make_child(L"STATIC", L"", SS_RIGHT | SS_NOPREFIX, 0, IDC_PARAM_LABEL);
    g.param = make_child(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, WS_EX_CLIENTEDGE, IDC_PARAM);
    g.run = make_child(L"BUTTON", L"▶ 実行 (F5)", BS_DEFPUSHBUTTON | WS_TABSTOP, 0, IDC_RUN);
    g.reset = make_child(L"BUTTON", L"既定値", BS_PUSHBUTTON | WS_TABSTOP, 0, IDC_RESET);
    g.code_label = make_child(L"STATIC", L"■ C のコード (核心部分)", SS_LEFT, 0, IDC_CODE_LABEL);
    g.out_label = make_child(L"STATIC", L"■ 実行結果 (このPCで今動いた結果)", SS_LEFT, 0, IDC_OUT_LABEL);
    g.code = make_child(L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL | WS_HSCROLL | ES_AUTOHSCROLL,
                        WS_EX_CLIENTEDGE, IDC_CODE);
    g.out = make_child(L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL,   /* 右端で折り返す */
                       WS_EX_CLIENTEDGE, IDC_OUT);
    g.map = make_child(L"CLabMemMap", L"", 0, 0, IDC_MAP);
    g.status = make_child(STATUSCLASSNAMEW, L"", SBARS_SIZEGRIP, 0, IDC_STATUS);

    SendMessageW(g.out, EM_SETLIMITTEXT, 0, 0);
    SetWindowSubclass(g.param, ParamProc, 1, 0);
    create_fonts();
    create_menu();

    for (int i = 0; i < g_lesson_count; i++) {
        wchar_t *t = utf8_to_wide_crlf(lesson_at(i)->title);
        SendMessageW(g.list, LB_ADDSTRING, 0, (LPARAM)(t ? t : L"?"));
        free(t);
    }
    SendMessageW(g.list, LB_SETITEMHEIGHT, 0, S(26));
    SetTimer(h, TIMER_STATUS, 1000, NULL);
}

static void count_message(UINT msg)
{
    g_app_stats.total++;
    switch (msg) {
    case WM_PAINT:     g_app_stats.paint++; break;
    case WM_MOUSEMOVE: case WM_NCMOUSEMOVE: g_app_stats.mouse_move++; break;
    case WM_COMMAND:   g_app_stats.command++; break;
    case WM_SIZE:      g_app_stats.size++; break;
    case WM_TIMER:     g_app_stats.timer++; break;
    case WM_KEYDOWN: case WM_KEYUP: case WM_CHAR: case WM_SYSKEYDOWN: g_app_stats.key++; break;
    default:           g_app_stats.other++; break;
    }
}

static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    count_message(msg);
    switch (msg) {
    case WM_CREATE:
        on_create(h);
        return 0;

    case WM_SIZE:
        if (g.list) layout();
        return 0;

    case WM_GETMINMAXINFO: {
        MINMAXINFO *mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize.x = S(1000);
        mm->ptMinTrackSize.y = S(700);
        return 0;
    }

    case WM_DPICHANGED: {
        g.dpi = HIWORD(wp);
        create_fonts();
        SendMessageW(g.list, LB_SETITEMHEIGHT, 0, S(26));
        const RECT *r = (const RECT *)lp;
        SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_LIST:
            if (HIWORD(wp) == LBN_SELCHANGE) {
                int sel = (int)SendMessageW(g.list, LB_GETCURSEL, 0, 0);
                if (sel != LB_ERR && sel != g.current) select_lesson(sel);
            }
            return 0;
        case IDOK:            /* 入力欄で Enter (IsDialogMessage が IDOK を送ってくる) */
        case IDC_RUN: case IDM_RUN:
            run_current();
            return 0;
        case IDC_RESET: {
            const Lesson *L = lesson_at(g.current);
            if (L && L->param_default) set_text_utf8(g.param, L->param_default);
            run_current();
            return 0;
        }
        case IDM_PREV: if (g.current > 0) select_lesson(g.current - 1); return 0;
        case IDM_NEXT: if (g.current + 1 < g_lesson_count) select_lesson(g.current + 1); return 0;
        case IDM_SAVE_BMP: save_bmp_dialog(); return 0;
        case IDM_ABOUT: show_about(); return 0;
        case IDM_EXIT: DestroyWindow(h); return 0;
        }
        break;

    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        HWND c = (HWND)lp;
        if (c == g.out) { SetTextColor(dc, RGB_OUT_FG); SetBkColor(dc, RGB_OUT_BG); return (LRESULT)g.br_out; }
        if (c == g.code) { SetTextColor(dc, RGB(0x1A, 0x1A, 0x2E)); SetBkColor(dc, RGB_CODE_BG); return (LRESULT)g.br_code; }
        if (c == g.title) SetTextColor(dc, RGB_TITLE);
        else if (c == g.code_label || c == g.out_label) SetTextColor(dc, RGB(0x55, 0x55, 0x55));
        SetBkColor(dc, RGB_WINDOW);
        return (LRESULT)g.br_window;
    }

    case WM_TIMER:
        if (wp == TIMER_STATUS) update_status();
        return 0;

    case WM_DESTROY:
        KillTimer(h, TIMER_STATUS);
        delete_fonts();
        DeleteObject(g.br_code);
        DeleteObject(g.br_out);
        DeleteObject(g.br_window);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

/* ------------------------------------------------------------------ */
/* スクリーンショットモード (--shot)                                   */
/* ------------------------------------------------------------------ */
static void pump_messages(int ms)
{
    DWORD end = GetTickCount() + (DWORD)ms;
    MSG m;
    while ((int)(end - GetTickCount()) > 0) {
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        Sleep(10);
    }
}

static int shot_mode(const wchar_t *which, const wchar_t *dir)
{
    CreateDirectoryW(dir, NULL);
    int ok = 0, total = 0;
    for (int i = 0; i < g_lesson_count; i++) {
        const Lesson *L = lesson_at(i);
        wchar_t wid[32];
        MultiByteToWideChar(CP_UTF8, 0, L->id, -1, wid, 32);
        if (wcscmp(which, L"all") != 0 && wcscmp(which, wid) != 0) continue;
        total++;
        select_lesson(i);
        if (strcmp(L->id, "win32") == 0) { pump_messages(1200); run_current(); }
        RedrawWindow(g.wnd, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
        pump_messages(250);
        wchar_t path[MAX_PATH];
        swprintf(path, MAX_PATH, L"%ls\\%02d_%ls.bmp", dir, i + 1, wid);
        if (capture_window_bmp(path)) ok++;
    }
    return (total > 0 && ok == total) ? 0 : 1;
}

/* ------------------------------------------------------------------ */
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    (void)prev; (void)cmd;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_STANDARD_CLASSES | ICC_BAR_CLASSES };
    InitCommonControlsEx(&icc);
    out_init(&g.result);

    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const wchar_t *shot_which = NULL, *shot_dir = NULL, *start_id = NULL;
    for (int i = 1; argv && i < argc; i++) {
        if (wcscmp(argv[i], L"--shot") == 0 && i + 2 < argc) { shot_which = argv[i + 1]; shot_dir = argv[i + 2]; i += 2; }
        else if (wcscmp(argv[i], L"--lesson") == 0 && i + 1 < argc) start_id = argv[++i];
    }

    WNDCLASSEXW wc = { sizeof wc };
    wc.lpfnWndProc = WndProc;                  /* ← 関数ポインタを Windows に登録 */
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"CLabMainWindow";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    WNDCLASSEXW mc = { sizeof mc };
    mc.lpfnWndProc = MapProc;
    mc.hInstance = inst;
    mc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    mc.lpszClassName = L"CLabMemMap";
    RegisterClassExW(&mc);

    HDC sdc = GetDC(NULL);
    int sys_dpi = GetDeviceCaps(sdc, LOGPIXELSX);
    ReleaseDC(NULL, sdc);
    int w = MulDiv(1360, sys_dpi, 96), h = MulDiv(900, sys_dpi, 96);

    HWND wnd = CreateWindowExW(0, wc.lpszClassName, L"C言語ラボ — C 言語ならではの仕組みを動かして学ぶ",
                               WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, w, h,
                               NULL, NULL, inst, NULL);
    if (!wnd) return 1;
    g_app_stats.has_window = 1;
    ShowWindow(wnd, shot_which ? SW_SHOWNORMAL : show);
    UpdateWindow(wnd);
    layout();

    int start = 0;
    if (start_id) {
        char *id = wide_to_utf8(start_id);
        int f = id ? lesson_find(id) : -1;
        free(id);
        if (f >= 0) start = f;
    }
    select_lesson(start);

    if (shot_which) {
        int rc = shot_mode(shot_which, shot_dir);
        DestroyWindow(wnd);
        LocalFree(argv);
        out_free(&g.result);
        return rc;
    }
    LocalFree(argv);

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {     /* メッセージループ */
        if (TranslateAcceleratorW(wnd, g.accel, &m)) continue;
        if (IsDialogMessageW(wnd, &m)) continue;    /* Tab でコントロール間を移動 */
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    DestroyAcceleratorTable(g.accel);
    out_free(&g.result);
    return (int)m.wParam;
}
