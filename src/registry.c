/*
 * registry.c — レッスンの一覧 (表示順)
 */
#include "lessons.h"

#include <string.h>

extern const Lesson lesson_ptr_basic, lesson_array_ptr, lesson_string, lesson_buffer,
    lesson_struct, lesson_endian, lesson_bits, lesson_integer, lesson_float,
    lesson_dynamic, lesson_arena, lesson_storage, lesson_funcptr, lesson_varargs,
    lesson_preproc, lesson_setjmp, lesson_modern, lesson_threads, lesson_fileio,
    lesson_win32;

/* 各レッスンは別ファイルで定義した const 構造体。ここではその住所を並べるだけ */
static const Lesson *const g_lessons_src[] = {
    &lesson_ptr_basic, &lesson_array_ptr, &lesson_string, &lesson_buffer,
    &lesson_struct, &lesson_endian, &lesson_bits, &lesson_integer, &lesson_float,
    &lesson_dynamic, &lesson_arena, &lesson_storage, &lesson_funcptr, &lesson_varargs,
    &lesson_preproc, &lesson_setjmp, &lesson_modern, &lesson_threads, &lesson_fileio,
    &lesson_win32,
};
const int g_lesson_count = (int)(sizeof g_lessons_src / sizeof g_lessons_src[0]);

const Lesson *lesson_at(int i)
{
    return (i >= 0 && i < g_lesson_count) ? g_lessons_src[i] : NULL;
}

int lesson_find(const char *id)
{
    for (int i = 0; i < g_lesson_count; i++)
        if (strcmp(g_lessons_src[i]->id, id) == 0) return i;
    return -1;
}
