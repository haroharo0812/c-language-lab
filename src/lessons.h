/*
 * lessons.h — レッスン定義と、テストからも呼ぶ部品関数
 */
#ifndef CLAB_LESSONS_H
#define CLAB_LESSONS_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "out.h"

typedef void (*LessonRun)(Out *o, const char *param);

typedef struct {
    const char *id;           /* テスト・コマンドライン用の識別子 */
    const char *category;     /* 一覧に出す分類 */
    const char *title;
    const char *explain;      /* 解説 (UTF-8) */
    const char *code;         /* 実際に動いている核心部分のコード */
    const char *param_label;  /* 入力欄の見出し (NULL なら入力なし) */
    const char *param_default;
    LessonRun run;
} Lesson;

const Lesson *lesson_at(int index);
extern const int g_lesson_count;

int lesson_find(const char *id);

/* フォーム自身のメッセージ集計 (レッスン20 で使う。app.c が値を入れる) */
typedef struct {
    unsigned long total;
    unsigned long paint;
    unsigned long mouse_move;
    unsigned long command;
    unsigned long size;
    unsigned long timer;
    unsigned long key;
    unsigned long other;
    int has_window;
} AppStats;
extern AppStats g_app_stats;

/* ---- 共通の入力解析 ---- */
long  param_long(const char *s, long def);
int   param_ints(const char *s, int *dst, int max);

/* ---- テストでも検証する部品 ---- */
/* bits */
unsigned bits_popcount(uint32_t v);
bool     bits_is_pow2(uint32_t v);
void     bits_to_string(uint32_t v, int width, char *dst, size_t dstsz);
/* integer */
bool     checked_add_int(int a, int b, int *result);
bool     is_little_endian(void);
uint32_t bswap32_manual(uint32_t v);
/* float */
void     float_fields(float f, unsigned *sign, unsigned *exponent, unsigned *mantissa);
/* arena */
typedef struct {
    unsigned char *base;
    size_t size;
    size_t used;
} Arena;
void   arena_init(Arena *a, void *buf, size_t size);
void  *arena_alloc(Arena *a, size_t n, size_t align);
void   arena_reset(Arena *a);
/* dynamic array */
typedef struct {
    int   *data;
    size_t len;
    size_t cap;
} IntVec;
bool   intvec_push(IntVec *v, int x);
void   intvec_free(IntVec *v);
/* varargs */
int    sum_ints(int count, ...);
/* setjmp */
bool   safe_divide(int a, int b, int *result, char *err, size_t errsz);
/* string */
size_t safe_copy(char *dst, size_t dstsz, const char *src); /* 戻り値=本来必要だった長さ */
/* threads */
long   threads_atomic_count(int nthreads, int per_thread);
long   threads_mutex_count(int nthreads, int per_thread);

#endif
