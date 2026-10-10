/*
 * lessons_mem.c — メモリを直接触るレッスン
 *   ポインタ / 配列 / 文字列 / バッファ / 構造体 / 共用体 /
 *   動的メモリ / アリーナとリーク検出 / 記憶域
 */
#include "lessons.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* 共通の入力解析                                                      */
/* ------------------------------------------------------------------ */
long param_long(const char *s, long def)
{
    if (!s) return def;
    char *end;
    long v = strtol(s, &end, 0);   /* 基数 0 = "0x1F" や "017" も読める */
    return end == s ? def : v;
}

int param_ints(const char *s, int *dst, int max)
{
    int n = 0;
    if (!s) return 0;
    while (*s && n < max) {
        char *end;
        long v = strtol(s, &end, 10);
        if (end == s) { s++; continue; }   /* 数字以外は読み飛ばす */
        dst[n++] = (int)v;
        s = end;
    }
    return n;
}

/* ------------------------------------------------------------------ */
/* 01 ポインタの基本                                                   */
/* ------------------------------------------------------------------ */
static void run_ptr_basic(Out *o, const char *param)
{
    int x = (int)param_long(param, 42);
    int *p = &x;          /* p は「x の住所」を持つ変数 */
    int **pp = &p;        /* ポインタのポインタ */

    out_printf(o, "int  x  = %d\n", x);
    out_printf(o, "&x       = %p   ← x が置かれている住所\n", (void *)&x);
    out_printf(o, "int *p   = %p   ← p の中身は x の住所\n", (void *)p);
    out_printf(o, "*p       = %d   ← 住所をたどって値を読む(間接参照)\n", *p);
    out_printf(o, "&p       = %p   ← p 自身も別の住所に置かれている\n", (void *)&p);
    out_printf(o, "**pp     = %d\n\n", **pp);

    *p = *p * 2;          /* p 経由で x を書き換える */
    out_printf(o, "*p = *p * 2; を実行 → x = %d (x を直接触っていないのに変わった)\n\n", x);

    out_printf(o, "sizeof(int)   = %zu バイト\n", sizeof(int));
    out_printf(o, "sizeof(int *) = %zu バイト (64bit Windows のアドレス幅)\n", sizeof(int *));

    int *np = NULL;
    out_printf(o, "\nNULL ポインタ: np = %p  →  if (np != NULL) で必ず確認してから *np する\n",
               (void *)np);

    out_vis_title(o, "x (int 4バイト) と p (int* 8バイト) の中身。p の8バイトは x のアドレス");
    out_bytes(o, &x, sizeof x, CELL_DATA, "x");
    out_bytes(o, &p, sizeof p, CELL_PTR, "p=&x");
}

/* ------------------------------------------------------------------ */
/* 02 配列とポインタ演算                                               */
/* ------------------------------------------------------------------ */
static size_t sizeof_param(int a[])   /* 配列を渡しても中身はポインタ */
{
    return sizeof a;  /* NOLINT: 学習用にわざと sizeof(ポインタ) を返す */
}

static void run_array_ptr(Out *o, const char *param)
{
    int a[8] = {0};
    int n = param_ints(param, a, 8);
    if (n == 0) { a[0] = 10; a[1] = 20; a[2] = 30; a[3] = 40; n = 4; }

    out_printf(o, "int a[8];  入力から %d 個を格納\n\n", n);
    out_printf(o, " i | a[i] | *(a+i) | i[a] | &a[i]\n");
    out_printf(o, "---+------+--------+------+-----------------\n");
    for (int i = 0; i < n; i++)
        out_printf(o, " %d | %4d | %6d | %4d | %p\n", i, a[i], *(a + i), i[a], (void *)&a[i]);

    int  *ip = a;
    char *cp = (char *)a;
    out_printf(o, "\nint  *ip = a;  ip   = %p,  ip+1 = %p  (差 %td バイト)\n",
               (void *)ip, (void *)(ip + 1), (char *)(ip + 1) - (char *)ip);
    out_printf(o, "char *cp = a;  cp   = %p,  cp+1 = %p  (差 %td バイト)\n",
               (void *)cp, (void *)(cp + 1), (cp + 1) - cp);
    out_printf(o, "→ +1 で進む量は「指している型の大きさ」で決まる\n\n");

    out_printf(o, "sizeof(a)                 = %zu (配列全体)\n", sizeof a);
    out_printf(o, "sizeof(a) / sizeof(a[0])  = %zu (要素数)\n", sizeof a / sizeof a[0]);
    out_printf(o, "関数の引数 int a[] で sizeof = %zu (ポインタに「成り下がる」)\n", sizeof_param(a));

    out_vis_title(o, "int a[8] の 32 バイト。色の切れ目が要素の境目 (リトルエンディアン)");
    for (int i = 0; i < 8; i++) {
        char lb[16];
        snprintf(lb, sizeof lb, "a[%d]", i);
        out_bytes(o, &a[i], sizeof a[i], (i % 2) ? CELL_ALT : CELL_DATA, lb);
    }
}

/* ------------------------------------------------------------------ */
/* 03 文字列 = char 配列 + '\0'                                        */
/* ------------------------------------------------------------------ */
static void run_string(Out *o, const char *param)
{
    char s[24];
    memset(s, 0xCC, sizeof s);               /* 未使用部分を見えるようにする */
    const char *in = (param && *param) ? param : "Hello";
    size_t n = strlen(in);
    if (n >= sizeof s) n = sizeof s - 1;     /* はみ出さないように切る */
    memcpy(s, in, n);
    s[n] = '\0';

    out_printf(o, "char s[24];  に \"%s\" を入れた\n\n", s);
    out_printf(o, "sizeof(s) = %zu  ← 配列の大きさ (固定)\n", sizeof s);
    out_printf(o, "strlen(s) = %zu  ← '\\0' の手前までのバイト数\n", strlen(s));
    out_printf(o, "s[%zu] = '\\0' (値 0) が「ここで終わり」の印\n\n", n);

    size_t chars = 0;
    for (size_t i = 0; i < n; i++)
        if (((unsigned char)s[i] & 0xC0) != 0x80) chars++;   /* UTF-8 の先頭バイトだけ数える */
    out_printf(o, "UTF-8 の文字数 = %zu  (日本語は 1 文字 3 バイトなので strlen と一致しない)\n\n", chars);

    const char *lit = "literal";
    out_printf(o, "const char *lit = \"literal\";  lit = %p\n", (void *)lit);
    out_printf(o, "文字列リテラルは読み取り専用領域。lit[0] = 'L'; は未定義動作\n");
    out_printf(o, "比較は s == lit ではなく strcmp(s, lit) == 0 (== は住所の比較)\n");
    out_printf(o, "strcmp(s, \"Hello\") = %d\n", strcmp(s, "Hello"));

    out_vis_title(o, "char s[24] の全バイト。緑=文字 / 赤=終端'\\0' / 灰=未使用(0xCC)");
    for (size_t i = 0; i < sizeof s; i++) {
        char lb[16];
        unsigned char c = (unsigned char)s[i];
        if (i < n) {
            if (c >= 0x20 && c < 0x7F) snprintf(lb, sizeof lb, "'%c'", c);
            else snprintf(lb, sizeof lb, "s[%zu]", i);
            out_cell(o, c, CELL_DATA, lb);
        } else if (i == n) {
            out_cell(o, c, CELL_NUL, "'\\0'");
        } else {
            out_cell(o, c, CELL_PAD, NULL);
        }
    }
}

/* ------------------------------------------------------------------ */
/* 04 バッファオーバーフローと安全なコピー                             */
/* ------------------------------------------------------------------ */
size_t safe_copy(char *dst, size_t dstsz, const char *src)
{
    int need = snprintf(dst, dstsz, "%s", src);   /* 必ず '\0' 終端される */
    return need < 0 ? 0 : (size_t)need;
}

static void run_buffer(Out *o, const char *param)
{
    const char *in = (param && *param) ? param : "ABCDEFGHIJKL";
    size_t n = strlen(in);

    /* mem[0..7] を「char buf[8]」、mem[8..11] を「隣の変数 guard」に見立てる。
       1 つの配列の中なので、はみ出しても安全に様子を観察できる。 */
    unsigned char mem[12];
    memset(mem, 0, 8);
    const uint32_t guard = 0x600DF00Du;
    memcpy(mem + 8, &guard, 4);

    size_t copy = n + 1 > sizeof mem ? sizeof mem : n + 1;
    memcpy(mem, in, copy);                        /* strcpy(buf, in) と同じことをする */
    uint32_t after;
    memcpy(&after, mem + 8, 4);

    out_printf(o, "入力: \"%s\" (%zu 文字 + '\\0' = %zu バイト)\n", in, n, n + 1);
    out_printf(o, "char buf[8] に strcpy した場合をシミュレーション\n\n");
    out_printf(o, "隣の変数 guard: 前 0x%08X → 後 0x%08X  %s\n\n", guard, after,
               after == guard ? "(無事)" : "★ 書き換えられた! (バッファオーバーフロー)");

    char buf[8];
    size_t need = safe_copy(buf, sizeof buf, in);
    out_printf(o, "安全版 snprintf(buf, sizeof buf, \"%%s\", in):\n");
    out_printf(o, "  buf = \"%s\"  必要だった長さ %zu → %s\n\n", buf, need,
               need >= sizeof buf ? "切り詰められた (戻り値で検出できる)" : "全部入った");

    char nb[8];
    memset(nb, '#', sizeof nb);
    strncpy(nb, in, sizeof nb);                   /* 落とし穴: 長いと '\0' が付かない */
    bool terminated = memchr(nb, '\0', sizeof nb) != NULL;
    out_printf(o, "strncpy(nb, in, 8) の後に '\\0' がある? → %s\n",
               terminated ? "ある" : "無い! このまま printf すると隣のメモリまで読む");
    out_printf(o, "\n古い gets() は C11 で削除された。fgets / snprintf / strcpy_s を使う");

    out_vis_title(o, "buf[8] + guard[4]。オレンジ=はみ出して壊されたバイト");
    for (int i = 0; i < 12; i++) {
        char lb[16];
        snprintf(lb, sizeof lb, i < 8 ? "buf[%d]" : "guard", i);
        CellKind k;
        if (i < 8) k = (i < (int)copy) ? (mem[i] ? CELL_DATA : CELL_NUL) : CELL_PAD;
        else       k = (mem[i] != ((const unsigned char *)&guard)[i - 8]) ? CELL_WARN : CELL_ALT;
        out_cell(o, mem[i], k, (i < 8 || i == 8) ? lb : NULL);
    }
}

/* ------------------------------------------------------------------ */
/* 05 構造体のパディングとアラインメント                               */
/* ------------------------------------------------------------------ */
struct Bad  { char c; int i; char d; double x; };
struct Good { double x; int i; char c; char d; };
#pragma pack(push, 1)
struct Packed { char c; int i; char d; double x; };
#pragma pack(pop)

static void show_member(Out *o, const char *name, size_t off, size_t sz)
{
    out_printf(o, "  %-10s offset %2zu  size %zu\n", name, off, sz);
}

static void run_struct(Out *o, const char *param)
{
    (void)param;
    out_printf(o, "struct Bad  { char c; int i; char d; double x; };\n");
    show_member(o, "c", offsetof(struct Bad, c), sizeof(char));
    show_member(o, "i", offsetof(struct Bad, i), sizeof(int));
    show_member(o, "d", offsetof(struct Bad, d), sizeof(char));
    show_member(o, "x", offsetof(struct Bad, x), sizeof(double));
    out_printf(o, "  → sizeof = %zu (中身は 14 バイトなのに!)\n\n", sizeof(struct Bad));

    out_printf(o, "struct Good { double x; int i; char c; char d; };  大きい順に並べ替え\n");
    show_member(o, "x", offsetof(struct Good, x), sizeof(double));
    show_member(o, "i", offsetof(struct Good, i), sizeof(int));
    show_member(o, "c", offsetof(struct Good, c), sizeof(char));
    show_member(o, "d", offsetof(struct Good, d), sizeof(char));
    out_printf(o, "  → sizeof = %zu\n\n", sizeof(struct Good));

    out_printf(o, "#pragma pack(1) の struct Packed → sizeof = %zu (詰めるが遅く/危険になりうる)\n\n",
               sizeof(struct Packed));
    out_printf(o, "_Alignof(char)=%zu  _Alignof(int)=%zu  _Alignof(double)=%zu\n",
               _Alignof(char), _Alignof(int), _Alignof(double));
    out_printf(o, "→ 各メンバーは「自分の大きさの倍数」の位置に置かれる。隙間がパディング");

    /* 実物の struct Bad をバイト列で見る */
    struct Bad b;
    memset(&b, 0xEE, sizeof b);   /* パディングを目立たせる */
    b.c = 'A'; b.i = 0x11223344; b.d = 'Z'; b.x = 1.0;
    const unsigned char *raw = (const unsigned char *)&b;
    out_vis_title(o, "struct Bad の実物 24 バイト。灰色がパディング(コンパイラが入れた隙間)");
    for (size_t k = 0; k < sizeof b; k++) {
        const char *lb = NULL;
        CellKind kind = CELL_PAD;
        if (k == offsetof(struct Bad, c))                            { kind = CELL_DATA; lb = "c"; }
        else if (k >= offsetof(struct Bad, i) && k < offsetof(struct Bad, i) + 4) {
            kind = CELL_ALT; lb = k == offsetof(struct Bad, i) ? "i" : NULL; }
        else if (k == offsetof(struct Bad, d))                       { kind = CELL_DATA; lb = "d"; }
        else if (k >= offsetof(struct Bad, x)) {
            kind = CELL_ALT; lb = k == offsetof(struct Bad, x) ? "x" : NULL; }
        out_cell(o, raw[k], kind, lb ? lb : (kind == CELL_PAD ? "pad" : NULL));
    }
}

/* ------------------------------------------------------------------ */
/* 06 エンディアンと共用体                                             */
/* ------------------------------------------------------------------ */
bool is_little_endian(void)
{
    const uint16_t one = 1;
    return *(const unsigned char *)&one == 1;   /* 先頭バイトが 1 なら下位から並ぶ */
}

uint32_t bswap32_manual(uint32_t v)
{
    return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
           ((v & 0x00FF0000u) >> 8)  | ((v & 0xFF000000u) >> 24);
}

typedef union {
    uint32_t u;
    uint8_t  b[4];
    float    f;
} Word;

static void run_endian(Out *o, const char *param)
{
    Word w;
    w.u = (uint32_t)strtoul(param && *param ? param : "0x12345678", NULL, 0);

    out_printf(o, "union { uint32_t u; uint8_t b[4]; float f; } w;\n");
    out_printf(o, "sizeof(w) = %zu  ← 全メンバーが同じ 4 バイトを共有する\n\n", sizeof w);
    out_printf(o, "w.u = 0x%08X\n", w.u);
    out_printf(o, "w.b = { 0x%02X, 0x%02X, 0x%02X, 0x%02X }  (メモリ上の並び順)\n",
               w.b[0], w.b[1], w.b[2], w.b[3]);
    out_printf(o, "w.f = %g  (同じビットを float として読んだ値)\n\n", (double)w.f);

    out_printf(o, "このPCは %s\n", is_little_endian()
               ? "リトルエンディアン: 下位バイト(0x78)が小さい住所に来る (x86/x64/ARM64 Windows)"
               : "ビッグエンディアン");
    uint32_t be = bswap32_manual(w.u);
    out_printf(o, "ネットワーク順(ビッグエンディアン)へ変換: 0x%08X\n", be);
    out_printf(o, "→ ファイル形式や通信でバイト順を合わせるときに必要になる");

    out_vis_title(o, "左: w (このPCの並び)   右: ビッグエンディアンに変換後");
    char lb[16];
    for (int i = 0; i < 4; i++) { snprintf(lb, sizeof lb, "b[%d]", i); out_cell(o, w.b[i], CELL_DATA, lb); }
    for (int i = 0; i < 4; i++) {
        snprintf(lb, sizeof lb, "be[%d]", i);
        out_cell(o, ((const uint8_t *)&be)[i], CELL_ALT, lb);
    }
}

/* ------------------------------------------------------------------ */
/* 10 動的メモリ malloc / realloc / free                               */
/* ------------------------------------------------------------------ */
bool intvec_push(IntVec *v, int x)
{
    if (v->len == v->cap) {
        size_t ncap = v->cap ? v->cap * 2 : 2;
        int *nd = realloc(v->data, ncap * sizeof *nd);   /* 失敗時は元の領域が残る */
        if (!nd) return false;
        v->data = nd;
        v->cap = ncap;
    }
    v->data[v->len++] = x;
    return true;
}

void intvec_free(IntVec *v)
{
    free(v->data);
    v->data = NULL;        /* ダングリングポインタを残さない */
    v->len = v->cap = 0;
}

static void run_dynamic(Out *o, const char *param)
{
    long count = param_long(param, 10);
    if (count < 1) count = 1;
    if (count > 64) count = 64;

    IntVec v = {0};
    void *prev = NULL;
    size_t prev_cap = 0;
    int moved = 0;
    out_printf(o, "IntVec に %ld 個 push (容量が足りなくなったら realloc で 2 倍)\n\n", count);
    out_printf(o, " len | cap | data のアドレス\n");
    for (long i = 0; i < count; i++) {
        if (!intvec_push(&v, (int)(i * i))) { out_printf(o, "メモリ不足\n"); break; }
        if (v.cap != prev_cap) {
            const char *note = !prev ? "← 最初の確保"
                             : (void *)v.data != prev ? "← 移動した (古いアドレスは無効)"
                             : "← 同じ場所のまま拡張できた";
            if (prev && (void *)v.data != prev) moved++;
            out_printf(o, " %3zu | %3zu | %p %s\n", v.len, v.cap, (void *)v.data, note);
            prev = v.data;
            prev_cap = v.cap;
        }
    }
    out_printf(o, "\n移動した回数 %d。後ろが空いていればその場で伸び、空いていなければ\n"
                  "新しい場所に確保・コピーして古い領域を解放する。どちらになるかはヒープ次第なので、\n"
                  "realloc の後は必ず戻り値の新しいアドレスを使う\n", moved);
    out_printf(o, "\n最後の要素 data[%zu] = %d\n", v.len - 1, v.data[v.len - 1]);

    int *z = calloc(4, sizeof *z);
    if (z) {
        out_printf(o, "calloc(4, sizeof(int)) は 0 で初期化: %d %d %d %d\n", z[0], z[1], z[2], z[3]);
        free(z);
    }

    out_vis_title(o, "ヒープ上の data 先頭 (最大 16 要素)");
    for (size_t i = 0; i < v.len && i < 16; i++) {
        char lb[16];
        snprintf(lb, sizeof lb, "[%zu]", i);
        out_bytes(o, &v.data[i], sizeof(int), (i % 2) ? CELL_ALT : CELL_DATA, lb);
    }
    intvec_free(&v);
    out_printf(o, "\nintvec_free 後: data = %p (free したら NULL を入れる習慣)\n", (void *)v.data);
    out_printf(o, "\n落とし穴: free 忘れ=メモリリーク / 2回 free=二重解放 / free 後に使う=use-after-free");
}

/* ------------------------------------------------------------------ */
/* 11 アリーナアロケータとリーク検出                                   */
/* ------------------------------------------------------------------ */
void arena_init(Arena *a, void *buf, size_t size)
{
    a->base = buf;
    a->size = size;
    a->used = 0;
}

void *arena_alloc(Arena *a, size_t n, size_t align)
{
    size_t start = (a->used + (align - 1)) & ~(align - 1);   /* align は 2 の累乗 */
    if (start + n > a->size) return NULL;
    a->used = start + n;
    return a->base + start;
}

void arena_reset(Arena *a) { a->used = 0; }

/* 自作のリーク検出: どこで確保したかを __FILE__/__LINE__ で記録する */
typedef struct { void *p; size_t n; int line; } TrackRec;
static TrackRec g_track[32];
static int g_track_n;

static void *track_malloc_at(size_t n, int line)
{
    void *p = malloc(n);
    if (p && g_track_n < 32) g_track[g_track_n++] = (TrackRec){ p, n, line };
    return p;
}
static void track_free(void *p)
{
    for (int i = 0; i < g_track_n; i++)
        if (g_track[i].p == p) { g_track[i] = g_track[--g_track_n]; break; }
    free(p);
}
#define TRACK_MALLOC(n) track_malloc_at((n), __LINE__)

static void run_arena(Out *o, const char *param)
{
    long blocks = param_long(param, 5);
    if (blocks < 1) blocks = 1;
    if (blocks > 10) blocks = 10;

    static unsigned char pool[64];
    memset(pool, 0, sizeof pool);
    Arena ar;
    arena_init(&ar, pool, sizeof pool);

    out_printf(o, "64 バイトの static 配列を「アリーナ」として切り出す\n\n");
    const size_t sizes[] = { 1, 4, 3, 8, 2, 6, 1, 8, 5, 4 };
    const size_t aligns[] = { 1, 4, 1, 8, 2, 4, 1, 8, 1, 4 };
    int owner[64];
    for (int i = 0; i < 64; i++) owner[i] = -1;
    for (long i = 0; i < blocks; i++) {
        unsigned char *p = arena_alloc(&ar, sizes[i], aligns[i]);
        if (!p) { out_printf(o, "#%ld: 空きが無い (NULL)\n", i); continue; }
        size_t off = (size_t)(p - pool);
        memset(p, (int)(0xA0 + i), sizes[i]);
        for (size_t k = 0; k < sizes[i]; k++) owner[off + k] = (int)i;
        out_printf(o, "#%ld: %zu バイト (align %zu) → offset %2zu\n", i, sizes[i], aligns[i], off);
    }
    out_printf(o, "使用量 %zu / %zu バイト。解放は arena_reset() の 1 回だけ\n\n", ar.used, ar.size);
    arena_reset(&ar);

    g_track_n = 0;
    void *a = TRACK_MALLOC(16);
    void *b = TRACK_MALLOC(32);
    void *c = TRACK_MALLOC(64);
    track_free(a);
    track_free(c);
    out_printf(o, "TRACK_MALLOC ×3 → track_free ×2 の結果、解放漏れ:\n");
    for (int i = 0; i < g_track_n; i++)
        out_printf(o, "  ★ %zu バイト (lessons_mem.c %d 行目で確保)\n", g_track[i].n, g_track[i].line);
    track_free(b);
    out_printf(o, "→ 本物の開発では MSVC の _CrtDumpMemoryLeaks や AddressSanitizer(/fsanitize=address) を使う");

    out_vis_title(o, "アリーナ 64 バイト。色の塊=確保したブロック / 灰=アラインメントの隙間・空き");
    for (int k = 0; k < 64; k++) {
        char lb[16];
        lb[0] = '\0';
        if (owner[k] >= 0 && (k == 0 || owner[k - 1] != owner[k])) snprintf(lb, sizeof lb, "#%d", owner[k]);
        out_cell(o, pool[k], owner[k] < 0 ? CELL_PAD : ((owner[k] % 2) ? CELL_ALT : CELL_DATA), lb);
    }
}

/* ------------------------------------------------------------------ */
/* 12 記憶域クラスとメモリ領域                                         */
/* ------------------------------------------------------------------ */
int g_initialized = 123;     /* .data  */
int g_zero;                  /* .bss   */
static const char g_rodata[] = "const"; /* .rdata */

static int call_counter(void)
{
    static int count = 0;    /* 関数を抜けても値が残る */
    return ++count;
}

static void stack_depth(Out *o, int depth, const char *prev)
{
    char here;
    if (prev)
        out_printf(o, "  深さ %d: ローカル変数 %p  (前の呼び出しとの差 %td バイト)\n",
                   depth, (void *)&here, &here - prev);
    else
        out_printf(o, "  深さ %d: ローカル変数 %p\n", depth, (void *)&here);
    if (depth < 3) stack_depth(o, depth + 1, &here);
}

typedef struct { const char *name; const void *addr; } Region;

static int cmp_region(const void *a, const void *b)
{
    uintptr_t x = (uintptr_t)((const Region *)a)->addr, y = (uintptr_t)((const Region *)b)->addr;
    return (x > y) - (x < y);
}

static void run_storage(Out *o, const char *param)
{
    long calls = param_long(param, 3);
    if (calls < 1) calls = 1;
    if (calls > 10) calls = 10;
    out_printf(o, "static ローカル変数: call_counter() を %ld 回 → ", calls);
    int last = 0;
    for (long i = 0; i < calls; i++) last = call_counter();
    out_printf(o, "%d (フォームで実行するたびに増え続ける)\n\n", last);

    int local = 1;
    int *heap = malloc(sizeof *heap);
    Region r[] = {
        { "関数のコード  (.text)",          (const void *)(uintptr_t)&run_storage },
        { "文字列リテラル/const (.rdata)",  g_rodata },
        { "初期値ありグローバル (.data)",   &g_initialized },
        { "初期値なしグローバル (.bss)",    &g_zero },
        { "ローカル変数 (スタック)",        &local },
        { "malloc の領域 (ヒープ)",          heap },
    };
    size_t nr = sizeof r / sizeof r[0];
    qsort(r, nr, sizeof r[0], cmp_region);
    out_printf(o, "アドレスの小さい順:\n");
    for (size_t i = 0; i < nr; i++) out_printf(o, "  %p  %s\n", r[i].addr, r[i].name);
    free(heap);

    out_printf(o, "\n再帰呼び出しでスタックの伸び方を見る:\n");
    stack_depth(o, 0, NULL);
    out_printf(o, "→ 差がマイナス = スタックは住所の小さい方へ伸びる (x64 Windows)\n");
    out_printf(o, "\n寿命: 自動変数=ブロックを出るまで / static・グローバル=プログラム終了まで / ヒープ=free まで");
}

/* ------------------------------------------------------------------ */
/* レッスン定義 (registry.c から参照)                                  */
/* ------------------------------------------------------------------ */
const Lesson lesson_ptr_basic = {
    "ptr", "ポインタ", "01 ポインタの基本 (& と *)",
    "C 言語の最大の特徴は、変数の「住所 (アドレス)」をそのまま値として扱えることです。\n"
    "& 演算子で変数のアドレスを取り出し、ポインタ変数に入れます。\n"
    "* 演算子でアドレスをたどって中身を読み書きします (間接参照)。\n"
    "Java や C# では参照は隠されていますが、C ではアドレスの数値まで見えます。\n"
    "入力した整数を x に入れ、ポインタ経由で 2 倍にします。下の図は x と p のメモリの中身です。",
    "int x = 42;\n"
    "int *p = &x;      // p に x の住所を入れる\n"
    "int **pp = &p;    // ポインタのポインタ\n"
    "\n"
    "printf(\"%p\\n\", (void *)&x);\n"
    "printf(\"%d\\n\", *p);   // 42 (間接参照)\n"
    "*p = *p * 2;           // x が 84 になる\n"
    "\n"
    "int *np = NULL;\n"
    "if (np != NULL) { *np = 1; }  // NULL 確認は必須",
    "整数", "42", run_ptr_basic
};

const Lesson lesson_array_ptr = {
    "array", "ポインタ", "02 配列とポインタ演算",
    "配列名は式の中で「先頭要素へのポインタ」に変換されます (配列の decay)。\n"
    "そのため a[i] は *(a + i) の別の書き方にすぎず、i[a] と書いても動きます。\n"
    "ポインタに +1 すると「指している型のサイズ分」アドレスが進みます。\n"
    "関数の引数に配列を渡すとポインタになるので、sizeof で要素数を求められません。\n"
    "C には配列の範囲チェックが無く、a[8] へのアクセスもコンパイルが通ってしまいます。",
    "int a[8] = {10, 20, 30, 40};\n"
    "\n"
    "a[2] == *(a + 2) == 2[a]     // すべて同じ\n"
    "\n"
    "int  *ip = a;  ip + 1   // 4 バイト進む\n"
    "char *cp = (char *)a;   // 1 バイト進む\n"
    "\n"
    "size_t n = sizeof a / sizeof a[0];  // 8\n"
    "\n"
    "size_t f(int a[]) { return sizeof a; } // 8 = ポインタの大きさ",
    "整数を空白区切り(最大8個)", "10 20 30 40 50", run_array_ptr
};

const Lesson lesson_string = {
    "string", "文字列", "03 文字列は char 配列 + '\\0'",
    "C には文字列型がありません。文字列は「char の配列」で、最後に 0 ('\\0') を置いて終わりを示します。\n"
    "strlen は '\\0' を探して長さを数えるので、終端が無いと隣のメモリまで読み進めます。\n"
    "配列の大きさ (sizeof) と文字列の長さ (strlen) は別物です。\n"
    "日本語を入力すると UTF-8 で 1 文字 3 バイトになり、strlen は「バイト数」を返すことが分かります。\n"
    "文字列の比較は == ではなく strcmp を使います (== はアドレスの比較)。\n"
    "※ 日本語フォントでは \\ (バックスラッシュ) が ¥ と表示されますが同じ文字 (0x5C) です。",
    "char s[24];\n"
    "memset(s, 0xCC, sizeof s);  // 未使用を見えるように\n"
    "strcpy(s, \"Hello\");       // 'H''e''l''l''o''\\0'\n"
    "\n"
    "sizeof s;   // 24\n"
    "strlen(s);  // 5  ('\\0' の手前まで)\n"
    "\n"
    "const char *lit = \"literal\"; // 読み取り専用\n"
    "if (strcmp(s, \"Hello\") == 0) { ... }",
    "文字列 (日本語も可)", "Hello", run_string
};

const Lesson lesson_buffer = {
    "buffer", "文字列", "04 バッファオーバーフローと安全なコピー",
    "strcpy はコピー先の大きさを知らないため、長い文字列を入れると配列の外を上書きします。\n"
    "これがバッファオーバーフローで、数多くのセキュリティ事故の原因になってきました。\n"
    "ここでは 12 バイトの配列の前半 8 バイトを buf、後半 4 バイトを隣の変数 guard に見立て、\n"
    "8 文字以上を入れると guard が壊れる様子を安全に再現します。\n"
    "snprintf はサイズを受け取り必ず終端し、戻り値で「切り詰められたか」を判定できます。\n"
    "strncpy は長い入力で '\\0' を付けない落とし穴があります。",
    "char buf[8];\n"
    "strcpy(buf, input);     // 危険: 長さを確認しない\n"
    "\n"
    "int need = snprintf(buf, sizeof buf, \"%s\", input);\n"
    "if (need >= (int)sizeof buf) {\n"
    "    /* 切り詰められた */\n"
    "}\n"
    "\n"
    "strncpy(buf, input, sizeof buf); // '\\0' が付かないことがある\n"
    "buf[sizeof buf - 1] = '\\0';      // 自分で終端する",
    "コピーする文字列", "ABCDEFGHIJKL", run_buffer
};

const Lesson lesson_struct = {
    "struct", "構造体", "05 構造体のパディングとアラインメント",
    "CPU はデータを「自分の大きさの倍数の住所」から読むと速いため、\n"
    "コンパイラは構造体のメンバーの間に隙間 (パディング) を入れます。\n"
    "offsetof でメンバーの位置、sizeof で全体の大きさを確認できます。\n"
    "メンバーを大きい順に並べるとパディングが減ります。\n"
    "#pragma pack(1) で詰められますが、ファイル形式や通信の定義など必要な場面だけに使います。\n"
    "下の図は struct Bad の実際のバイト列で、灰色がパディングです。",
    "struct Bad  { char c; int i; char d; double x; };\n"
    "struct Good { double x; int i; char c; char d; };\n"
    "\n"
    "offsetof(struct Bad, i);  // 4 (c の後に 3 バイト隙間)\n"
    "sizeof(struct Bad);       // 24\n"
    "sizeof(struct Good);      // 16\n"
    "\n"
    "#pragma pack(push, 1)\n"
    "struct Packed { char c; int i; char d; double x; }; // 14\n"
    "#pragma pack(pop)",
    NULL, NULL, run_struct
};

const Lesson lesson_endian = {
    "endian", "構造体", "06 共用体 (union) とエンディアン",
    "union は全メンバーが同じメモリを共有する型です。\n"
    "同じ 4 バイトを uint32_t としても、バイト配列としても、float としても読めます。\n"
    "これで「数値がメモリ上でどの順にバイトが並ぶか (エンディアン)」が直接見えます。\n"
    "Windows が動く x64 / ARM64 はリトルエンディアンで、下位のバイトが先 (小さい住所) に来ます。\n"
    "ネットワークや一部のファイル形式はビッグエンディアンなので、シフト演算で並べ替えます。",
    "typedef union {\n"
    "    uint32_t u;\n"
    "    uint8_t  b[4];\n"
    "    float    f;\n"
    "} Word;\n"
    "\n"
    "Word w; w.u = 0x12345678;\n"
    "w.b[0];  // 0x78 (リトルエンディアン)\n"
    "\n"
    "uint32_t be = ((v & 0xFF) << 24) | ((v & 0xFF00) << 8)\n"
    "            | ((v >> 8) & 0xFF00) | (v >> 24);",
    "32bit 値 (0x… の16進可)", "0x12345678", run_endian
};

const Lesson lesson_dynamic = {
    "dynamic", "メモリ管理", "10 動的メモリ malloc / realloc / free",
    "実行中に必要な分だけメモリを確保するのが malloc、広げるのが realloc、返すのが free です。\n"
    "C にはガベージコレクションが無いので、確保したら必ず自分で free します。\n"
    "realloc は場所を移動することがあり、そのとき古いアドレスは使えなくなります。\n"
    "このレッスンでは可変長配列 (他言語の List) を自作し、容量 2 倍ずつの成長とアドレスの移動を観察します。\n"
    "free の後に NULL を入れておくと、二重解放や解放後の使用に気付きやすくなります。",
    "typedef struct { int *data; size_t len, cap; } IntVec;\n"
    "\n"
    "bool intvec_push(IntVec *v, int x) {\n"
    "    if (v->len == v->cap) {\n"
    "        size_t ncap = v->cap ? v->cap * 2 : 2;\n"
    "        int *nd = realloc(v->data, ncap * sizeof *nd);\n"
    "        if (!nd) return false;  // 元の data は無事\n"
    "        v->data = nd; v->cap = ncap;\n"
    "    }\n"
    "    v->data[v->len++] = x;\n"
    "    return true;\n"
    "}\n"
    "free(v->data); v->data = NULL;",
    "push する個数 (1〜64)", "10", run_dynamic
};

const Lesson lesson_arena = {
    "arena", "メモリ管理", "11 自作アロケータとリーク検出",
    "メモリ管理を自分で書けるのも C ならではです。\n"
    "アリーナ (領域) アロケータは大きな塊から順に切り出し、最後にまとめて捨てる方式で、\n"
    "ゲームやコンパイラで多用されます。アラインメントに合わせて開始位置を切り上げるのがポイントです。\n"
    "後半はマクロ __LINE__ を使って「どの行で確保したか」を記録し、free 漏れを報告します。\n"
    "実務では MSVC の /fsanitize=address や CRT デバッグヒープ (_CrtDumpMemoryLeaks) を使います。",
    "void *arena_alloc(Arena *a, size_t n, size_t align) {\n"
    "    size_t start = (a->used + align - 1) & ~(align - 1);\n"
    "    if (start + n > a->size) return NULL;\n"
    "    a->used = start + n;\n"
    "    return a->base + start;\n"
    "}\n"
    "void arena_reset(Arena *a) { a->used = 0; } // 一括解放\n"
    "\n"
    "#define TRACK_MALLOC(n) track_malloc_at((n), __LINE__)",
    "確保するブロック数 (1〜10)", "5", run_arena
};

const Lesson lesson_storage = {
    "storage", "メモリ管理", "12 記憶域クラスとメモリ領域",
    "変数は宣言の仕方によって置き場所と寿命が変わります。\n"
    "・関数内の普通の変数 (auto) → スタック。関数を抜けると消える\n"
    "・static ローカル変数 / グローバル変数 → 静的領域 (.data/.bss)。プログラム終了まで残る\n"
    "・文字列リテラルや const グローバル → 読み取り専用領域 (.rdata)\n"
    "・malloc → ヒープ\n"
    "実際のアドレスを並べて、領域ごとに住所が離れていることを確かめます。\n"
    "static ローカル変数は実行ボタンを押すたびに値が増え続けます。",
    "int g_initialized = 123;   // .data\n"
    "int g_zero;                // .bss (0 で初期化)\n"
    "static const char g_rodata[] = \"const\";\n"
    "\n"
    "int call_counter(void) {\n"
    "    static int count = 0;  // 1 回だけ初期化\n"
    "    return ++count;\n"
    "}\n"
    "\n"
    "void f(void) {\n"
    "    int local;               // スタック\n"
    "    int *heap = malloc(4);   // ヒープ\n"
    "    free(heap);\n"
    "}",
    "call_counter() を呼ぶ回数", "3", run_storage
};
