/*
 * bmp.h — 画面を BMP ファイルに保存する (ファイル形式を手で組み立てる)
 */
#ifndef CLAB_BMP_H
#define CLAB_BMP_H

#include <wchar.h>
#include <stdbool.h>

/* bgra: 上の行から順に並んだ 32bit ピクセル (B,G,R,A) */
bool bmp_write_24(const wchar_t *path, int width, int height, const unsigned char *bgra);

#endif
