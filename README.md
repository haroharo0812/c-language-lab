# C言語ラボ (c-language-lab)

C 言語ならではの仕組み (ポインタ・メモリ配置・手動のメモリ管理・未定義動作・プリプロセッサなど) を、
**このPCで実際に動かしてフォーム画面で確かめる**学習用アプリです。
C 言語と Win32 API だけで作っており、外部ライブラリは使っていません。

![構造体のパディングのレッスン](docs/screenshots/05_struct.png)

## 使い方

```
build.bat          ビルドしてテストを実行 (MSVC を自動で探す)
bin\CLangLab.exe   フォームアプリを起動
```

- 左の一覧でレッスンを選ぶと、解説・C のコード・実行結果・メモリマップ (1 マス = 1 バイト) が表示されます
- 入力欄を変えて **[▶ 実行 (F5)]** か Enter で再実行
- `build.bat debug` で AddressSanitizer 付きのデバッグ版
- Visual Studio の「フォルダーを開く」でも開けます (`CMakeLists.txt`)

詳しい内容・調査結果・このPCの MSVC の C23 対応状況は [docs/C言語学習ガイド.html](docs/C言語学習ガイド.html) を参照してください。

## レッスン (20 本)

| # | 分類 | レッスン |
|---|---|---|
| 01–02 | ポインタ | ポインタの基本 / 配列とポインタ演算 |
| 03–04 | 文字列 | char 配列 + '\0' / バッファオーバーフローと安全なコピー |
| 05–06 | 構造体 | パディングとアラインメント / 共用体とエンディアン |
| 07–09 | 数値表現 | ビット演算とフラグ / 整数の型・未定義動作 / 浮動小数点 (IEEE 754) |
| 10–12 | メモリ管理 | malloc・realloc・free / 自作アロケータとリーク検出 / 記憶域とメモリ領域 |
| 13–16 | 関数・前処理 | 関数ポインタ / 可変長引数 / プリプロセッサ / setjmp・longjmp |
| 17–18 | C11/C23 | _Generic・typeof など / スレッドとアトミック |
| 19–20 | 入出力 | ファイル入出力とバイナリ / このフォーム自身 (Win32 メッセージループ) |

## 動作環境と確認結果

- Windows 11 x64、Visual Studio 2022 以降の MSVC (作成時は VS Community 2026 / MSVC 14.51 / `/std:clatest`)
- 単体テスト 257 件成功 (通常ビルド・AddressSanitizer ビルドとも)、`/W4` で警告 0
- フォーム操作テスト `pwsh -File tests\ui_smoke.ps1` 13 項目成功

## 構成

```
src/app.c            フォーム (WinMain・WndProc・メモリマップ描画)
src/lessons_mem.c    ポインタ・配列・文字列・構造体・動的メモリ・記憶域
src/lessons_bits.c   ビット演算・整数・浮動小数点
src/lessons_func.c   関数ポインタ・可変長引数・プリプロセッサ・setjmp・C11/C23・スレッド・ファイル・Win32
src/out.c            実行結果バッファ
src/bmp.c            画面の BMP 保存
tests/               単体テスト (C) と UI 操作テスト (PowerShell)
docs/                学習ガイド HTML と全レッスンの画面
```
