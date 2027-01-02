---
title: "tiny-itron"
description: "Micro ITRON 4.0 仕様の一部を実装した、i386 (x86/IA-32) 向けのおもちゃのベアメタル RTOS カーネル。SMP、マルチタスク、コンテキストスイッチ、割り込み、ページングを約 1,500 行で QEMU 上で動かす。"
keywords: "tiny-itron, μITRON, ITRON, RTOS, リアルタイムOS, ベアメタル, ベアメタルカーネル, カーネル, OSカーネル, i386, x86, IA-32, SMP, マルチタスク, コンテキストスイッチ, 割り込み, syscall, システムコール, QEMU, GDT, IDT, TSS, APIC, ページング, スケジューラ, セマフォ, データキュー, 独自実装, 自作OS, 自作カーネル, OS入門, OS内部, オープンソース, チュートリアル, ドキュメント"
lang: ja
---

<img src="docs/images/top.jpg" width="800">

# tiny-itron — 約 1,500 行の 2 CPU マルチタスクカーネル

**English version: [README.md](README.md)**

> 📖 ドキュメントは GitHub Pages 版のほうが読みやすく表示されます: **<https://t-ishii66.github.io/tiny-itron/README-jp.html>**

[Micro ITRON 4.0 (μITRON)](https://www.ertl.jp/ITRON/SPEC/mitron4-e.html) 仕様の一部を実装した、i386 (x86/IA-32) 向けのおもちゃのベアメタル RTOS (リアルタイム OS) カーネル。SMP (2 CPU)、マルチタスク、割り込み、コンテキストスイッチ、ページングを実装し、QEMU 上で動作する。

2000年頃、趣味で作成したカーネルを github で公開できるようにいくつかの変更を実施。
おもちゃの OS カーネルですが、QEMU 仮想環境ですぐ試していただけます。もしあなたが教科書的にカーネルの学習をしたいなら、このプロジェクトに出来ることはあまりありませんが、プログラミングを楽しみ、ブートセクタや GDT/IDT のセットアップ、タスクスケジューリングがハードウェアレベルでどう動くかを学びたい方にはお役に立てられるのではないかと考えています。

### 約 1,500 行で、ブートから 2 CPU のマルチタスクまで

ブートセクタ、割り込み、ページング、スケジューラ、SMP、サービスコールのすべてを、
C とアセンブリ合わせて **約 1,500 行** (26 ファイル、コメント・空行を除く) で書いている。全体を読み通せる大きさである。

![](screenshot.png)

<!-- SEO intro added by setup-github-pages; review and adjust -->

「**実際の OS カーネルを最初から最後まで読んで動かしたい**」「**ブートセクタ** から **GDT/IDT/TSS のセットアップ**、**ページング**、**タスクスケジューリング** がどう繋がっているか **i386 (x86/IA-32)** で知りたい」「**SMP** や **コンテキストスイッチ** を小さくて本物の例で学びたい」── そんな人のための **独自の OS カーネル** です。扱うテーマは **Micro ITRON 4.0 (μITRON)** スタイルの **syscall (システムコール)**、**マルチタスク**、**PIC / APIC** を用いた **割り込みハンドリング**、**セマフォ**・**データキュー**、**VGA テキストモード**、**QEMU** 上での **GDB デバッグ** など。

<!-- /SEO intro -->

## このプロジェクトの目的

Micro ITRON 4.0 仕様の一部を実装し、2 CPU で動くマルチタスクカーネルを作った。
目的は、その **動きを理解すること** である。

- **小さい**: C とアセンブリ合わせて約 1,500 行 (26 ファイル)。全体を読み通せる
- **動かせる**: QEMU ですぐ起動でき、画面で 2 CPU のタスクの動きが見える
- **観察できる**: GDB で 2 つの CPU、タスクの状態、レジスタを止めて調べられる ([14-debug.md](docs/jp/14-debug.md))
- **読める**: ブートから割り込み、タスク切り替え、SMP までドキュメントと図で説明している
  ([ドキュメント](#ドキュメント))

仕様を完全に実装することは目指していない。デモが使うサービスコールだけを仕様に合わせて実装し、
ほとんど起きないエラーの検出は省いている。

## 動作画面

カーネルを実行すると、QEMU に VGA テキストモードの画面が表示される:

```
  TinyITRON/386 SMP (2 CPU)                             [Ctrl+C to quit]

    Timer tick =       318

  sem 1   bucket ■ ■ ■

  CPU 1  Task 4  > hello w_                                   sem 1: wait
                   ↓ dtq 2
  CPU 1  Task 2    hello
                   ↓ dtq 3    CPU 1 → CPU 0
  CPU 0  Task 3    hell
                   ↓ dtq 4
  CPU 0  Task 1    hel

  Copyright (c) 2000-2027 t-ishii66. All rights reserved.
```

デモは、打った文字を 4 つのタスクが順に手渡していく **バケツリレー** である。

- **Task 4** (CPU 1、最高優先度) が、CPU 0 のキーボード割り込みからデータキューで届いた文字を表示し、リレーに送り出す
- **Task 2** (CPU 1) → **Task 3** (CPU 0) → **Task 1** (CPU 0) が、データキュー (`rcv_dtq` / `psnd_dtq`) で
  1 文字ずつ受け取り、0.2 秒持ってから表示して次へ渡す。文字は途中で CPU 1 から CPU 0 に移る
- バケツは 3 個で、計数セマフォ (`wai_sem` / `sig_sem`) で数える。速く打つとバケツが足りなくなり、
  Task 4 は `sem 1: wait` で眠る。CPU 0 の Task 1 がバケツを返すと、CPU 1 の Task 4 が起きる
- **Timer tick** は CPU 0 上の PIT (IRQ0) で駆動

画面の読み方は [docs/jp/02-demo.md](docs/jp/02-demo.md) を参照。

## v0.1.0: 2 CPU のマルチタスクに絞って書き直す

v0.1.0 は v0.0.1 を書き直し、教材として「2 つの CPU でのマルチタスク」を見せることに関係の薄いものを削った版である。

| | v0.0.1 | v0.1.0 |
|---|---:|---:|
| ソースファイル (.c / .h / .s) | 110 | 26 |
| コード行数 (コメント・空行を除く) | 9,630 | 1,505 |
| ドキュメント (docs/jp + README-jp、行数) | 16 本、10,547 (+ refs/ 62 本、20,687) | 20 本、7,230 (+ 図 27 枚) |

コード行数は `tools/loc.py` で数えた値である (`tools/loc.py v0.0.1` のように旧版も数えられる)。

短くするために使ったのは、技巧ではなく「削る」ことである。削ったのは次のものである。

- デモが使わない ITRON の機能 (イベントフラグ、メールボックス、メッセージバッファ、ミューテックス、メモリプールなど) を実装しない。
  どれも、残したセマフォ・データキューと同じ「待ち行列と起床」の変形である
- `act_tsk` (と休止状態)、`pol_sem`、タイムアウト付きの待ち
- 待ちを解くときに戻り値を書き換える仕組み。待ちはどれも正常に終わる
- ほとんど起きないエラーの検出 (ID の範囲、オブジェクトの有無など) をしない
- レディキューも待ち行列も、連結リストを使わずに 16 個のタスクの表を走査する
- 割り込みの入れ子を数えない (すべてのゲートを割り込みゲートにしたので、入れ子は起こらない)
- GDT の生成や ELF の変換を C のツールで行わず、`start.s` への直書きと `objcopy` で済ませる
- 使わないデバイス (フロッピーディスクコントローラ) を入れない
- 画面の飾りのための拡張サービスと `printk` の書式 (`%x` だけを残す)、キーボードの Shift (小文字だけ)

デモも作り直した。v0.0.1 の画面はやめ、打った文字をタスクからタスクへデータキューで手渡す
バケツリレーにした。文字が 2 つの CPU のタスクを順に流れていく様子と、セマフォ (バケツの数) で
待ったタスクが別の CPU から起こされる様子が、画面で見える。

v0.0.1 のコードは、タグ `v0.0.1` で読める。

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
詳しくは [docs/jp/03-boot.md](docs/jp/03-boot.md#2-ビルド) を参照。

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
(gdb) print task_count        # タスクごとの、扱った文字の数
```

詳しくは [docs/jp/14-debug.md](docs/jp/14-debug.md) を参照。

## アーキテクチャ

### 起動の流れ

![起動の流れ](docs/images/jp/readme-boot.svg)

### 特権モデル

| Ring | CS | DS / SS | 役割 |
|------|------|------|------|
| 0 | 0x08 | 0x10 | カーネル |
| 3 | 0x1B | 0x23 | ユーザタスク |

ユーザタスクは、ページングで開けたユーザページ (自分のコードとスタック) にしか触れない。
カーネルのデータに触れると #PF になる。

### syscall とコンテキストスイッチ

![システムコールとコンテキストスイッチ](docs/images/jp/readme-syscall.svg)

詳しくは [docs/jp/05-interrupt.md](docs/jp/05-interrupt.md#11-コンテキストスイッチ) を参照。

### SMP

- **2 CPU**: BSP (CPU 0) + AP (CPU 1)、Local APIC ID で識別
- **外部 IRQ**: PIC (i8259) 経由で CPU 0 のみ。I/O APIC は使わない
- **APIC タイマー**: 両 CPU で約 8.4 ms ごと。もう一方の CPU が起こしたタスクに気づくため
- **カーネルロック**: `xchgl` のスピンロック 1 つ。カーネルに入った直後に取り、出る直前に放す
- **CPU アフィニティ**: タスクは、それを生成した CPU で動く

詳しくは [docs/jp/11-smp.md](docs/jp/11-smp.md) を参照。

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
  sched.c           タスクの状態、スケジューラ、待ち行列、時間待ち
  sys_tsk.c         cre_tsk, slp_tsk, wup_tsk, dly_tsk
  sys_sem.c         cre_sem, sig_sem, wai_sem
  sys_dtq.c         cre_dtq, psnd_dtq, ipsnd_dtq, rcv_dtq
  syscall.c         機能コード → サービス、拡張サービス
  user.c            デモのタスク (Ring 3 で動く)

lib/lib.c         ユーザ側のサービスコール (int $0x99 を呼ぶ)
include/itron.h   ITRON の型、定数、パケット、機能コード
include/exd.h     拡張サービス (画面出力など)
tools/loc.py      行数の集計
tools/xref.py     付録 D (関数・変数の索引) を生成
tools/figures.py  ドキュメントの SVG 図を生成 (docs/images/{jp,en}/)
```

## ドキュメント

日本語が原本 (`docs/jp/`)、英語は翻訳 (`docs/en/`)。
番号の順に読むと、どの章も前の章で説明したことだけを使って先に進める。目次は [docs/jp/00-guide.md](docs/jp/00-guide.md)。

| 章 | 内容 |
|---|---|
| [1. 全体像](docs/jp/01-overview.md) | 部品とつながり、カーネルが動く 3 つのきっかけ、キー 1 文字の旅 |
| [2. デモ: 画面の見方](docs/jp/02-demo.md) | デモの画面、タスク構成、使っているカーネルの機能 |
| [3. ブートとビルド](docs/jp/03-boot.md) / [4. コードを読む](docs/jp/04-code-boot.md) | ビルド、ブートセクタ、プロテクトモード、メモリマップ、ページング |
| [5. 割り込みと例外](docs/jp/05-interrupt.md) / [6. コードを読む: 初期化](docs/jp/06-code-init.md) / [7. コードを読む: 入口と切り替え](docs/jp/07-code-entry.md) | IDT、PIC、PIT、TSS、システムコール、コンテキストスイッチ |
| [8. カーネル](docs/jp/08-kernel.md) / [9. コードを読む](docs/jp/09-code-kernel.md) / [10. コードを読む: 同期・通信](docs/jp/10-code-ipc.md) | タスクの状態、スケジューラ、時間待ち、セマフォ・データキュー |
| [11. SMP](docs/jp/11-smp.md) / [12. コードを読む](docs/jp/12-code-smp.md) | CPU 1 の起動、Local APIC、APIC タイマー、カーネルロック、キーボード |
| [13. コードを読む: デモのタスク](docs/jp/13-code-demo.md) | バケツリレーのタスクの中身 |
| [14. デバッグ](docs/jp/14-debug.md) | GDB と QEMU モニタでの調べ方 |
| 付録 [A. 用語集](docs/jp/a-glossary.md)、[B. システムコール](docs/jp/b-syscalls.md)、[C. 数値と定数](docs/jp/c-constants.md)、[D. 索引](docs/jp/d-index.md) | 読む途中で引く資料 |

## ITRON サービスコール対応状況

| カテゴリ | 実装済み |
|---|---|
| タスク管理 | cre_tsk (常に起動する) |
| タスク付属同期 | slp_tsk, wup_tsk |
| 時間管理 | dly_tsk |
| セマフォ | cre_sem, sig_sem, wai_sem |
| データキュー | cre_dtq, psnd_dtq, ipsnd_dtq (割り込みハンドラから), rcv_dtq |
| 拡張 (独自) | print_at, print_dec_at, set_key_dtq |

slp_tsk / wup_tsk 以外はすべてデモが使っており、実行して動作を確かめてある (slp_tsk / wup_tsk は以前のデモで確かめた)。
仕様との違いと未実装の一覧は [docs/jp/08-kernel.md](docs/jp/08-kernel.md#8-μitron-40-仕様との違い) を参照。

## 経緯

2000 年に [t-ishii66](https://github.com/t-ishii66) が "SMP MicroITRON ver 4.0.0" として
作成。IBM PC/AT 互換機の i386 CPU 向けに Micro ITRON 4.0 仕様を個人で実装した
趣味プロジェクトだった。

2026 年に公開プロジェクトとして再始動:
詳細なドキュメントを追加し、割り込みハンドリングと SMP コンテキストスイッチの
致命的なバグを修正し、カーネルの動作をリアルタイムで観察できる
マルチタスクデモを構築した (v0.0.1)。

2027 年、2 CPU のマルチタスクを学ぶ教材として、関係の薄い機能を削り、
読みやすい短いコードで書き直した (v0.1.0)。

## ライセンス

フリーソフトウェア。著作権表示はソースファイルを参照。

## クレジット

- 2000年版プログラミング: t-ishii66
- 2026年版割り込み構造、SMP修正: Claude Opus 4.6, t-ishii66
- 2027年版 (v0.1.0) 書き直し (機能の整理、バケツリレーのデモ): Claude Opus 5.5, t-ishii66
- ドキュメント: Claude Opus 5.5
- デバッグ拡張: Claude Opus 5.5
- コードレビュー: t-ishii66
- ドキュメントレビュー: t-ishii66

Copyright(C) 2000-2027 t-ishii66. All rights reserved.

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
