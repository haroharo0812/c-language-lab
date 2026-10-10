/*
 * bmp.c — BMP (24bit) の書き出し
 *
 * 構造体をそのまま fwrite するとパディングやエンディアンに左右されるので、
 * ヘッダーの各フィールドをリトルエンディアンのバイト列に 1 つずつ詰めて書く。
 */
#include "bmp.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

static void put16(unsigned char *p, uint16_t v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
static void put32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)v;         p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}

bool bmp_write_24(const wchar_t *path, int width, int height, const unsigned char *bgra)
{
    if (width <= 0 || height <= 0 || !bgra) return false;

    const uint32_t row = ((uint32_t)width * 3u + 3u) & ~3u;   /* 各行は 4 バイト境界 */
    const uint32_t img = row * (uint32_t)height;
    unsigned char hdr[54] = {0};

    hdr[0] = 'B'; hdr[1] = 'M';                 /* BITMAPFILEHEADER (14 バイト) */
    put32(hdr + 2, 54u + img);                  /* ファイルサイズ */
    put32(hdr + 10, 54u);                       /* 画素データの開始位置 */
    put32(hdr + 14, 40u);                       /* BITMAPINFOHEADER (40 バイト) */
    put32(hdr + 18, (uint32_t)width);
    put32(hdr + 22, (uint32_t)height);          /* 正 = 下の行から格納 */
    put16(hdr + 26, 1);                         /* プレーン数 */
    put16(hdr + 28, 24);                        /* 1 画素 24 ビット */
    put32(hdr + 34, img);
    put32(hdr + 38, 3780u);                     /* 96 dpi ≒ 3780 画素/m */
    put32(hdr + 42, 3780u);

    FILE *fp = _wfopen(path, L"wb");
    if (!fp) return false;
    unsigned char *line = calloc(1, row);
    bool ok = line && fwrite(hdr, 1, sizeof hdr, fp) == sizeof hdr;
    for (int y = height - 1; ok && y >= 0; y--) {
        const unsigned char *src = bgra + (size_t)y * (size_t)width * 4u;
        for (int x = 0; x < width; x++) {
            line[x * 3 + 0] = src[x * 4 + 0];
            line[x * 3 + 1] = src[x * 4 + 1];
            line[x * 3 + 2] = src[x * 4 + 2];
        }
        ok = fwrite(line, 1, row, fp) == row;
    }
    free(line);
    if (fclose(fp) != 0) ok = false;
    return ok;
}
