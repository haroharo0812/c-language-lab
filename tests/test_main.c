/*
 * test_main.c — レッスンの部品と全レッスンの実行を確かめるコンソールテスト
 *   外部のテストフレームワークは使わず、マクロだけで作っている。
 */
#include "../src/lessons.h"

#include <stdio.h>
#include <string.h>
#include <limits.h>

static int g_pass, g_fail;

#define CHECK(cond) do {                                                   \
        if (cond) g_pass++;                                                \
        else { g_fail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

static bool out_has(const Out *o, const char *needle)
{
    return o->buf && strstr(o->buf, needle) != NULL;
}

static void test_bits(void)
{
    CHECK(bits_popcount(0) == 0);
    CHECK(bits_popcount(45) == 4);            /* 101101 */
    CHECK(bits_popcount(0xFFFFFFFFu) == 32);
    CHECK(bits_is_pow2(1) && bits_is_pow2(1024));
    CHECK(!bits_is_pow2(0) && !bits_is_pow2(6));
    char s[64];
    bits_to_string(5, 8, s, sizeof s);
    CHECK(strcmp(s, "0000_0101") == 0);
    bits_to_string(0xFFFF, 4, s, 3);          /* 小さいバッファでもはみ出さない */
    CHECK(strlen(s) == 2);
}

static void test_integer(void)
{
    int r = 0;
    CHECK(checked_add_int(1, 2, &r) && r == 3);
    CHECK(!checked_add_int(INT_MAX, 1, &r));
    CHECK(!checked_add_int(INT_MIN, -1, &r));
    CHECK(checked_add_int(INT_MAX, -1, &r) && r == INT_MAX - 1);
    CHECK(is_little_endian());                /* Windows x64 / ARM64 */
    CHECK(bswap32_manual(0x12345678u) == 0x78563412u);
    CHECK(bswap32_manual(bswap32_manual(0xCAFEBABEu)) == 0xCAFEBABEu);
}

static void test_float(void)
{
    unsigned s, e, m;
    float_fields(1.0f, &s, &e, &m);
    CHECK(s == 0 && e == 127 && m == 0);
    float_fields(-2.0f, &s, &e, &m);
    CHECK(s == 1 && e == 128 && m == 0);
    float_fields(0.5f, &s, &e, &m);
    CHECK(e == 126);
}

static void test_arena(void)
{
    unsigned char buf[32];
    Arena a;
    arena_init(&a, buf, sizeof buf);
    unsigned char *p1 = arena_alloc(&a, 1, 1);
    unsigned char *p2 = arena_alloc(&a, 4, 4);
    CHECK(p1 == buf);
    CHECK(p2 == buf + 4);                     /* 4 の倍数に切り上げ */
    unsigned char *p3 = arena_alloc(&a, 8, 8);
    CHECK(p3 == buf + 8);
    CHECK(arena_alloc(&a, 64, 1) == NULL);    /* 入りきらない */
    arena_reset(&a);
    CHECK(a.used == 0 && arena_alloc(&a, 32, 1) == buf);
}

static void test_intvec(void)
{
    IntVec v = {0};
    for (int i = 0; i < 100; i++) CHECK(intvec_push(&v, i * 3));
    CHECK(v.len == 100 && v.cap >= 100);
    CHECK(v.data[99] == 297);
    intvec_free(&v);
    CHECK(v.data == NULL && v.len == 0);
}

static void test_misc(void)
{
    CHECK(sum_ints(0) == 0);
    CHECK(sum_ints(4, 1, 2, 3, 4) == 10);
    CHECK(sum_ints(3, -5, 5, 7) == 7);

    int r;
    char err[64];
    CHECK(safe_divide(10, 2, &r, err, sizeof err) && r == 5 && err[0] == '\0');
    CHECK(!safe_divide(10, 0, &r, err, sizeof err) && strstr(err, "0") != NULL);
    CHECK(!safe_divide(INT_MIN, -1, &r, err, sizeof err));
    CHECK(safe_divide(9, 3, &r, err, sizeof err) && r == 3);   /* 例外の後も使える */

    char buf[8];
    CHECK(safe_copy(buf, sizeof buf, "abc") == 3 && strcmp(buf, "abc") == 0);
    CHECK(safe_copy(buf, sizeof buf, "ABCDEFGHIJ") == 10 && strcmp(buf, "ABCDEFG") == 0);

    int v[8];
    CHECK(param_ints("1, 2  x 3", v, 8) == 3 && v[2] == 3);
    CHECK(param_ints("1 2 3 4 5", v, 2) == 2);
    CHECK(param_long("0x1F", 0) == 31);
    CHECK(param_long("abc", 7) == 7);
    CHECK(param_long(NULL, 9) == 9);

    CHECK(threads_atomic_count(4, 10000) == 40000);
    CHECK(threads_mutex_count(4, 10000) == 40000);
}

static void test_out(void)
{
    Out o;
    out_init(&o);
    for (int i = 0; i < 2000; i++) out_printf(&o, "%04d,", i);   /* realloc で伸びる */
    CHECK(o.len == 2000 * 5 && strlen(o.buf) == o.len);
    for (int i = 0; i < OUT_MAX_CELLS + 10; i++) out_cell(&o, (unsigned char)i, CELL_DATA, "x");
    CHECK(o.ncells == OUT_MAX_CELLS);
    out_reset(&o);
    CHECK(o.len == 0 && o.ncells == 0 && o.buf[0] == '\0');
    out_free(&o);
}

/* 全レッスンを既定の入力と意地悪な入力で実行し、期待する語句が出るか確かめる */
static void test_all_lessons(void)
{
    static const struct { const char *id; const char *param; const char *expect; } cases[] = {
        { "ptr",      "21",            "→ x = 42" },
        { "array",    "1 2 3",         "*(a+i)" },
        { "string",   "あいう",        "UTF-8 の文字数 = 3" },
        { "string",   "abcdefghijklmnopqrstuvwxyz0123", "sizeof(s) = 24" },
        { "buffer",   "ABCDEFGHIJKL",  "書き換えられた" },
        { "buffer",   "abc",           "(無事)" },
        { "struct",   NULL,            "sizeof = 24" },
        { "endian",   "0x12345678",    "0x78, 0x56, 0x34, 0x12" },
        { "bits",     "45",            "1 の個数 (popcount)  = 4" },
        { "integer",  "300",           "unsigned char → 44" },
        { "integer",  "10",            "あふれるので計算しない" },
        { "float",    "1.5",           "符号 0 / 指数 127" },
        { "float",    "0.1",           "0.1 + 0.2 == 0.3 → 偽" },
        { "dynamic",  "20",            "|  32 | " },
        { "dynamic",  "-5",            "1 個 push" },
        { "arena",    "10",            "解放漏れ" },
        { "storage",  "2",             "スタック" },
        { "funcptr",  "5 3 9 1 7",     "qsort 昇順  : 1 3 5 7 9" },
        { "varargs",  "1 2 3 4",       "sum_ints(4, ...) = 10" },
        { "preproc",  "3",             "SQUARE(x + 1)     = 16" },
        { "setjmp",   "0",             "例外を捕まえた" },
        { "setjmp",   "5",             "成功: 結果 = 20" },
        { "modern",   "3.5",           "TYPE_NAME(3) " },
        { "threads",  "2",             "atomic" },
        { "fileio",   "3",             "fread: id=2 name=Bob" },
        { "win32",    NULL,            "フォーム外で実行" },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        int idx = lesson_find(cases[i].id);
        CHECK(idx >= 0);
        if (idx < 0) continue;
        const Lesson *L = lesson_at(idx);
        Out o;
        out_init(&o);
        L->run(&o, cases[i].param ? cases[i].param : L->param_default);
        bool ok = out_has(&o, cases[i].expect);
        if (!ok) printf("  --- %s の出力 ---\n%s\n", cases[i].id, o.buf);
        CHECK(ok);
        out_free(&o);
    }
    /* 全レッスンが説明・コード・実行関数を持ち、id が重複していない */
    for (int i = 0; i < g_lesson_count; i++) {
        const Lesson *L = lesson_at(i);
        CHECK(L && L->run && L->explain && L->code && L->title);
        CHECK(lesson_find(L->id) == i);
        Out o;
        out_init(&o);
        L->run(&o, L->param_default);
        CHECK(o.len > 0);
        out_free(&o);
    }
    CHECK(lesson_at(-1) == NULL && lesson_at(g_lesson_count) == NULL);
}

int main(void)
{
    printf("C Language Lab tests  (__STDC_VERSION__=%ld)\n", (long)__STDC_VERSION__);
    test_bits();
    test_integer();
    test_float();
    test_arena();
    test_intvec();
    test_misc();
    test_out();
    test_all_lessons();
    printf("passed %d / failed %d\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
