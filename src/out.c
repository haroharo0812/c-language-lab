#include "out.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void out_init(Out *o)
{
    memset(o, 0, sizeof *o);
    o->cap = 4096;
    o->buf = malloc(o->cap);
    if (o->buf) o->buf[0] = '\0';
    else o->cap = 0;
}

void out_free(Out *o)
{
    free(o->buf);
    o->buf = NULL;
    o->len = o->cap = 0;
}

void out_reset(Out *o)
{
    o->len = 0;
    if (o->buf) o->buf[0] = '\0';
    o->ncells = 0;
    o->vis_title[0] = '\0';
}

/* 必要な長さを先に測ってから realloc で広げる — C の定番パターン */
void out_vprintf(Out *o, const char *fmt, va_list ap)
{
    va_list ap2;
    va_copy(ap2, ap);
    int need = vsnprintf(NULL, 0, fmt, ap2);
    va_end(ap2);
    if (need < 0) return;

    size_t want = o->len + (size_t)need + 1;
    if (want > o->cap) {
        size_t ncap = o->cap ? o->cap : 256;
        while (ncap < want) ncap *= 2;
        char *nb = realloc(o->buf, ncap);
        if (!nb) return;           /* 失敗しても元の buf は生きている */
        o->buf = nb;
        o->cap = ncap;
    }
    vsnprintf(o->buf + o->len, o->cap - o->len, fmt, ap);
    o->len += (size_t)need;
}

void out_printf(Out *o, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    out_vprintf(o, fmt, ap);
    va_end(ap);
}

void out_vis_title(Out *o, const char *title)
{
    snprintf(o->vis_title, sizeof o->vis_title, "%s", title);
}

void out_cell(Out *o, unsigned char value, CellKind kind, const char *label)
{
    if (o->ncells >= OUT_MAX_CELLS) return;
    MemCell *c = &o->cells[o->ncells++];
    c->value = value;
    c->kind = kind;
    snprintf(c->label, sizeof c->label, "%s", label ? label : "");
}

void out_bytes(Out *o, const void *p, size_t n, CellKind kind, const char *label)
{
    const unsigned char *b = p;
    for (size_t i = 0; i < n; i++)
        out_cell(o, b[i], kind, i == 0 ? label : NULL);
}
