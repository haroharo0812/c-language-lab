/*
 * out.h — レッスンの実行結果を受け取る「出力バッファ」
 *
 * レッスンは printf の代わりに out_printf で文字列を書き、
 * out_cell でメモリの 1 バイトずつを「メモリマップ」に並べる。
 * フォーム側 (app.c) はこの内容をテキストボックスと図に描く。
 */
#ifndef CLAB_OUT_H
#define CLAB_OUT_H

#include <stddef.h>
#include <stdarg.h>

/* メモリマップ 1 マスの種類 (色分けに使う) */
typedef enum {
    CELL_DATA = 0,   /* 値が入っているバイト         */
    CELL_PAD,        /* パディング・未使用           */
    CELL_NUL,        /* 文字列終端 '\0'              */
    CELL_PTR,        /* ポインタ (アドレス) のバイト */
    CELL_ALT,        /* 別の要素 (交互に色を変える)  */
    CELL_WARN,       /* 壊された・注意するバイト     */
    CELL_KIND_COUNT
} CellKind;

#define OUT_MAX_CELLS 256
#define OUT_LABEL_LEN 16

typedef struct {
    unsigned char value;
    CellKind kind;
    char label[OUT_LABEL_LEN]; /* マスの下に出す短い名前 (UTF-8) */
} MemCell;

typedef struct {
    char  *buf;    /* UTF-8 のテキスト出力 (常に '\0' 終端) */
    size_t len;
    size_t cap;
    MemCell cells[OUT_MAX_CELLS];
    int     ncells;
    char    vis_title[160];
} Out;

void out_init(Out *o);
void out_free(Out *o);
void out_reset(Out *o);

/* printf と同じ書式で追記する (可変長引数) */
void out_printf(Out *o, const char *fmt, ...);
void out_vprintf(Out *o, const char *fmt, va_list ap);

/* メモリマップ */
void out_vis_title(Out *o, const char *title);
void out_cell(Out *o, unsigned char value, CellKind kind, const char *label);
/* 任意のメモリ領域をまとめて並べる (label は先頭マスだけに付く) */
void out_bytes(Out *o, const void *p, size_t n, CellKind kind, const char *label);

#endif
