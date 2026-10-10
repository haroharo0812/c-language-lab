# Visual Studio の「フォルダーを開く」や cmake コマンドでもビルドできるようにする
cmake_minimum_required(VERSION 3.21)
project(CLangLab LANGUAGES C RC)

if(NOT MSVC)
  message(FATAL_ERROR "このプロジェクトは MSVC (Visual Studio) 用です")
endif()

set(LESSON_SOURCES src/out.c src/registry.c src/lessons_mem.c src/lessons_bits.c src/lessons_func.c)
set(COMMON_OPTIONS /std:clatest /experimental:c11atomics /utf-8 /W4 /permissive-)
set(COMMON_DEFS UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)

add_executable(CLangLab WIN32 src/app.c src/bmp.c ${LESSON_SOURCES} src/app.rc)
target_compile_options(CLangLab PRIVATE ${COMMON_OPTIONS})
target_compile_definitions(CLangLab PRIVATE ${COMMON_DEFS})
target_link_libraries(CLangLab PRIVATE user32 gdi32 comctl32 comdlg32 shell32)
# マニフェストは app.rc に入れているので、リンカーの自動生成は止める
target_link_options(CLangLab PRIVATE /MANIFEST:NO)

add_executable(CLangLabTests tests/test_main.c ${LESSON_SOURCES})
target_compile_options(CLangLabTests PRIVATE ${COMMON_OPTIONS})
target_compile_definitions(CLangLabTests PRIVATE ${COMMON_DEFS})

enable_testing()
add_test(NAME lessons COMMAND CLangLabTests)
