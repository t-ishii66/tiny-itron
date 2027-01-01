# コードを読む: 読む順番と地図

tiny-itron のソース (27 ファイル、約 3,200 行) を、実行される順に全部読むためのシリーズの入口である。
仕組みの説明 ([boot.md](boot.md) など) とは別に、こちらは関数を 1 つずつ引用して「このコードは何をしていて、なぜこう書いたのか」を説明する。

---

## 1. 読む順番

電源を入れてから最初のタスクが動き、デモの画面が動き続けるまでを、次の 7 章でたどる。

| 章 | 内容 | 主なファイル |
|---|---|---|
| [1. ビルドとブート](code-boot.md) | `make` が何を作るか、BIOS から 32 ビットのカーネルに入るまで | Makefile, run.sh, boot.s, start.s, kernel.ld |
| [2. main() と初期化](code-init.md) | CPU 0 と CPU 1 がカーネルを使える状態にするまで | main.c, interrupt.c (前半), page.c, video.c |
| [3. 割り込みの入口とタスク切り替え](code-entry.md) | 割り込み・システムコールの入口と出口、タスクの切り替え | intr.s, interrupt.c (後半), proc.c |
| [4. タスクとスケジューラ](code-kernel.md) | タスクの状態、待ちと起床、タイムアウト、タスク管理のサービスコール | itron.h, kernel.h, sched.c, sys_tsk.c |
| [5. 同期・通信とシステムコール](code-ipc.md) | セマフォ、データキュー、メッセージバッファ、ユーザー側のスタブ | sys_sem.c, sys_dtq.c, sys_mbf.c, syscall.c, lib.c |
| [6. 2 つ目の CPU とキーボード](code-smp.md) | Local APIC、CPU 1 の起動、カーネルロック、キー入力 | smp.c, keyboard.c |
| [7. デモのタスク](code-demo.md) | 画面に見えているタスクの中身 | user.c |

1 章から順に読むと、どの章でも「まだ説明していない関数」がほとんど出てこない。
ただし 2 章と 3 章は、CPU 1 の起動 (6 章) とカーネルロック (6 章) を先に少し使う。
そこでは 1〜2 文の説明と 6 章へのリンクを置いてある。

仕組みの全体像を先に知りたいときは、[boot.md](boot.md) → [interrupt.md](interrupt.md) → [kernel.md](kernel.md) → [smp.md](smp.md) を先に読むとよい。
コードを読む章は、仕組みの説明を繰り返さず、そちらにリンクする。

---

## 2. ファイルの地図

すべてのソースファイルと、それを読む章の対応である。行数は空行・コメントを含む。

### 2.1 i386/ (ハードウェアに近い部分)

| ファイル | 行数 | 役割 | 章 |
|---|---:|---|---|
| `boot/boot.s` | 154 | ブートセクタ。カーネルを 0x3000 に読み込む | 1 |
| `start.s` | 166 | リアルモード → プロテクトモード、GDT、両 CPU の入口 | 1 |
| `kernel.ld` | 61 | リンカスクリプト。カーネルとユーザーのセクションを分ける | 1 |
| `main.c` | 98 | `main()` (CPU 0) と `ap_main()` (CPU 1) | 2 |
| `x86.h` | 33 | セレクタの値、`inb` / `outb` | 2 |
| `interrupt.c` | 310 | IDT・TSS・PIC・PIT の初期化 (2 章)、C の割り込みハンドラ (3 章) | 2, 3 |
| `interrupt.h` | 40 | `struct pt_regs` (割り込みで積まれるフレーム) | 3 |
| `page.c` / `page.h` | 106 / 10 | ページテーブルの作成とページングの有効化 | 2 |
| `video.c` / `video.h` | 202 / 19 | VGA テキスト画面への出力 | 2 |
| `intr.s` | 198 | `SAVE_ALL` / `RESTORE_ALL`、割り込みの入口、共通の出口 | 3 |
| `proc.c` / `proc.h` | 134 / 9 | タスクのスタックと最初のフレーム、`switch_task()` | 3 |
| `smp.c` / `smp.h` | 163 / 17 | Local APIC、CPU 1 の起動、APIC タイマー、カーネルロック | 6 |
| `keyboard.c` | 95 | スキャンコード → 文字 → データキュー | 6 |

### 2.2 kernel/ (ITRON のカーネル)

| ファイル | 行数 | 役割 | 章 |
|---|---:|---|---|
| `kernel.h` | 78 | TCB (`T_TSK`) とカーネル内部の関数 | 4 |
| `sched.c` | 170 | タスクの状態遷移、スケジューラ、待ち行列、タイムアウト | 4 |
| `sys_tsk.c` | 81 | `cre_tsk`, `act_tsk`, `slp_tsk`, `wup_tsk`, `dly_tsk` | 4 |
| `sys_sem.c` | 62 | `cre_sem`, `sig_sem`, `wai_sem`, `pol_sem` | 5 |
| `sys_dtq.c` | 88 | `cre_dtq`, `ipsnd_dtq`, `rcv_dtq` | 5 |
| `sys_mbf.c` | 126 | `cre_mbf`, `psnd_mbf`, `trcv_mbf` | 5 |
| `syscall.c` | 115 | 機能コード → サービスの振り分け、拡張サービス | 5 |
| `user.c` | 361 | デモのタスク (Ring 3 で動く) | 7 |

### 2.3 lib/ と include/

| ファイル | 行数 | 役割 | 章 |
|---|---:|---|---|
| `lib/lib.c` | 164 | ユーザー側のサービスコール (`int $0x99` を呼ぶスタブ) | 5 |
| `include/itron.h` | 159 | ITRON の型・定数・パケット・機能コード | 4 |
| `include/exd.h` | 30 | 拡張サービス (画面出力など) の宣言 | 5 |

### 2.4 ビルドと実行

| ファイル | 行数 | 役割 | 章 |
|---|---:|---|---|
| `Makefile`、`kernel/`・`lib/`・`i386/` の `Makefile` | 140 | kernel → lib → i386 の順にビルドする (ブートセクタは `i386/Makefile` が作る) | 1 |
| `run.sh` | 66 | QEMU の起動オプション | 1 |

---

## 3. 読むときの道具

- **grep**: 関数の定義と呼び出し元を探す。`grep -n 'make_ready' kernel/*.c i386/*.c` のように使う。
  多くの関数は戻り値の型を前の行に書き、関数名を行頭に置いているので、`grep -n '^make_ready' kernel/*.c` で定義だけを探せる
- **GDB**: 読んだコードが本当にそう動くかを、止めて確かめられる。
  `./run.sh -G` で QEMU を待たせ、`hbreak 関数名` で止める (理由は [debug.md](debug.md))。
  たとえば 3 章を読みながら `hbreak switch_task` で止め、`print *frame` を見るとよい
- **tools/loc.py**: ファイルごとの行数を数える。`tools/loc.py v0.0.1` で旧版と比べられる

---

## 関連ドキュメント

- [boot.md](boot.md): ビルド、ブート、メモリマップ、ページング
- [interrupt.md](interrupt.md): 割り込み、システムコール、コンテキストスイッチ
- [kernel.md](kernel.md): タスクとスケジューラ、同期・通信
- [smp.md](smp.md): 2 つの CPU とカーネルロック
- [demo.md](demo.md): デモの画面
- [debug.md](debug.md): GDB での調べ方
