/*
 * lessons_bits.c — ビットと数値表現のレッスン
 *   ビット演算 / 整数の型と未定義動作 / 浮動小数点の中身
 */
#include "lessons.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <float.h>
#include <math.h>

/* ------------------------------------------------------------------ */
/* 07 ビット演算とフラグ                                               */
/* ------------------------------------------------------------------ */
unsigned bits_popcount(uint32_t v)
{
    unsigned n = 0;
    while (v) { v &= v - 1; n++; }   /* 一番下の 1 を 1 個ずつ消す */
    return n;
}

bool bits_is_pow2(uint32_t v)
{
    return v != 0 && (v & (v - 1)) == 0;
}

void bits_to_string(uint32_t v, int width, char *dst, size_t dstsz)
{
    size_t k = 0;
    for (int i = width - 1; i >= 0 && k + 1 < dstsz; i--) {
        dst[k++] = (v >> i) & 1u ? '1' : '0';
        if (i % 4 == 0 && i != 0 && k + 1 < dstsz) dst[k++] = '_';
    }
    dst[k] = '\0';
}

enum {
    PERM_READ  = 1u << 0,
    PERM_WRITE = 1u << 1,
    PERM_EXEC  = 1u << 2,
};

static void run_bits(Out *o, const char *param)
{
    uint32_t v = (uint32_t)strtoul(param && *param ? param : "45", NULL, 0);
    char s[64];

    bits_to_string(v, 16, s, sizeof s);
    out_printf(o, "v           = %5u = 0b%s\n", v, s);
    bits_to_string(v << 1, 16, s, sizeof s);
    out_printf(o, "v << 1      = %5u = 0b%s  (2倍)\n", (v << 1) & 0xFFFF, s);
    bits_to_string(v >> 1, 16, s, sizeof s);
    out_printf(o, "v >> 1      = %5u = 0b%s  (半分)\n", v >> 1, s);
    bits_to_string(~v, 16, s, sizeof s);
    out_printf(o, "~v (下16bit)        = 0b%s  (反転)\n", s);
    bits_to_string(v & 0x0F, 16, s, sizeof s);
    out_printf(o, "v & 0x0F    = %5u = 0b%s  (下位4bitを取り出す=マスク)\n", v & 0x0F, s);
    bits_to_string(v | 0x100, 16, s, sizeof s);
    out_printf(o, "v | 0x100   = %5u = 0b%s  (bit8を立てる)\n", v | 0x100, s);
    bits_to_string(v ^ 0xFF, 16, s, sizeof s);
    out_printf(o, "v ^ 0xFF    = %5u = 0b%s  (下位8bitを反転)\n\n", v ^ 0xFF, s);

    out_printf(o, "1 の個数 (popcount)  = %u\n", bits_popcount(v));
    out_printf(o, "2 の累乗か (v&(v-1))==0 → %s\n", bits_is_pow2(v) ? "はい" : "いいえ");
    out_printf(o, "偶数か (v & 1)==0      → %s\n\n", (v & 1u) == 0 ? "はい" : "いいえ");

    unsigned perm = 0;
    perm |= PERM_READ | PERM_WRITE;        /* 立てる */
    out_printf(o, "フラグ perm |= READ|WRITE → %u (READ=%d WRITE=%d EXEC=%d)\n", perm,
               !!(perm & PERM_READ), !!(perm & PERM_WRITE), !!(perm & PERM_EXEC));
    perm &= ~PERM_WRITE;                   /* 下ろす */
    perm ^= PERM_EXEC;                     /* 反転 */
    out_printf(o, "perm &= ~WRITE; perm ^= EXEC → %u (READ=%d WRITE=%d EXEC=%d)\n", perm,
               !!(perm & PERM_READ), !!(perm & PERM_WRITE), !!(perm & PERM_EXEC));
    out_printf(o, "→ Win32 API の WS_VISIBLE | WS_CHILD などもこの書き方");

    out_vis_title(o, "v の下位 16 ビット (左が bit15)。1 マス = 1 ビット");
    for (int i = 15; i >= 0; i--) {
        char lb[16];
        snprintf(lb, sizeof lb, "b%d", i);
        unsigned bit = (v >> i) & 1u;
        out_cell(o, (unsigned char)bit, bit ? CELL_DATA : CELL_PAD, lb);
    }
}

/* ------------------------------------------------------------------ */
/* 08 整数の型・変換・オーバーフロー                                   */
/* ------------------------------------------------------------------ */
bool checked_add_int(int a, int b, int *result)
{
    /* 足す前に判定する。足してから調べるのは未定義動作の後なので手遅れ */
    if ((b > 0 && a > INT_MAX - b) || (b < 0 && a < INT_MIN - b)) return false;
    *result = a + b;
    return true;
}

static void run_integer(Out *o, const char *param)
{
    long v = param_long(param, 200);

    out_printf(o, "型の大きさ (Windows x64 = LLP64 モデル)\n");
    out_printf(o, "  char %zu / short %zu / int %zu / long %zu / long long %zu / size_t %zu / void* %zu\n",
               sizeof(char), sizeof(short), sizeof(int), sizeof(long), sizeof(long long),
               sizeof(size_t), sizeof(void *));
    out_printf(o, "  ※ Linux x64 (LP64) では long が 8 バイト。移植時の落とし穴\n");
    out_printf(o, "  INT_MAX = %d, UINT_MAX = %u, LLONG_MAX = %lld\n\n", INT_MAX, UINT_MAX, LLONG_MAX);

    unsigned char uc = (unsigned char)v;
    signed char   sc = (signed char)v;
    out_printf(o, "入力 %ld を 8 ビットに入れる\n", v);
    out_printf(o, "  unsigned char → %u  (256 で割った余り。符号なしの折り返しは規格で定義済み)\n", uc);
    out_printf(o, "  signed char   → %d  (範囲外は処理系定義。MSVC は下位 8bit をそのまま使う)\n\n", sc);

    int r;
    int a = INT_MAX - 5;
    out_printf(o, "符号付き整数のオーバーフローは「未定義動作」\n");
    out_printf(o, "  checked_add(%d, %ld) → %s", a, v,
               checked_add_int(a, (int)v, &r) ? "OK " : "あふれるので計算しない\n");
    if (checked_add_int(a, (int)v, &r)) out_printf(o, "%d\n", r);
    unsigned ua = UINT_MAX;
    out_printf(o, "  UINT_MAX + 1u = %u (符号なしは 0 に戻るだけ)\n\n", ua + 1u);

    out_printf(o, "符号付きと符号なしの比較の罠\n");
    int minus = -1;
    unsigned one = 1u;
    out_printf(o, "  -1 < 1u  → %s  (-1 が unsigned に変換され %u になる)\n",
               (unsigned)minus < one ? "真" : "偽", (unsigned)minus);
    out_printf(o, "  (long long)-1 < 1u → %s\n\n", (long long)minus < (long long)one ? "真" : "偽");

    unsigned char x = 200, y = 100;
    out_printf(o, "整数昇格: unsigned char 200 + 100\n");
    out_printf(o, "  x + y = %d (計算は int に昇格して行われる)\n", x + y);
    out_printf(o, "  (unsigned char)(x + y) = %u (代入で切り詰め)\n", (unsigned char)(x + y));
    out_printf(o, "  sizeof(x + y) = %zu  ← char 同士の足し算でも int\n", sizeof(x + y));
    out_printf(o, "  7 / 2 = %d,  -7 / 2 = %d,  -7 %% 2 = %d  (C99 から 0 方向への切り捨て)",
               7 / 2, -7 / 2, -7 % 2);

    out_vis_title(o, "int 値 (入力) と、それを unsigned char / signed char に入れた結果");
    int iv = (int)v;
    out_bytes(o, &iv, sizeof iv, CELL_DATA, "int");
    out_cell(o, uc, CELL_ALT, "uchar");
    out_cell(o, (unsigned char)sc, CELL_WARN, "schar");
}

/* ------------------------------------------------------------------ */
/* 09 浮動小数点の中身 (IEEE 754)                                      */
/* ------------------------------------------------------------------ */
void float_fields(float f, unsigned *sign, unsigned *exponent, unsigned *mantissa)
{
    uint32_t u;
    memcpy(&u, &f, sizeof u);    /* 型の読み替えは memcpy が安全 (strict aliasing 対策) */
    *sign = u >> 31;
    *exponent = (u >> 23) & 0xFFu;
    *mantissa = u & 0x7FFFFFu;
}

static void run_float(Out *o, const char *param)
{
    double d = (param && *param) ? strtod(param, NULL) : 0.1;
    float f = (float)d;
    unsigned s, e, m;
    float_fields(f, &s, &e, &m);
    uint32_t u;
    memcpy(&u, &f, sizeof u);

    char bits[64];
    bits_to_string(u, 32, bits, sizeof bits);
    out_printf(o, "float f = %g;\n", d);
    out_printf(o, "  ビット列 0b%s (0x%08X)\n", bits, u);
    out_printf(o, "  符号 %u / 指数 %u (実際は 2^%d) / 仮数 0x%06X\n", s, e, (int)e - 127, m);
    out_printf(o, "  本当に入っている値 = %.20f\n", (double)f);
    out_printf(o, "  double で持つと   = %.20f\n\n", d);

    double a = 0.1, b = 0.2;
    out_printf(o, "0.1 + 0.2 == 0.3 → %s  (0.1+0.2 = %.17g)\n", a + b == 0.3 ? "真" : "偽", a + b);
    out_printf(o, "fabs((0.1+0.2) - 0.3) < 1e-9 → %s  (誤差を許して比べる)\n\n",
               fabs((a + b) - 0.3) < 1e-9 ? "真" : "偽");

    out_printf(o, "FLT_EPSILON = %g (float の 1 の次の値との差)\n", (double)FLT_EPSILON);
    out_printf(o, "DBL_EPSILON = %g\n", DBL_EPSILON);
    float big = 16777216.0f;   /* 2^24 */
    out_printf(o, "16777216.0f + 1.0f = %.1f (float の仮数 24bit を超えると 1 が消える)\n",
               (double)(big + 1.0f));
    volatile double z = 0.0;   /* 定数のままだとコンパイラが 0 除算を警告する */
    out_printf(o, "1.0/0.0 = %g,  0.0/0.0 = %g (整数の 0 除算と違い止まらない)\n", 1.0 / z, z / z);
    out_printf(o, "金額計算は float/double でなく、整数 (円・銭単位) で持つのが定石");

    out_vis_title(o, "float の 4 バイト (メモリ順=リトルエンディアン)");
    const unsigned char *pb = (const unsigned char *)&f;
    out_cell(o, pb[0], CELL_ALT, "仮数(下)");
    out_cell(o, pb[1], CELL_ALT, NULL);
    out_cell(o, pb[2], CELL_ALT, "仮数+指数");
    out_cell(o, pb[3], CELL_DATA, "符号+指数");
}

/* ------------------------------------------------------------------ */
const Lesson lesson_bits = {
    "bits", "数値表現", "07 ビット演算とフラグ",
    "C はハードウェアに近い言語で、整数の 1 ビット単位の操作を直接書けます。\n"
    "& (AND) で取り出し、| (OR) で立て、^ (XOR) で反転、~ で全反転、<< >> でずらします。\n"
    "複数の ON/OFF を 1 つの整数に詰める「フラグ」は Win32 API やデバイス制御で必須の書き方です。\n"
    "v & (v - 1) は一番下の 1 を消す有名なテクニックで、1 の個数や 2 の累乗の判定に使えます。\n"
    "入力は 10 進でも 0x で始まる 16 進でも構いません。",
    "enum { READ = 1u << 0, WRITE = 1u << 1, EXEC = 1u << 2 };\n"
    "\n"
    "perm |=  READ | WRITE;   // 立てる\n"
    "perm &= ~WRITE;          // 下ろす\n"
    "perm ^=  EXEC;           // 反転\n"
    "if (perm & READ) { ... } // 調べる\n"
    "\n"
    "unsigned popcount(uint32_t v) {\n"
    "    unsigned n = 0;\n"
    "    while (v) { v &= v - 1; n++; }\n"
    "    return n;\n"
    "}",
    "整数 (10進/0x16進)", "45", run_bits
};

const Lesson lesson_integer = {
    "integer", "数値表現", "08 整数の型・変換・未定義動作",
    "C の整数は大きさが処理系によって違い、Windows x64 では long が 4 バイト (LLP64) です。\n"
    "符号なし整数のあふれは「0 に戻る」と決まっていますが、符号付き整数のあふれは未定義動作で、\n"
    "最適化によって予想外の結果になります。足す前に範囲を確認するのが安全な書き方です。\n"
    "符号付きと符号なしを比べると、-1 が巨大な正の数に変換される罠があります。\n"
    "char や short の計算はいったん int に「昇格」してから行われます。\n"
    "入力値を 8 ビットに入れたときの変化も観察できます (例: 200, 300, -1)。",
    "bool checked_add_int(int a, int b, int *r) {\n"
    "    if ((b > 0 && a > INT_MAX - b) ||\n"
    "        (b < 0 && a < INT_MIN - b)) return false;\n"
    "    *r = a + b;\n"
    "    return true;\n"
    "}\n"
    "\n"
    "unsigned char uc = 300;   // 44\n"
    "if (-1 < 1u) { ... }      // 偽になる!\n"
    "unsigned char x = 200, y = 100;\n"
    "x + y;                    // int の 300",
    "整数", "200", run_integer
};

const Lesson lesson_float = {
    "float", "数値表現", "09 浮動小数点の中身 (IEEE 754)",
    "float は 32 ビットを「符号 1 ビット + 指数 8 ビット + 仮数 23 ビット」に分けて実数を表します。\n"
    "0.1 は 2 進数で割り切れないため、近い値で近似されます。そのため 0.1 + 0.2 == 0.3 は偽です。\n"
    "C では memcpy でビット列をそのまま整数にコピーし、中身を観察できます\n"
    "(ポインタを無理に読み替えると strict aliasing 規則に反します)。\n"
    "入力した実数が実際にどんな値で保存されているかを確かめてください (例: 0.1, 1.5, -2, 1e38)。",
    "float f = 0.1f;\n"
    "uint32_t u;\n"
    "memcpy(&u, &f, sizeof u);   // ビット列を取り出す\n"
    "\n"
    "unsigned sign     = u >> 31;\n"
    "unsigned exponent = (u >> 23) & 0xFF;   // -127 で実際の指数\n"
    "unsigned mantissa = u & 0x7FFFFF;\n"
    "\n"
    "if (fabs((0.1 + 0.2) - 0.3) < 1e-9) { ... }  // 誤差を許す",
    "実数", "0.1", run_float
};
