/*
 * lessons_func.c — 関数・言語機能・実行環境のレッスン
 *   関数ポインタ / 可変長引数 / プリプロセッサ / setjmp・longjmp /
 *   C11・C23 の新機能 / スレッド / ファイル入出力 / Win32 メッセージ
 */
#include "lessons.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <setjmp.h>
#include <stdalign.h>
#include <threads.h>
#include <stdatomic.h>
#include <time.h>

AppStats g_app_stats;

/* ------------------------------------------------------------------ */
/* 13 関数ポインタとコールバック                                       */
/* ------------------------------------------------------------------ */
static int cmp_asc(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);    /* x - y はオーバーフローしうるので使わない */
}
static int cmp_desc(const void *a, const void *b) { return cmp_asc(b, a); }

typedef int (*BinOp)(int, int);
static int op_add(int a, int b) { return a + b; }
static int op_sub(int a, int b) { return a - b; }
static int op_mul(int a, int b) { return a * b; }
static int op_max(int a, int b) { return a > b ? a : b; }

static int fold(const int *v, int n, BinOp op)
{
    int acc = v[0];
    for (int i = 1; i < n; i++) acc = op(acc, v[i]);
    return acc;
}

static void print_ints(Out *o, const char *label, const int *v, int n)
{
    out_printf(o, "%s", label);
    for (int i = 0; i < n; i++) out_printf(o, " %d", v[i]);
    out_printf(o, "\n");
}

static void run_funcptr(Out *o, const char *param)
{
    int v[16];
    int n = param_ints(param, v, 16);
    if (n == 0) { v[0] = 5; v[1] = 3; v[2] = 9; v[3] = 1; v[4] = 7; n = 5; }

    print_ints(o, "入力        :", v, n);
    qsort(v, (size_t)n, sizeof v[0], cmp_asc);
    print_ints(o, "qsort 昇順  :", v, n);
    qsort(v, (size_t)n, sizeof v[0], cmp_desc);
    print_ints(o, "qsort 降順  :", v, n);
    out_printf(o, "→ qsort は「比べ方」を関数ポインタで受け取る汎用ソート\n\n");

    static const struct { const char *name; BinOp fn; } table[] = {
        { "add", op_add }, { "sub", op_sub }, { "mul", op_mul }, { "max", op_max },
    };
    out_printf(o, "関数ポインタの表で畳み込み (fold):\n");
    for (size_t i = 0; i < sizeof table / sizeof table[0]; i++)
        out_printf(o, "  %-3s  関数のアドレス %p  → 結果 %d\n", table[i].name,
                   (void *)(uintptr_t)table[i].fn, fold(v, n, table[i].fn));

    BinOp f = op_add;
    out_printf(o, "\nBinOp f = op_add;  f(2,3) = %d,  (*f)(2,3) = %d (どちらの書き方も可)\n",
               f(2, 3), (*f)(2, 3));
    out_printf(o, "→ Win32 のウィンドウプロシージャ (WndProc) もこの仕組みで呼ばれている");

    out_vis_title(o, "変数 f (関数ポインタ) の 8 バイト = op_add のコードの住所");
    out_bytes(o, &f, sizeof f, CELL_PTR, "f");
}

/* ------------------------------------------------------------------ */
/* 14 可変長引数 (va_list)                                             */
/* ------------------------------------------------------------------ */
int sum_ints(int count, ...)
{
    va_list ap;
    va_start(ap, count);
    int s = 0;
    for (int i = 0; i < count; i++) s += va_arg(ap, int);
    va_end(ap);
    return s;
}

/* %d %s %c %x %f だけを理解する自作 printf */
static void mini_printf(Out *o, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    for (const char *p = fmt; *p; p++) {
        if (*p != '%' || p[1] == '\0') { out_printf(o, "%c", *p); continue; }
        switch (*++p) {
        case 'd': out_printf(o, "%d", va_arg(ap, int)); break;
        case 'x': out_printf(o, "%x", va_arg(ap, unsigned)); break;
        case 'c': out_printf(o, "%c", (char)va_arg(ap, int));    break;  /* char は int に昇格 */
        case 'f': out_printf(o, "%.2f", va_arg(ap, double)); break;      /* float は double に昇格 */
        case 's': out_printf(o, "%s", va_arg(ap, const char *)); break;
        case '%': out_printf(o, "%%"); break;
        default:  out_printf(o, "?"); break;
        }
    }
    va_end(ap);
}

static void run_varargs(Out *o, const char *param)
{
    int v[6] = {0};
    int n = param_ints(param, v, 6);
    if (n == 0) { v[0] = 1; v[1] = 2; v[2] = 3; v[3] = 4; n = 4; }

    int s = 0;
    switch (n) {   /* 可変長引数は「呼び出し側で個数が決まる」のでここで分岐 */
    case 1: s = sum_ints(1, v[0]); break;
    case 2: s = sum_ints(2, v[0], v[1]); break;
    case 3: s = sum_ints(3, v[0], v[1], v[2]); break;
    case 4: s = sum_ints(4, v[0], v[1], v[2], v[3]); break;
    case 5: s = sum_ints(5, v[0], v[1], v[2], v[3], v[4]); break;
    default: s = sum_ints(6, v[0], v[1], v[2], v[3], v[4], v[5]); break;
    }
    out_printf(o, "sum_ints(%d, ...) = %d\n\n", n, s);

    out_printf(o, "自作 mini_printf の出力:\n  ");
    float f = 3.14159f;
    char c = 'C';
    mini_printf(o, "int=%d hex=%x char=%c float=%f str=%s 100%%\n", v[0], 255u, c, (double)f, "OK");
    out_printf(o, "\n既定の実引数昇格: char/short → int, float → double で渡る\n");
    out_printf(o, "→ va_arg(ap, float) や va_arg(ap, char) と書くのは誤り\n");
    out_printf(o, "→ 個数も型も受け取る側には伝わらない。書式文字列と引数がずれると未定義動作\n");
    out_printf(o, "  (printf(\"%%d\", 1.5) のような誤りは /W4 や静的解析で警告させる)");
}

/* ------------------------------------------------------------------ */
/* 15 プリプロセッサ                                                   */
/* ------------------------------------------------------------------ */
#define STR_(x)        #x
#define STR(x)         STR_(x)          /* 2 段にするとマクロを展開してから文字列化 */
#define CAT(a, b)      a##b
#define SQUARE_BAD(x)  x * x
#define SQUARE(x)      ((x) * (x))
#define MAX(a, b)      ((a) > (b) ? (a) : (b))
#define VERSION        42

/* X マクロ: 1 か所のリストから enum と名前表を同時に作る */
#define COLOR_LIST(X) X(RED, 0xFF0000) X(GREEN, 0x00FF00) X(BLUE, 0x0000FF) X(GRAY, 0x808080)
#define AS_ENUM(name, rgb) COLOR_##name,
#define AS_NAME(name, rgb) #name,
#define AS_RGB(name, rgb)  rgb,
enum Color { COLOR_LIST(AS_ENUM) COLOR_COUNT };
static const char *const color_names[] = { COLOR_LIST(AS_NAME) };
static const unsigned color_rgb[] = { COLOR_LIST(AS_RGB) };

static int g_eval_count;
static int next_value(int v) { g_eval_count++; return v; }

static void run_preproc(Out *o, const char *param)
{
    int x = (int)param_long(param, 3);
    int CAT(my, Var) = 7;   /* myVar という変数名になる */

    out_printf(o, "#x 文字列化     : STR_(VERSION) = \"%s\",  STR(VERSION) = \"%s\"\n",
               STR_(VERSION), STR(VERSION));
    out_printf(o, "## 連結         : CAT(my, Var) → myVar = %d\n\n", myVar);

    out_printf(o, "x = %d のとき\n", x);
    out_printf(o, "  SQUARE_BAD(x + 1) = %d   ← x + 1 * x + 1 に展開される!\n", SQUARE_BAD(x + 1));
    out_printf(o, "  SQUARE(x + 1)     = %d   ← 引数と全体を括弧で囲む\n\n", SQUARE(x + 1));

    g_eval_count = 0;
    int m = MAX(next_value(x), next_value(1));
    out_printf(o, "MAX(next_value(%d), next_value(1)) = %d,  関数が呼ばれた回数 = %d\n", x, m, g_eval_count);
    out_printf(o, "  ← マクロは引数を「コピー」するので大きい方が 2 回評価される (副作用に注意)\n\n");

    out_printf(o, "X マクロで生成した enum と名前表:\n");
    for (int i = 0; i < COLOR_COUNT; i++)
        out_printf(o, "  %d = COLOR_%-5s #%06X\n", i, color_names[i], color_rgb[i]);

    out_printf(o, "\n定義済みマクロ:\n");
    out_printf(o, "  __FILE__ = %s\n  __LINE__ = %d\n  __func__ = %s\n", __FILE__, __LINE__, __func__);
    out_printf(o, "  __DATE__ %s __TIME__ %s (ビルド日時)\n", __DATE__, __TIME__);
    out_printf(o, "  __STDC_VERSION__ = %ldL\n", (long)__STDC_VERSION__);
#ifdef _MSC_VER
    out_printf(o, "  _MSC_VER = %d (MSVC のバージョン)\n", _MSC_VER);
#endif
#ifdef _WIN64
    out_printf(o, "  _WIN64 が定義されている → 64bit ビルド\n");
#endif
#ifdef NDEBUG
    out_printf(o, "  NDEBUG が定義されている → assert() は無効 (リリースビルド)");
#else
    out_printf(o, "  NDEBUG は未定義 → assert() は有効");
#endif
}

/* ------------------------------------------------------------------ */
/* 16 setjmp / longjmp                                                 */
/* ------------------------------------------------------------------ */
static jmp_buf *g_handler;
static const char *g_error;

static void throw_error(const char *msg)
{
    g_error = msg;
    longjmp(*g_handler, 1);    /* setjmp の場所まで一気に戻る */
}

static int divide_or_throw(int a, int b)
{
    if (b == 0) throw_error("0 で割ろうとした");
    if (a == -2147483647 - 1 && b == -1) throw_error("INT_MIN / -1 はあふれる");
    return a / b;
}

static int deep_calc(int a, int b, int depth)
{
    if (depth > 0) return deep_calc(a, b, depth - 1) + 0;   /* 何段も深く潜る */
    return divide_or_throw(a, b);
}

bool safe_divide(int a, int b, int *result, char *err, size_t errsz)
{
    jmp_buf env;
    jmp_buf *saved = g_handler;
    g_handler = &env;
    if (setjmp(env) == 0) {               /* 1 回目: 0 が返る */
        *result = deep_calc(a, b, 5);
        g_handler = saved;
        if (err && errsz) err[0] = '\0';
        return true;
    }
    g_handler = saved;                    /* 2 回目: longjmp で戻ってきた */
    if (err && errsz) snprintf(err, errsz, "%s", g_error);
    return false;
}

static void run_setjmp(Out *o, const char *param)
{
    int b = (int)param_long(param, 0);
    int r;
    char err[64];

    out_printf(o, "safe_divide(100, %d) を呼ぶ (内部で 5 段の再帰の奥で割り算)\n", b);
    if (safe_divide(100, b, &r, err, sizeof err))
        out_printf(o, "  成功: 結果 = %d\n\n", r);
    else
        out_printf(o, "  ★ 例外を捕まえた: %s\n  → 途中の 5 段の関数を飛び越えて setjmp の位置に戻った\n\n", err);

    out_printf(o, "続けて 3 件まとめて実行:\n");
    const int divisors[] = { 4, 0, 7 };
    for (int i = 0; i < 3; i++) {
        if (safe_divide(84, divisors[i], &r, err, sizeof err))
            out_printf(o, "  84 / %d = %d\n", divisors[i], r);
        else
            out_printf(o, "  84 / %d → エラー「%s」(処理は続行)\n", divisors[i], err);
    }
    out_printf(o, "\n注意:\n");
    out_printf(o, "・setjmp 後に変更したローカル変数は volatile にしないと値が保証されない\n");
    out_printf(o, "・longjmp は free や fclose を飛ばすので、リソースの後始末に気を付ける\n");
    out_printf(o, "・C++ の例外や Windows の SEH (__try/__except) とは別の仕組み");
}

/* ------------------------------------------------------------------ */
/* 17 C11 / C17 / C23 の新しい書き方                                   */
/* ------------------------------------------------------------------ */
#define TYPE_NAME(x) _Generic((x),          \
    int: "int", unsigned: "unsigned",      \
    long: "long", long long: "long long",  \
    float: "float", double: "double",      \
    char *: "char *", const char *: "const char *", \
    default: "その他")

#define SWAP(a, b) do { typeof(a) tmp_ = (a); (a) = (b); (b) = tmp_; } while (0)

static_assert(sizeof(int) == 4, "このプログラムは int=32bit を前提にしている");
static_assert(sizeof(void *) == 8);          /* C23: メッセージ省略可 */

typedef struct {
    int kind;
    union {                  /* C11: 無名共用体 */
        int    i;
        double d;
    };
} Value;

[[maybe_unused]] static int unused_helper(void) { return 0; }   /* C23 属性 */

static void run_modern(Out *o, const char *param)
{
    double d = (param && *param) ? strtod(param, NULL) : 3.5;
    float f = (float)d;
    int i = (int)d;

    out_printf(o, "_Generic (C11) — 型で分岐するマクロ\n");
    out_printf(o, "  TYPE_NAME(%d)     = %s\n", i, TYPE_NAME(i));
    out_printf(o, "  TYPE_NAME(%gf)  = %s\n", (double)f, TYPE_NAME(f));
    out_printf(o, "  TYPE_NAME(%g)   = %s\n", d, TYPE_NAME(d));
    out_printf(o, "  TYPE_NAME(10L)    = %s\n", TYPE_NAME(10L));
    out_printf(o, "  TYPE_NAME(\"abc\")  = %s\n\n", TYPE_NAME("abc"));

    int a = 1, b = 2;
    SWAP(a, b);
    double da = 1.5, db = -2.5;
    SWAP(da, db);
    out_printf(o, "typeof (C23) で型を問わない SWAP: a=%d b=%d / da=%g db=%g\n\n", a, b, da, db);

    int bin = 0b1010'1010;   /* C23: 2 進数リテラルと桁区切り */
    out_printf(o, "0b1010'1010 = %d (C23 の 2 進リテラル + 桁区切り ')\n", bin);
    int zeros[4] = {};        /* C23: 空の初期化子 */
    out_printf(o, "int zeros[4] = {};  → %d %d %d %d\n\n", zeros[0], zeros[1], zeros[2], zeros[3]);

    Value v = { .kind = 2, .d = d };          /* 指示付き初期化子 (C99) */
    out_printf(o, "指示付き初期化子 + 無名共用体: Value v = { .kind = 2, .d = %g }  v.d=%g\n", d, v.d);
    int *pt = (int[]){ 10, 20, 30 };          /* 複合リテラル (C99) */
    out_printf(o, "複合リテラル (int[]){10,20,30} → pt[2] = %d\n", pt[2]);
    alignas(32) static unsigned char aligned_buf[64];
    out_printf(o, "alignas(32) の配列アドレス %p → 32 の倍数? %s\n\n", (void *)aligned_buf,
               ((uintptr_t)aligned_buf % 32) == 0 ? "はい" : "いいえ");

    out_printf(o, "このPCの MSVC (/std:clatest) で実際にコンパイルして確かめた C23 機能:\n");
    out_printf(o, " ○ typeof, typeof_unqual\n");
    out_printf(o, " ○ [[nodiscard]] [[maybe_unused]] などの属性\n");
    out_printf(o, " ○ 0b リテラル, 桁区切り ', {} 初期化\n");
    out_printf(o, " ○ メッセージ無し static_assert, thread_local, #warning\n");
    out_printf(o, " × nullptr, constexpr, _BitInt(N), #embed\n");
    out_printf(o, " × bool/true のキーワード化 (<stdbool.h> で代用)\n");
    out_printf(o, " × <stdbit.h>, <stdckdint.h>\n");
    out_printf(o, " × enum の基底型指定, 名前なし仮引数, u8'a'\n");
    out_printf(o, " × VLA (可変長配列。MSVC は対応予定なし)");
}

/* ------------------------------------------------------------------ */
/* 18 スレッドとアトミック (C11 <threads.h>)                            */
/* ------------------------------------------------------------------ */
typedef struct {
    int per_thread;
    long *plain;          /* 同期なし (データ競合 = 未定義動作の例) */
    atomic_long *atom;
    mtx_t *mtx;
    long *guarded;
    int mode;             /* 0: plain, 1: atomic, 2: mutex */
} Job;

static int worker(void *arg)
{
    Job *j = arg;
    for (int i = 0; i < j->per_thread; i++) {
        if (j->mode == 0) {
            volatile long *p = j->plain;   /* 読んで +1 して書く = 3 手順の間に割り込まれる */
            *p = *p + 1;
        } else if (j->mode == 1) {
            atomic_fetch_add(j->atom, 1);
        } else {
            mtx_lock(j->mtx);
            (*j->guarded)++;
            mtx_unlock(j->mtx);
        }
    }
    return 0;
}

static long run_jobs(int nthreads, int per_thread, int mode, double *ms)
{
    long plain = 0, guarded = 0;
    atomic_long atom = 0;
    mtx_t mtx;
    mtx_init(&mtx, mtx_plain);
    Job job = { per_thread, &plain, &atom, &mtx, &guarded, mode };
    thrd_t th[16];

    struct timespec t0, t1;
    timespec_get(&t0, TIME_UTC);
    int started = 0;
    for (int i = 0; i < nthreads && i < 16; i++)
        if (thrd_create(&th[i], worker, &job) == thrd_success) started++;
    for (int i = 0; i < started; i++) thrd_join(th[i], NULL);
    timespec_get(&t1, TIME_UTC);
    mtx_destroy(&mtx);

    if (ms) *ms = (double)(t1.tv_sec - t0.tv_sec) * 1000.0 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6;
    return mode == 0 ? plain : mode == 1 ? (long)atomic_load(&atom) : guarded;
}

long threads_atomic_count(int nthreads, int per_thread) { return run_jobs(nthreads, per_thread, 1, NULL); }
long threads_mutex_count(int nthreads, int per_thread)  { return run_jobs(nthreads, per_thread, 2, NULL); }

static void run_threads(Out *o, const char *param)
{
    long n = param_long(param, 4);
    if (n < 1) n = 1;
    if (n > 16) n = 16;
    const int per = 200000;
    long expected = n * per;
    double ms;

    out_printf(o, "%ld 個のスレッドが共有カウンタを %d 回ずつ +1 する (正解 %ld)\n\n", n, per, expected);
    long r0 = run_jobs((int)n, per, 0, &ms);
    out_printf(o, "同期なし   : %8ld  %s  %.1f ms\n", r0, r0 == expected ? "(たまたま一致)" : "★ 数が消えた!", ms);
    long r1 = run_jobs((int)n, per, 1, &ms);
    out_printf(o, "atomic     : %8ld  %s  %.1f ms\n", r1, r1 == expected ? "正しい" : "?", ms);
    long r2 = run_jobs((int)n, per, 2, &ms);
    out_printf(o, "mtx_lock   : %8ld  %s  %.1f ms\n\n", r2, r2 == expected ? "正しい" : "?", ms);

    out_printf(o, "・同期なしの ++ は「読む→足す→書く」の途中で他スレッドに割り込まれ、更新が失われる\n");
    out_printf(o, "  (C ではこれをデータ競合と呼び、未定義動作。ここでは観察用にわざと書いている)\n");
    out_printf(o, "・atomic_fetch_add は CPU の 1 命令 (lock xadd) で安全に足す\n");
    out_printf(o, "・mutex は区間全体を守れるが、ロックの出入りの分だけ遅い\n");
    out_printf(o, "・threads.h は C11 の標準。MSVC は VS2022 17.8 から対応 (atomics は /experimental:c11atomics)");
}

/* ------------------------------------------------------------------ */
/* 19 ファイル入出力 (テキストモードとバイナリモード)                   */
/* ------------------------------------------------------------------ */
typedef struct {
    int    id;
    char   name[12];
    double score;
} Record;

static void temp_path(char *dst, size_t n, const char *file)
{
    const char *t = getenv("TEMP");
    snprintf(dst, n, "%s\\%s", t ? t : ".", file);
}

static long file_size(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fclose(fp);
    return sz;
}

static void run_fileio(Out *o, const char *param)
{
    long count = param_long(param, 3);
    if (count < 1) count = 1;
    if (count > 8) count = 8;
    static const char *names[] = { "Alice", "Bob", "Carol", "Dave", "Eve", "Frank", "Grace", "Heidi" };

    char path[260];
    temp_path(path, sizeof path, "clab_records.bin");

    FILE *fp = fopen(path, "wb");
    if (!fp) { out_printf(o, "fopen 失敗: %s\n", path); return; }
    for (long i = 0; i < count; i++) {
        Record r = { 0 };
        r.id = (int)(i + 1);
        snprintf(r.name, sizeof r.name, "%s", names[i]);
        r.score = 60.0 + (double)i * 7.5;
        fwrite(&r, sizeof r, 1, fp);        /* 構造体をそのままバイト列で書く */
    }
    fclose(fp);
    out_printf(o, "fopen(\"%s\", \"wb\")\n", path);
    out_printf(o, "Record (sizeof=%zu) を %ld 件 fwrite → ファイルサイズ %ld バイト\n\n",
               sizeof(Record), count, file_size(path));

    fp = fopen(path, "rb");
    if (!fp) { out_printf(o, "読み込み失敗\n"); return; }
    Record r;
    long target = count >= 2 ? 1 : 0;
    fseek(fp, target * (long)sizeof(Record), SEEK_SET);   /* ランダムアクセス */
    if (fread(&r, sizeof r, 1, fp) == 1)
        out_printf(o, "fseek で %ld 件目に飛んで fread: id=%d name=%s score=%.1f\n",
                   target + 1, r.id, r.name, r.score);
    rewind(fp);
    unsigned char head[sizeof(Record)];
    size_t got = fread(head, 1, sizeof head, fp);
    fclose(fp);

    char tpath[260], bpath[260];
    temp_path(tpath, sizeof tpath, "clab_text.txt");
    temp_path(bpath, sizeof bpath, "clab_bin.txt");
    FILE *ft = fopen(tpath, "w");
    FILE *fb = fopen(bpath, "wb");
    if (ft) { fputs("a\nb\n", ft); fclose(ft); }
    if (fb) { fputs("a\nb\n", fb); fclose(fb); }
    out_printf(o, "\n\"a\\nb\\n\" (4 文字) を書いた結果\n");
    out_printf(o, "  テキストモード \"w\"  → %ld バイト (Windows では \\n が \\r\\n に変換される)\n", file_size(tpath));
    out_printf(o, "  バイナリモード \"wb\" → %ld バイト (変換なし)\n", file_size(bpath));
    out_printf(o, "→ 画像や構造体を読み書きするときは必ず \"rb\" / \"wb\"\n");
    out_printf(o, "→ 構造体をそのまま保存するとパディングやエンディアンまで保存される (別環境では読めないことも)");
    remove(tpath);
    remove(bpath);

    out_vis_title(o, "ファイル先頭の Record 1 件分 (id / name[12] / パディング / score)");
    for (size_t k = 0; k < got; k++) {
        const char *lb = NULL;
        CellKind kind = CELL_PAD;
        if (k < 4) { kind = CELL_DATA; lb = k == 0 ? "id" : NULL; }
        else if (k < 16) { kind = head[k] ? CELL_ALT : CELL_NUL; lb = k == 4 ? "name" : NULL; }
        else if (k >= offsetof(Record, score)) { kind = CELL_DATA; lb = k == offsetof(Record, score) ? "score" : NULL; }
        else lb = "pad";
        out_cell(o, head[k], kind, lb);
    }
}

/* ------------------------------------------------------------------ */
/* 20 このフォーム自身: Win32 メッセージループ                          */
/* ------------------------------------------------------------------ */
static void run_win32(Out *o, const char *param)
{
    (void)param;
    if (!g_app_stats.has_window) {
        out_printf(o, "(フォーム外で実行されたため、メッセージの集計はありません)\n");
        return;
    }
    out_printf(o, "このウィンドウが起動してから WndProc が受け取ったメッセージ数\n\n");
    out_printf(o, "  合計             %8lu\n", g_app_stats.total);
    out_printf(o, "  WM_PAINT         %8lu  (再描画の依頼)\n", g_app_stats.paint);
    out_printf(o, "  WM_MOUSEMOVE     %8lu  (マウスを動かすと増える)\n", g_app_stats.mouse_move);
    out_printf(o, "  WM_COMMAND       %8lu  (ボタン・一覧の操作)\n", g_app_stats.command);
    out_printf(o, "  WM_SIZE          %8lu  (ウィンドウの大きさ変更)\n", g_app_stats.size);
    out_printf(o, "  WM_TIMER         %8lu  (1 秒ごとのタイマー)\n", g_app_stats.timer);
    out_printf(o, "  WM_KEYDOWN 等    %8lu\n", g_app_stats.key);
    out_printf(o, "  その他           %8lu\n\n", g_app_stats.other);
    out_printf(o, "マウスを動かしたりウィンドウの大きさを変えてから、もう一度「実行」すると数が増えます。\n");
    out_printf(o, "画面は「メッセージが届く → WndProc の switch で処理 → 次を待つ」の繰り返しで動いています。");
}

/* ------------------------------------------------------------------ */
const Lesson lesson_funcptr = {
    "funcptr", "関数", "13 関数ポインタとコールバック",
    "C では関数も住所を持ち、その住所を変数に入れて後から呼び出せます (関数ポインタ)。\n"
    "標準ライブラリの qsort は「2 つの要素の比べ方」を関数ポインタで受け取るので、\n"
    "どんな型の配列でも並べ替えられます。これがコールバックの基本形です。\n"
    "関数ポインタの表を使うと、switch を書かずに処理を切り替えられます (ディスパッチテーブル)。\n"
    "C++ の仮想関数や C# のデリゲートは、内部でこの仕組みを使っています。",
    "int cmp_asc(const void *a, const void *b) {\n"
    "    int x = *(const int *)a, y = *(const int *)b;\n"
    "    return (x > y) - (x < y);\n"
    "}\n"
    "qsort(v, n, sizeof v[0], cmp_asc);\n"
    "\n"
    "typedef int (*BinOp)(int, int);\n"
    "int fold(const int *v, int n, BinOp op) {\n"
    "    int acc = v[0];\n"
    "    for (int i = 1; i < n; i++) acc = op(acc, v[i]);\n"
    "    return acc;\n"
    "}\n"
    "fold(v, n, op_add);",
    "整数を空白区切り", "5 3 9 1 7", run_funcptr
};

const Lesson lesson_varargs = {
    "varargs", "関数", "14 可変長引数 (va_list)",
    "printf のように引数の数が決まっていない関数は <stdarg.h> で作ります。\n"
    "va_start で読み始め、va_arg で 1 つずつ型を指定して取り出し、va_end で終わります。\n"
    "受け取る側には個数も型も伝わらないので、最初の引数 (個数や書式文字列) で教える必要があります。\n"
    "char や float は渡すときに int / double に「昇格」するため、va_arg も int / double で受けます。\n"
    "この学習アプリの出力関数 out_printf も、va_list を vsnprintf に渡して作っています。",
    "int sum_ints(int count, ...) {\n"
    "    va_list ap;\n"
    "    va_start(ap, count);\n"
    "    int s = 0;\n"
    "    for (int i = 0; i < count; i++)\n"
    "        s += va_arg(ap, int);\n"
    "    va_end(ap);\n"
    "    return s;\n"
    "}\n"
    "sum_ints(4, 1, 2, 3, 4);   // 10\n"
    "\n"
    "case 'f': va_arg(ap, double); // float ではない",
    "整数を空白区切り(最大6個)", "1 2 3 4", run_varargs
};

const Lesson lesson_preproc = {
    "preproc", "プリプロセッサ", "15 プリプロセッサとマクロ",
    "C のソースはコンパイルの前に「プリプロセッサ」で文字の置き換えを受けます。\n"
    "#define のマクロは関数ではなく単なるテキスト置換なので、括弧を忘れると計算順序が狂い、\n"
    "引数が 2 回評価される副作用も起きます。\n"
    "# で文字列化、## で識別子の連結ができ、X マクロを使えば 1 つのリストから\n"
    "enum と名前の表を同時に生成できます。__FILE__ や __LINE__ はログやデバッグに使います。",
    "#define SQUARE_BAD(x) x * x\n"
    "#define SQUARE(x)     ((x) * (x))\n"
    "#define STR(x)        #x\n"
    "#define CAT(a, b)     a##b\n"
    "\n"
    "SQUARE_BAD(3 + 1)  // 3 + 1 * 3 + 1 = 7\n"
    "SQUARE(3 + 1)      // 16\n"
    "\n"
    "#define COLOR_LIST(X) X(RED) X(GREEN) X(BLUE)\n"
    "#define AS_ENUM(n) COLOR_##n,\n"
    "#define AS_NAME(n) #n,\n"
    "enum Color { COLOR_LIST(AS_ENUM) };\n"
    "const char *names[] = { COLOR_LIST(AS_NAME) };",
    "整数 x", "3", run_preproc
};

const Lesson lesson_setjmp = {
    "setjmp", "関数", "16 setjmp / longjmp で例外風処理",
    "C には try / catch がありません。代わりに <setjmp.h> の setjmp で「戻る地点」を保存し、\n"
    "longjmp でそこへ一気に戻ることで、深い関数呼び出しの奥からエラーを伝えられます。\n"
    "setjmp は 1 回目は 0 を返し、longjmp で戻ってきたときは 0 以外を返すという変わった関数です。\n"
    "途中の関数の後始末 (free や fclose) は飛ばされるので、使いどころは限られます。\n"
    "割る数に 0 を入れて実行すると、5 段深い再帰の奥から復帰する様子が見られます。",
    "jmp_buf env;\n"
    "\n"
    "int divide_or_throw(int a, int b) {\n"
    "    if (b == 0) longjmp(env, 1);  // setjmp まで戻る\n"
    "    return a / b;\n"
    "}\n"
    "\n"
    "if (setjmp(env) == 0) {\n"
    "    r = deep_calc(100, b, 5);  // try\n"
    "} else {\n"
    "    /* catch: longjmp で戻ってきた */\n"
    "}",
    "割る数", "0", run_setjmp
};

const Lesson lesson_modern = {
    "modern", "C11/C23", "17 C11・C23 の新しい書き方",
    "C 言語も規格改定で進化しています (C89 → C99 → C11 → C17 → C23)。\n"
    "C11 では型によって処理を選ぶ _Generic、コンパイル時チェックの _Static_assert、\n"
    "スレッドとアトミックが入りました。C23 (ISO/IEC 9899:2024) では typeof、[[属性]]、\n"
    "2 進数リテラル、桁区切り、nullptr、constexpr などが追加されました。\n"
    "このアプリは MSVC の /std:clatest でビルドしており、実際に使える機能だけを使っています。\n"
    "このPCで確かめた対応状況も出力に表示します。",
    "#define TYPE_NAME(x) _Generic((x), \\\n"
    "    int: \"int\", double: \"double\", default: \"その他\")\n"
    "\n"
    "#define SWAP(a, b) do { typeof(a) t = (a); \\\n"
    "    (a) = (b); (b) = t; } while (0)\n"
    "\n"
    "static_assert(sizeof(int) == 4, \"int=32bit\");\n"
    "int bin = 0b1010'1010;        // C23\n"
    "int zeros[4] = {};            // C23\n"
    "Value v = { .kind = 2, .d = 3.5 };\n"
    "int *pt = (int[]){10, 20, 30};",
    "実数", "3.5", run_modern
};

const Lesson lesson_threads = {
    "threads", "C11/C23", "18 スレッドとアトミック (threads.h)",
    "C11 で標準ライブラリにスレッド (<threads.h>) とアトミック (<stdatomic.h>) が入りました。\n"
    "複数のスレッドが同じ変数を同期なしに ++ すると、「読む・足す・書く」の間に割り込まれて\n"
    "更新が消えます (データ競合。C では未定義動作)。\n"
    "atomic_fetch_add か mtx_lock / mtx_unlock で守ると正しい数になります。\n"
    "スレッド数を変えて、同期なしの結果がどれだけずれるか、速度がどう違うかを比べてください。",
    "int worker(void *arg) {\n"
    "    for (int i = 0; i < N; i++) {\n"
    "        counter++;                       // 危険\n"
    "        atomic_fetch_add(&acounter, 1);  // 安全\n"
    "        mtx_lock(&m); guarded++; mtx_unlock(&m);\n"
    "    }\n"
    "    return 0;\n"
    "}\n"
    "\n"
    "thrd_t th[4];\n"
    "for (int i = 0; i < 4; i++) thrd_create(&th[i], worker, NULL);\n"
    "for (int i = 0; i < 4; i++) thrd_join(th[i], NULL);",
    "スレッド数 (1〜16)", "4", run_threads
};

const Lesson lesson_fileio = {
    "fileio", "入出力", "19 ファイル入出力とバイナリ",
    "C のファイル操作は FILE * を fopen で開き、fread / fwrite / fseek / fclose で扱います。\n"
    "構造体を fwrite するとメモリ上のバイト列 (パディングも含む) がそのまま保存されます。\n"
    "fseek で位置を計算して飛べるので、固定長レコードは何件目でも直接読めます。\n"
    "Windows ではテキストモード (\"w\") で書くと \\n が \\r\\n に変換されるので、\n"
    "バイナリデータは必ず \"wb\" / \"rb\" で開きます。ファイルは %TEMP% に作って最後に消します。",
    "typedef struct { int id; char name[12]; double score; } Record;\n"
    "\n"
    "FILE *fp = fopen(path, \"wb\");\n"
    "fwrite(&r, sizeof r, 1, fp);\n"
    "fclose(fp);\n"
    "\n"
    "fp = fopen(path, \"rb\");\n"
    "fseek(fp, 1 * (long)sizeof(Record), SEEK_SET); // 2 件目\n"
    "fread(&r, sizeof r, 1, fp);\n"
    "fclose(fp);",
    "書き込む件数 (1〜8)", "3", run_fileio
};

const Lesson lesson_win32 = {
    "win32", "入出力", "20 このフォーム自身 (Win32 API)",
    "このフォームアプリは C# や C++ の部品を使わず、C 言語と Win32 API だけで作られています。\n"
    "WinMain で RegisterClassEx と CreateWindowEx を呼び、GetMessage → DispatchMessage の\n"
    "メッセージループを回すと、Windows がウィンドウプロシージャ WndProc を関数ポインタで呼び出します。\n"
    "ボタンも一覧もテキストボックスも、すべて「メッセージ」でやり取りしています。\n"
    "実行すると、起動してから届いたメッセージの数を種類別に表示します。",
    "LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {\n"
    "    switch (msg) {\n"
    "    case WM_COMMAND: /* ボタンが押された */ return 0;\n"
    "    case WM_PAINT:   /* 描画する */          return 0;\n"
    "    case WM_DESTROY: PostQuitMessage(0);    return 0;\n"
    "    }\n"
    "    return DefWindowProcW(h, msg, wp, lp);\n"
    "}\n"
    "\n"
    "MSG m;\n"
    "while (GetMessageW(&m, NULL, 0, 0) > 0) {\n"
    "    TranslateMessage(&m);\n"
    "    DispatchMessageW(&m);   // WndProc が呼ばれる\n"
    "}",
    NULL, NULL, run_win32
};
