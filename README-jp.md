---
title: "tiny-itron"
description: "Micro ITRON 4.0 仕様ベースの i386 (x86/IA-32) 向け独自実装のベアメタル RTOS カーネル。SMP、マルチタスク、コンテキストスイッチ、割り込み、ページングを約 1,900 行で QEMU 上で動かす。"
keywords: "tiny-itron, μITRON, ITRON, RTOS, リアルタイムOS, ベアメタル, ベアメタルカーネル, カーネル, OSカーネル, i386, x86, IA-32, SMP, マルチタスク, コンテキストスイッチ, 割り込み, syscall, システムコール, QEMU, GDT, IDT, TSS, APIC, ページング, スケジューラ, セマフォ, データキュー, メッセージバッファ, 独自実装, 自作OS, 自作カーネル, OS入門, OS内部, オープンソース, チュートリアル, ドキュメント"
lang: ja
---

<img src="docs/images/top.jpg" width="800">

# tiny-itron

**English version: [README.md](README.md)**

> 📖 ドキュメントは GitHub Pages 版のほうが読みやすく表示されます: **<https://t-ishii66.github.io/tiny-itron/README-jp.html>**

[Micro ITRON 4.0 (μITRON)](https://www.ertl.jp/ITRON/SPEC/mitron4-e.html) 仕様をベースにした、i386 (x86/IA-32) 向けの独自実装のベアメタル RTOS (リアルタイム OS) カーネル。SMP (2 CPU)、マルチタスク、割り込み、コンテキストスイッチ、ページングを実装し、QEMU 上で動作する。
2000年頃、趣味で作成したカーネルを github で公開できるようにいくつかの変更を実施。
おもちゃの OS カーネルですが、QEMU 仮想環境ですぐ試していただけます。もしあなたが教科書的にカーネルの学習をしたいなら、このプロジェクトに出来ることはあまりありませんが、プログラミングを楽しみ、ブートセクタや GDT/IDT のセットアップ、タスクスケジューリングがハードウェアレベルでどう動くかを学びたい方にはお役に立てられるのではないかと考えています。
ドキュメント作成に　AI を活用してます。概ね正しく生成されてると思いましたがチェックをすり抜けて
表現が足りない箇所があるかもしれません。その場合はソースコードに対してお使いの　AI　に
解析を依頼してみてください。おそらくそちらのほうが正解です。

![](screenshot.png)

<!-- SEO intro added by setup-github-pages; review and adjust -->

「**実際の OS カーネルを最初から最後まで読んで動かしたい**」「**ブートセクタ** から **GDT/IDT/TSS のセットアップ**、**ページング**、**タスクスケジューリング** がどう繋がっているか **i386 (x86/IA-32)** で知りたい」「**SMP** や **コンテキストスイッチ** を小さくて本物の例で学びたい」── そんな人のための **独自の OS カーネル** です。扱うテーマは **Micro ITRON 4.0 (μITRON)** スタイルの **syscall (システムコール)**、**マルチタスク**、**PIC / APIC** を用いた **割り込みハンドリング**、**セマフォ**・**データキュー**・**メッセージバッファ**、**VGA テキストモード**、**QEMU** 上での **GDB デバッグ** など。

<!-- /SEO intro -->

## このプロジェクトの目的

OS の仕組みは、ほとんどの人が教科書で学ぶ。
このプロジェクトは、**実際のカーネルコードを遊びながら動かして学ぶ** ためにある。

tiny-itron は Micro ITRON 4.0 のタスク・セマフォ・データキューといった API を借りているが、
仕様を忠実に・完全に実装することは目指していない。
デモが使うサービスコールだけを、名前・引数・機能コード・エラーコードを仕様に合わせて実装し、
ほとんど起きないエラーの検出は省いている。これはおもちゃのカーネルである——そして、それこそが利点である。

小さいこと (C とアセンブリ合わせて約 1,900 行、27 ファイル) は、システム全体を頭の中に
収められることを意味する。ハードウェアを隠す抽象化レイヤは存在しない。
syscall をユーザ空間からカーネルまでたどれば、すべての命令が見える。
スケジューラに `printk` を 1 行足してリブートすれば、数秒で結果がわかる。

このプロジェクトが焦点を当てるのは、教科書が理論として説明はするが
なかなか **手を動かして触らせてくれない** 2 つのテーマである:

- **ブートプロセス** —— BIOS が 512 バイトのブートセクタをロードするところから、
  リアルモード→プロテクトモード遷移、GDT/IDT/TSS のセットアップ、
  ページング、PIC・APIC の初期化を経て、最初のユーザタスクが Ring 3 で
  動き出すまで。すべてのステップがソースコードに存在し、ドキュメント化されている。

- **ベアメタル上のマルチタスキング** —— `SAVE_ALL`/`RESTORE_ALL` マクロが
  タスクごとのカーネルスタックにレジスタを保存・復元する仕組み、
  `switch_task()` が返したフレームを ESP に入れるだけでタスクが切り替わる方法、
  2 つの CPU が 1 つのカーネルロックで協調する方法、
  キーボード割り込みが別の CPU のタスクを起こす仕組み。
  これらすべてを GDB でリアルタイムに観察できる。

目標はプロダクション品質ではない。目標は、すべての定数に理由があり、
すべてのレジスタ保存に *なぜそうするか* のコメントがあり、
ユーザ空間からハードウェアまでのあらゆる経路を `grep` と `gdb` だけで
追跡できることである。

## 動作画面

カーネルを実行すると、QEMU に VGA テキストモードの画面が表示される:

```
  TinyITRON/386 SMP (2 CPU)                             [Ctrl+C to quit]
  ============================================================================

    Timer     tick =        398

  [CPU0] Task1 |  #      16    mbf: hello world

  [CPU0] Task3 |  #      16   [LOCK]---+
                                        \
                                         +---> Shared (sem 1)    #       21

  [CPU1] Task2 -  #      66   [BUSY]---+

  [CPU1] Task4 \  > hello world_


                      .---------.             .---------.
                      |  CPU 0  |             |  CPU 1  |
                      | Task1,3 |---[ BKL ]---| Task2,4 |
                      |  Idle5  |             |  Idle6  |
                      '---------'             '---------'
                            \                     /
                             '--- Shared Memory ---'

  Copyright (c) 2000-2026 t-ishii66. All rights reserved.
```

- **Task 1** と **Task 3** が CPU 0 上で `wup_tsk`/`slp_tsk` により交互に実行
- **Task 3** (CPU 0) と **Task 2** (CPU 1) がバイナリセマフォで共有カウンタを
  競合アクセス —— LOCK/BUSY の状態がリアルタイムに表示される
- **Task 4** は CPU 1 で最高優先度でキーボード入力をエコーし、
  Enter でメッセージバッファ (MBF) 経由で Task 1 に行文字列を送信
- **Timer tick** は CPU 0 上の PIT (IRQ0) で駆動

画面の読み方は [docs/jp/demo.md](docs/jp/demo.md) を参照。

## v0.1.0: 同じ動作を 1/5 のコードで

v0.1.0 は、v0.0.1 とまったく同じ画面・同じ動作のまま、コードを書き直した版である。
画面は、v0.0.1 と並べて 80 × 25 のセルを 1 つずつ比べ、文字も色も一致することを確かめてある
(時間で変わる数字を除く)。

| | v0.0.1 | v0.1.0 |
|---|---:|---:|
| ソースファイル (.c / .h / .s) | 110 | 27 |
| コード行数 (コメント・空行を除く) | 9,630 | 1,874 |
| ドキュメント (docs/jp + README-jp、行数) | 16 本、10,547 (+ refs/ 62 本、20,687) | 7 本、2,157 |

コード行数は `tools/loc.py` で数えた値である (`tools/loc.py v0.0.1` で旧版も数えられる)。

短くするために使ったのは、技巧ではなく「削る」ことである。

- デモが使わない ITRON の機能 (イベントフラグ、メールボックス、ミューテックス、メモリプールなど) を実装しない。
  どれも、残したセマフォ・データキュー・メッセージバッファと同じ「待ち行列と起床」の変形である
- ほとんど起きないエラーの検出 (ID の範囲、オブジェクトの有無など) をしない
- レディキューも待ち行列も、連結リストを使わずに 16 個のタスクの表を走査する
- 割り込みの入れ子を数えない (すべてのゲートを割り込みゲートにしたので、入れ子は起こらない)
- GDT の生成や ELF の変換を C のツールで行わず、`start.s` への直書きと `objcopy` で済ませる
- 使わないデバイス (フロッピーディスクコントローラ) を入れない

v0.0.1 のコードはタグ `v0.0.1` で読める。

## 環境構築

Ubuntu 24.04 LTS (amd64) で動作確認している。

```bash
# ビルドツール (GCC, Make) + 32 ビットサポート
sudo apt install build-essential gcc-multilib

# エミュレータ
sudo apt install qemu-system-x86

# デバッガ (任意)
sudo apt install gdb
```

macOS などでは、上のパッケージを入れた Ubuntu 24.04 (amd64) の Docker コンテナの中でビルドできる。
詳しくは [docs/jp/boot.md](docs/jp/boot.md#2-ビルド) を参照。

## ビルドと実行

```bash
# ビルド
make

# QEMU で実行 (2 CPU)
./run.sh          # curses モード (ターミナル上に VGA テキスト表示、Ctrl+C で終了)
./run.sh -g       # GTK ウィンドウモード (Ctrl+Alt+G でグラブ解除)
./run.sh -d       # 割り込みログを qemu.log に記録
./run.sh -G       # GDB モード (ポート 1234 で接続待ち)

# クリーンビルド
make clean && make
```

## GDB デバッグ

```bash
# ターミナル 1
./run.sh -G

# ターミナル 2
gdb i386/_kernel
(gdb) set architecture i386
(gdb) target remote :1234
(gdb) hbreak first_task       # 読み込み前なので break ではなく hbreak
(gdb) continue
(gdb) info threads            # 両方の CPU が見える
(gdb) print tsk[1]            # Task 1 の TCB
(gdb) print shared_count      # セマフォで保護された共有カウンタ
```

詳しくは [docs/jp/debug.md](docs/jp/debug.md) を参照。

## アーキテクチャ

### 起動の流れ

```
BIOS
  ↓  セクタ 0 を 0x7C00 に読み込む
ブートセクタ (boot.s)
  ↓  カーネルを 0x3000 に読み込む
start.s
  ↓  A20、GDT、プロテクトモード
main() (CPU 0)
  ↓  ページング、IDT、TSS、PIC、PIT、Local APIC、Task 1 の生成
  ↓  INIT / STARTUP で CPU 1 を起こす ──▶ CPU 1: start.s → ap_main()
  ↓                                              ページング、IDT、TSS、Task 2 の生成
最初のタスクへ (RESTORE_ALL + iret で Ring 3 へ)
```

### 特権モデル

| Ring | CS | DS / SS | 役割 |
|------|------|------|------|
| 0 | 0x08 | 0x10 | カーネル |
| 3 | 0x1B | 0x23 | ユーザタスク |

ユーザタスクは、ページングで開けたユーザページ (自分のコードとスタック) にしか触れない。
カーネルのデータに触れると #PF になる。

### syscall とコンテキストスイッチ

```
ユーザタスク (Ring 3)                カーネル (Ring 0)
slp_tsk()
  → call_kernel(TFN_SLP_TSK)
    → int $0x99  ──[ゲート]──▶  intr_syscall
                                  SAVE_ALL          レジスタをタスクのカーネルスタックへ
                                  kernel_lock()
                                  c_intr_syscall()  → syscall_dispatch() → sys_slp_tsk()
                                intr_return
                                  switch_task()     → 必要なら schedule() で別のタスクを選び、
                                                      そのタスクのフレームを返す
                                  ESP = 返ったフレーム
                                  kernel_unlock()
                                  RESTORE_ALL
                                  iret  ──────────▶  (別のタスクが) Ring 3 で再開
```

詳しくは [docs/jp/interrupt.md](docs/jp/interrupt.md#11-コンテキストスイッチ) を参照。

### SMP

- **2 CPU**: BSP (CPU 0) + AP (CPU 1)、Local APIC ID で識別
- **外部 IRQ**: PIC (i8259) 経由で CPU 0 のみ。I/O APIC は使わない
- **APIC タイマー**: 両 CPU で約 8.4 ms ごと。もう一方の CPU が起こしたタスクに気づくため
- **カーネルロック**: `xchgl` のスピンロック 1 つ。カーネルに入った直後に取り、出る直前に放す
- **CPU アフィニティ**: タスクは、それを生成した CPU で動く

詳しくは [docs/jp/smp.md](docs/jp/smp.md) を参照。

## ソース構成

```
i386/             アーキテクチャ依存コード
  boot/boot.s       ブートセクタ
  start.s           リアルモード → プロテクトモード、GDT、両 CPU の入口
  kernel.ld         リンカスクリプト (カーネルとユーザのセクションを分ける)
  main.c            main() (CPU 0)、ap_main() (CPU 1)
  intr.s            SAVE_ALL / RESTORE_ALL、割り込み・syscall の入口、共通の出口
  interrupt.c       IDT、TSS、PIC、PIT、C の割り込みハンドラ
  proc.c            タスクのスタックと最初のフレーム、switch_task()
  smp.c             Local APIC、CPU 1 の起動、APIC タイマー、カーネルロック
  page.c            ページング (恒等マッピング、ユーザページの保護)
  keyboard.c        キーボード (スキャンコード → 文字 → データキュー)
  video.c           VGA テキスト画面
  x86.h             セレクタ、inb / outb

kernel/           ITRON カーネル
  kernel.h          TCB (T_TSK) と内部関数
  sched.c           タスクの状態、スケジューラ、待ち行列、タイムアウト
  sys_tsk.c         cre_tsk, act_tsk, slp_tsk, wup_tsk, dly_tsk
  sys_sem.c         cre_sem, sig_sem, wai_sem, pol_sem
  sys_dtq.c         cre_dtq, ipsnd_dtq, rcv_dtq
  sys_mbf.c         cre_mbf, psnd_mbf, trcv_mbf
  syscall.c         機能コード → サービス、拡張サービス
  user.c            デモのタスク (Ring 3 で動く)

lib/lib.c         ユーザ側のサービスコール (int $0x99 を呼ぶ)
include/itron.h   ITRON の型、定数、パケット、機能コード
include/exd.h     拡張サービス (画面出力など)
tools/loc.py      行数の集計
```

## ドキュメント

日本語が原本 (`docs/jp/`)、英語は翻訳 (`docs/en/`)。

| ドキュメント | 内容 |
|---|---|
| [boot.md](docs/jp/boot.md) | ビルド、ブートセクタ、プロテクトモードへの移行、メモリマップ、ページング |
| [interrupt.md](docs/jp/interrupt.md) | IDT、PIC、PIT、例外、TSS、システムコール、コンテキストスイッチ、キーボード |
| [kernel.md](docs/jp/kernel.md) | タスクの状態、TCB、スケジューラ、タイムアウト、セマフォ・データキュー・メッセージバッファ |
| [smp.md](docs/jp/smp.md) | CPU 1 の起動、Local APIC、APIC タイマー、カーネルロック |
| [demo.md](docs/jp/demo.md) | デモの画面、タスク構成、VGA 出力と拡張サービス |
| [debug.md](docs/jp/debug.md) | GDB と QEMU モニタでの調べ方 |

初めて読むなら、boot.md → interrupt.md → kernel.md → smp.md の順がよい。

## ITRON サービスコール対応状況

| カテゴリ | 実装済み |
|---|---|
| タスク管理 | cre_tsk, act_tsk |
| タスク付属同期 | slp_tsk, wup_tsk |
| 時間管理 | dly_tsk |
| セマフォ | cre_sem, sig_sem, wai_sem, pol_sem |
| データキュー | cre_dtq, ipsnd_dtq (割り込みハンドラから), rcv_dtq |
| メッセージバッファ | cre_mbf, psnd_mbf, trcv_mbf |
| 拡張 (独自) | print_at, print_dec_at, clear_screen, fill_at, set_cursor, set_key_dtq |

`wai_sem` 以外はすべてデモが使っており、実行して動作を確かめてある。
`wai_sem` はデモを一時的に書き換えて確かめた。
仕様との違いと未実装の一覧は [docs/jp/kernel.md](docs/jp/kernel.md#8-μitron-40-仕様との違い) を参照。

## 経緯

2000 年に [t-ishii66](https://github.com/t-ishii66) が "SMP MicroITRON ver 4.0.0" として
作成。IBM PC/AT 互換機の i386 CPU 向けに Micro ITRON 4.0 仕様を個人で実装した
趣味プロジェクトだった。

2026 年に公開プロジェクトとして再始動:
詳細なドキュメントを追加し、割り込みハンドリングと SMP コンテキストスイッチの
致命的なバグを修正し、カーネルの動作をリアルタイムで観察できる
マルチタスクデモを構築した (v0.0.1)。

2027 年、同じデモを読みやすい短いコードで書き直した (v0.1.0)。

## ライセンス

フリーソフトウェア。著作権表示はソースファイルを参照。

## クレジット

- 2000年版プログラミング: t-ishii66
- 2026年版割り込み構造、SMP修正: Claude Opus 4.6, t-ishii66
- ドキュメント: Claude Opus 4.6
- コードレビュー: t-ishii66
- ドキュメントレビュー: t-ishii66
- デバッグ拡張: Claude Opus 4.6
- 2027年版 (v0.1.0) 書き直しとドキュメント: Claude Opus 5.5, t-ishii66

Copyright(C) 2000-2026 t-ishii66. All rights reserved.

## 参考文献

- [Micro ITRON 4.0 仕様書](https://www.ertl.jp/ITRON/SPEC/mitron4-e.html) (英語)
- [ITRON プロジェクト](https://www.ertl.jp/ITRON/) —— 東京大学 坂村健教授による設計
- [Intel i386 Programmer's Reference Manual](https://css.csail.mit.edu/6.858/2014/readings/i386.pdf)
- [OSDev Wiki](https://wiki.osdev.org/) —— ベアメタル x86 プログラミングの定番リファレンス

## キーワード

`RTOS` `リアルタイムOS` `ITRON` `Micro ITRON` `μITRON` `i386` `x86` `IA-32`
`ベアメタル` `OSカーネル` `SMP` `マルチプロセッサ` `コンテキストスイッチ` `マルチタスク`
`ブートセクタ` `GDT` `IDT` `TSS` `PIC` `APIC` `ページング` `割り込みハンドリング` `タスクスケジューリング`
`QEMU` `教育` `学習` `チュートリアル`
