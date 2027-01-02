# 14. デバッグ: GDB と QEMU モニタ

GDB と QEMU の機能を使って、動いているカーネルとタスクの状態を調べる方法を説明する。
ここに載せたコマンドと出力は、実際に QEMU で実行して確かめたものである。

---

## 1. 起動と接続

```bash
# ターミナル 1: QEMU を GDB 待ちで起動する (CPU は止まったまま)
./run.sh -G

# ターミナル 2
gdb i386/_kernel
(gdb) set architecture i386
(gdb) target remote :1234
(gdb) hbreak first_task
(gdb) continue
```

- `./run.sh -G` は QEMU に `-s -S` を渡す。`-s` は TCP ポート 1234 で GDB を待ち、`-S` は CPU を止めたまま起動する
- `i386/_kernel` は、リンクしたままの ELF ファイルである。`-g` 付きでビルドしているので、
  関数名・変数名・行番号が入っている ([03-boot.md §2](03-boot.md#2-ビルド))
- Docker のコンテナの中でビルドした場合、デバッグ情報に入っているソースのディレクトリ
  (例: `/src/i386`) はホストにない。プロジェクトのトップで `(gdb) directory i386 kernel lib` を実行すると、
  GDB はそこからソースを探す
- x86_64 の Linux では `gdb` で、macOS では `i386-elf-gdb` などのクロス GDB で接続する。
  `set architecture i386` は、64 ビット用の GDB に 32 ビットのコードだと伝えるために必要になる

### 1.1 break ではなく hbreak を使う

接続した時点では、カーネルはまだメモリに読み込まれていない (CPU は BIOS の入口 0xFFF0 にいる)。
`break` は、その番地の命令を書き換えてブレークポイントを作る。
そのため、後から boot.s がカーネルを読み込むと上書きされ、止まらない。
`hbreak` は CPU のデバッグレジスタを使うので、メモリの中身に関係なく止まる。

デバッグレジスタは 4 つしかないので、一度に置ける `hbreak` は 4 つまでである。
いったん `first_task` などで止まった後なら、カーネルは読み込み済みなので `break` も使える。

---

## 2. 2 つの CPU

GDB は、CPU をそれぞれ 1 つのスレッドとして見せる。

```
(gdb) info threads
  Id   Target Id                    Frame
* 1    Thread 1.1 (CPU#0 [running]) switch_task (frame=0x1a8e8 <kernel_stack+8136>) at proc.c:108
  2    Thread 1.2 (CPU#1 [running]) xchg (lock=0x2992c <kernel_lk>, value=1) at smp.c:144
```

この例では、CPU 0 がカーネルの中で `switch_task` を実行しており、CPU 1 はカーネルロックが空くのを
`xchg` で待っている ([11-smp.md §5](11-smp.md#5-カーネルロック))。
`thread 2` で CPU 1 に切り替えると、CPU 1 のレジスタとバックトレースを見られる。

`main()` で止めたときは、CPU 1 はまだ起こされていないので `[halted]` になっている。

---

## 3. タスクの状態を見る

### 3.1 主な変数

| 式 | 内容 | 例 |
|----|------|-----|
| `print run_tskid` | 各 CPU が実行中のタスク ID | `{5, 6}` (両方ともアイドル) |
| `print tsk[3]` | Task 3 の TCB ([08-kernel.md §3](08-kernel.md#3-tcb-タスク管理ブロック)) | 下記 |
| `print switch_request` | 切り替え要求 | `{0, 1}` |
| `print timer_ticks` | PIT の割り込み回数 | |
| `print task_count` | タスクごとの、扱った文字の数 (デモ) | `{0, 1, 3, 2, 5, 0, 0}` |
| `print chars_sent - chars_shown` | 使っているバケツの数 (デモ) | `3` |
| `print key_dtq_id` | キーの送り先のデータキュー | `1` |
| `print $cs` | いまの CS。27 (0x1B) なら Ring 3、8 なら Ring 0 | |

次の例は、`hello` を速く打った 0.5 秒ほど後に止めたものである。

```
(gdb) print tsk[3]
$2 = {tskstat = 4, tskwait = 2, wobjid = 0, wait_buf = 0x97b4 <user_stack+16308>, tskpri = 15,
      cpu = 0, order = 44, wupcnt = 0, lefttmo = 1, kern_esp = 112872}
(gdb) print tsk[4]
$4 = {tskstat = 4, tskwait = 4, wobjid = 1, wait_buf = 0xa7e0 <user_stack+20448>, tskpri = 1,
      cpu = 1, order = 41, wupcnt = 0, lefttmo = 0, kern_esp = 116968}
```

`tskstat` と `tskwait` は数値で表示される。値の意味は `include/itron.h` の定義で引く。

- Task 3 は文字を持って `dly_tsk` で待っており (`tskstat = 4`、`tskwait = 2`)、あと 1 ティックで起きる (`lefttmo = 1`)。
  `wait_buf` は、前に `rcv_dtq` で待ったときの値が残っているだけである
- Task 4 はセマフォ 1 を待っている (`tskwait = 4`、`wobjid = 1`)。バケツが 3 個とも使われているからである
  (`print chars_sent - chars_shown` が 3)

| tskstat | 状態 | | tskwait | 待っているもの |
|--------:|------|-|--------:|--------------|
| 1 | `TTS_RUN` | | 1 | `TTW_SLP` (slp_tsk) |
| 2 | `TTS_RDY` | | 2 | `TTW_DLY` (dly_tsk) |
| 4 | `TTS_WAI` | | 4 | `TTW_SEM` (wai_sem) |
| | | | 0x20 | `TTW_RDTQ` (rcv_dtq) |

### 3.2 止まっているタスクのレジスタ

実行していないタスクのレジスタは、そのタスクのカーネルスタック上の `pt_regs` フレームにある。
`tsk[].kern_esp` がそのアドレスなので、構造体として表示できる
([05-interrupt.md §11](05-interrupt.md#11-コンテキストスイッチ))。

```
(gdb) print *(struct pt_regs *)tsk[3].kern_esp
$5 = {es = 35, ds = 35, edi = 0, esi = 0, ebp = 38756, ebx = 12, edx = 0, ecx = 0, eax = 0,
      eip = 21803, cs = 27, eflags = 518, esp = 38728, ss = 35}
(gdb) info symbol ((struct pt_regs *)tsk[3].kern_esp)->eip
call_kernel + 29 in section .user_text
```

- `eip` はタスクが次に実行する命令、`esp` はユーザースタック、`eax` はシステムコールの戻り値になる値
- 待っているタスクの `eip` は、たいてい `call_kernel` (lib.c) の `int $0x99` の直後を指している。
  システムコールの中で待ちに入ったからである
- `cs = 27` (0x1B)、`ds = ss = 35` (0x23) はユーザーのセレクタ、`eflags = 518` (0x206) は IF (0x200) が 1 (0x4 は演算結果のフラグ PF、0x2 は常に 1)。`ebx = 12` は `dly_tsk(12)` の引数

### 3.3 よく使うブレークポイント

| 場所 | 止まるとき |
|------|----------|
| `main` / `ap_main` | CPU 0 / CPU 1 が C に入った |
| `first_task`、`usr_main`、`second_task`、`kbd_task` | 各タスクが最初に動いた |
| `switch_task` | カーネルの出口 (割り込み・システムコールのたび)。とても頻繁 |
| `schedule` | 切り替え要求があって、タスクを選び直すとき |
| `syscall_dispatch` | システムコールのたび。`print fncd` で機能コードを見る |
| `key_intr` | キーが押された (離されたときも) |
| `make_ready` | タスクが実行可能になる (生成・起床)。`print tskid` |
| `c_intr_fault` | #GP / #PF が起きた |

条件付きにすると、特定のタスクだけで止められる。
次の例は、キーが押されて Task 4 の待ちが解けるところで止め、どこから呼ばれたかを見ている。
(`make_ready` は Task 4 を生成したときにも呼ばれるので、`kbd_task` に着いてから設定する。)

```
(gdb) hbreak kbd_task
(gdb) continue
(gdb) break make_ready if tskid == 4
(gdb) continue
        (QEMU の画面で a を押す)
Thread 1 hit Breakpoint 2, make_ready (tskid=4) at sched.c:51
(gdb) bt
#0  make_ready (tskid=4) at sched.c:51
#1  0x000048e3 in sys_ipsnd_dtq (dtqid=1, data=97) at sys_dtq.c:60
#2  0x00003df5 in key_intr () at keyboard.c:74
#3  0x00003a02 in c_intr_irq1 () at interrupt.c:259
#4  0x000035d7 in intr_irq1 () at intr.s:102
```

CPU 0 のキーボード割り込み (`intr_irq1`) から、データキュー 1 に `'a'` (97) を送り、
待っていた Task 4 を起こしている ([02-demo.md §3.3](02-demo.md#33-キー入力の流れ))。

同じブレークポイントは、Task 4 がバケツを待っているときにも止まる。速く 5 文字打ってバケツを使い切り、
`break sys_sig_sem` で止めてから `make_ready` まで進めると、別の経路が見える。

```
Thread 1 hit Breakpoint 3, make_ready (tskid=4) at sched.c:51
(gdb) bt
#0  make_ready (tskid=4) at sched.c:51
#1  0x000047c6 in sys_sig_sem (semid=1) at sys_sem.c:37
#2  0x0000417a in syscall_dispatch (fncd=-35, a1=1, a2=0, a3=0, a4=0, a5=0) at syscall.c:58
#3  0x00003a59 in c_intr_syscall (regs=0x198e8 <kernel_stack+8136>) at interrupt.c:272
#4  0x00003612 in intr_syscall () at intr.s:123
(gdb) info threads
  Id   Target Id                    Frame
* 1    Thread 1.1 (CPU#0 [running]) make_ready (tskid=4) at sched.c:51
  2    Thread 1.2 (CPU#1 [running]) idle_task (exinf=6) at user.c:269
```

CPU 0 (Thread 1) の Task 1 が `sig_sem(1)` (機能コード -35 = -0x23) でバケツを返し、
CPU 1 で待っていた Task 4 を起こしている。このとき CPU 1 はアイドルタスクを動かしており、
次の APIC タイマー割り込みで Task 4 に切り替わる ([02-demo.md §3.2](02-demo.md#32-流す量を決める-セマフォ-バケツ))。

同じように `break schedule if cpu == 1` とすると、CPU 1 がタスクを選び直すときだけ止まる。

---

## 4. QEMU モニタ

GDB を使わなくても、QEMU のモニタから CPU とメモリを見られる。
`./run.sh -g` (GTK ウィンドウ) では Ctrl+Alt+2 でモニタに切り替わる (Ctrl+Alt+1 で画面に戻る)。

| コマンド | 内容 |
|---------|------|
| `info registers` | いまの CPU のレジスタ。`CPL=3` なら Ring 3、`CR0=80000011` ならページング有効 |
| `cpu 1` | 以後のコマンドの対象を CPU 1 にする |
| `info tlb` | ページテーブルの内容 (下記) |
| `xp /4wx 0x2d000` | 物理メモリを 4 ワード表示 (アドレスは `nm i386/_kernel` で調べる) |
| `sendkey h` | キーを送る |

`info tlb` は、割り当てたページを 1 行ずつ表示する。`U` があるのがユーザーページである
([03-boot.md §6](03-boot.md#6-ページング))。

```
0000000000004000: 0000000000004000 ----A---W      カーネル (.rodata など)
0000000000005000: 0000000000005000 ---DA--UW      ユーザー (__user_start)
0000000000017000: 0000000000017000 ---DA---W      カーネル (.bss)
00000000000b8000: 00000000000b8000 ---DA---W      VGA
00000000fee00000: 00000000fee00000 ---DAC--W      Local APIC (C = キャッシュ無効)
```

---

## 5. 割り込みのログ

```bash
./run.sh -d       # 割り込みと例外を qemu.log に記録する
```

QEMU の `-d int` で、CPU が受けた割り込み・例外が 1 件ずつ記録される。
`v=` がベクタ、`cpl=` がそのときの特権レベル、`IP=` が割り込まれた場所である。

```
 v=99 e=0000 i=1 cpl=3 IP=001b:000068fe ...   Ring 3 からのシステムコール (int $0x99)
 v=80 e=0000 i=0 cpl=3 IP=001b:000065a9 ...   Ring 3 で PIT の割り込みを受けた
 v=0e e=0005 i=0 cpl=3 ...                    #PF (ベクタ 14)、エラーコード 5
```

何も表示せずに止まるときは、まずこのログで最後の例外を探す。
たとえば `IP=0008:...` と `SP=0010:00000000` の #GP なら、カーネルが ESP = 0 のフレームに切り替えている。
スケジューラが、まだ作っていないタスクを選んでいる可能性がある。

---

## 関連ドキュメント

- [02-demo.md](02-demo.md) — デモのタスクと画面
- [08-kernel.md](08-kernel.md) — TCB とタスクの状態
- [05-interrupt.md](05-interrupt.md) — pt_regs フレームと例外
- [11-smp.md](11-smp.md) — 2 つの CPU とカーネルロック

---

[← 13. コードを読む: デモのタスク](13-code-demo.md) ・ [目次](00-guide.md) ・ [付録 A. 用語集 →](a-glossary.md)
