# 割り込みと例外

CPU が割り込み・例外・システムコールを受けてから C の関数が呼ばれ、元の処理に戻るまでを説明する。
対象ファイルは `i386/intr.s`、`i386/interrupt.c`、`i386/interrupt.h`、`i386/proc.c`、`i386/keyboard.c`、`kernel/syscall.c`、`lib/lib.c` である。
どのタスクを選ぶか (スケジューリングの規則) は [kernel.md](kernel.md) で説明する。

---

## 1. 全体の流れ

タイマー割り込みを例にすると、次の順で処理が進む。

```
 PIT (タイマー) ──IRQ 0──▶ PIC ──ベクタ 0x80──▶ CPU
                                               │ IDT[0x80] を引く
                                               ▼
                                   intr_irq0 (intr.s)
                                     SAVE_ALL      レジスタをスタックに積む
                                     call c_intr_irq0   ── interrupt.c
                                                          timer_ticks++
                                                          sched_tick()  時間待ちを数える
                                                          PIC に EOI を送る
                                   intr_return
                                     call switch_task   ── 必要ならタスクを切り替える (§11)
                                     RESTORE_ALL   レジスタを戻す
                                     iret          割り込まれた場所へ戻る
```

---

## 2. ベクタ

CPU は割り込み・例外を 0〜255 の番号 (ベクタ) で区別する。

| ベクタ | 発生源 | このカーネルでの受け口 |
|-------:|--------|----------------------|
| 0〜31 | CPU の例外 (Intel が予約) | 13 (#GP) と 14 (#PF) は専用、他は共通 |
| 0x80〜0x87 | IRQ 0〜7 (マスタ PIC) | 0x80 (IRQ 0, PIT)、0x81 (IRQ 1, キーボード) |
| 0x90〜0x97 | IRQ 8〜15 (スレーブ PIC) | 使わない |
| 0x99 | `int $0x99` (システムコール) | `intr_syscall` |
| 0x9A | APIC タイマー (両方の CPU) | `intr_apic_timer` ([smp.md §4](smp.md#4-apic-タイマー)) |
| 0xFF | Local APIC の spurious 割り込み | 共通 (`intr_unexpected`) |
| その他 | — | 共通 (`intr_unexpected`) |

IRQ のベクタは PIC の初期化 (§4) で決める。0〜31 は CPU の例外と重なるので使えないが、
32 以上ならどこでもよい。0x80 / 0x90 / 0x99 は v0.0.1 から引き継いだ決め打ちの値である。

---

## 3. IDT

IDT (Interrupt Descriptor Table) は「ベクタ番号 → 処理を始めるアドレス」の表である。
`idt_init()` が 256 個のエントリ (ゲート) を埋め、`lidt` 命令で CPU に場所を教える。

```
 ゲート (8 バイト)
 ┌──────────────┬──────────┬──────┬──────┬───────────────┐
 │ offset[15:0] │ selector │  0   │ type │ offset[31:16] │
 └──────────────┴──────────┴──────┴──────┴───────────────┘
   受け口のアドレス  0x08       type 0x8E = 存在 | DPL 0 | 32 ビット割り込みゲート
   (下位 16 ビット) (カーネルコード)  type 0xEE = 同じで DPL 3 (システムコールだけ)
```

ゲートの DPL は、`int` 命令でそのベクタを呼べる最も低い特権レベルを表す。
Ring 3 のタスクが `int $0x99` を実行できるように、システムコールのゲートだけを DPL 3 にしている。
ほかのベクタを Ring 3 から `int` で呼ぶと #GP になる (§7)。
ハードウェア割り込みと例外は、ゲートの DPL に関係なく受け付けられる。

- すべてのゲートを「割り込みゲート」にしている。割り込みゲートは、受け口に入るときに
  EFLAGS.IF を 0 にする。そのため、ハンドラの実行中に別の IRQ が割り込むことはない
- まず 256 個すべてを `intr_unexpected` で埋め、使うベクタだけを上書きする。
  想定外の割り込みが来ても、暴走せずに必ずメッセージを出して止まる

---

## 4. PIC (i8259)

PIC (Programmable Interrupt Controller) は、デバイスの IRQ 線を CPU のベクタに変換する。
PC/AT には 2 個あり、スレーブの出力がマスタの IRQ 2 に入っている。

```
 IRQ 0 (PIT)      ─┐
 IRQ 1 (キーボード) ─┤
   ...            ─┼─▶ マスタ (ポート 0x20 / 0x21) ──▶ CPU
 IRQ 2 ◀──────────┘         ▲
                            │
 IRQ 8〜15        ───▶ スレーブ (ポート 0xA0 / 0xA1)
```

### 4.1 初期化

`pic_init()` は、マスタとスレーブに 4 つの初期化コマンド (ICW1〜4) をこの順に送る。

| | マスタ | スレーブ | 意味 |
|---|---|---|---|
| ICW1 | 0x11 | 0x11 | 初期化開始。ICW4 を送る |
| ICW2 | 0x80 | 0x90 | IRQ 0 (スレーブは IRQ 8) に割り当てるベクタ |
| ICW3 | 0x04 | 0x02 | マスタ: IRQ 2 (ビット 2) にスレーブがいる / スレーブ: 自分の番号は 2 |
| ICW4 | 0x01 | 0x01 | 8086 モード |

最後に、データポートへ 0xFF を書いて全 IRQ をマスクする (ビット n = 1 で IRQ n を止める)。
QEMU は初期化後に全 IRQ を通してしまうので、このマスクが必要である。
使う IRQ だけを `irq_unmask()` で開ける。

### 4.2 EOI

PIC は、IRQ を CPU に渡したあと EOI (End Of Interrupt) を受け取るまで、
同じかそれより低い優先度の IRQ を渡さない。ハンドラは処理の最後に、マスタのポート 0x20 へ
0x20 を書いて EOI を送る。

---

## 5. PIT (i8254)

PIT (Programmable Interval Timer) のチャネル 0 は、1,193,182 Hz のクロックで
設定値から 0 まで数え、0 になるたびに IRQ 0 を出す。

```
 設定値 = 1193182 / HZ = 1193182 / 60 = 19886
 → 1 秒に 60 回 (約 16.7 ms ごと) IRQ 0 が発生する
```

`pit_init()` は、コマンドポート 0x43 に 0x36 を書く。0x36 は
「チャネル 0、下位バイト → 上位バイトの順に設定、モード 3 (方形波、自動で繰り返す)、2 進数」
を意味する。続いてデータポート 0x40 に設定値を下位・上位の順に書く。

IRQ 0 が来るたびに `c_intr_irq0()` が `timer_ticks` を 1 増やし、`sched_tick()` で
時間待ちのタスクの残り時間を 1 減らす ([kernel.md §6](kernel.md#6-時間待ちとタイムアウト))。
GDB で `print timer_ticks` とすると、起動からのティック数がわかる。

---

## 6. 受け口と SAVE_ALL / RESTORE_ALL

### 6.1 CPU が積むもの

CPU は、受け口へジャンプする前に、割り込まれた処理に戻るための情報をスタックに積む。
何を積むかは、割り込まれたときの特権レベルによって変わる。

```
 Ring 3 から来たとき                 Ring 0 から来たとき
 (スタックを切り替える)               (同じスタックのまま)

 ┌──────────┐ 高いアドレス          ┌──────────┐
 │    SS    │                     │  EFLAGS  │
 │   ESP    │                     │    CS    │
 │  EFLAGS  │                     │   EIP    │ ← ESP
 │    CS    │                     └──────────┘
 │   EIP    │ ← ESP
 └──────────┘
```

Ring 3 から来たときは、CPU が TSS に書かれたカーネルスタックに切り替え、
元のスタック (SS / ESP) もそこに積む。一部の例外 (#GP、#PF など) は、
さらに EIP の下にエラーコードを 1 ワード積む。

### 6.2 SAVE_ALL が作るフレーム

IRQ の受け口は、最初に `SAVE_ALL` マクロで汎用レジスタと DS / ES を積む。
CPU が積んだ部分と合わせて、`struct pt_regs` (interrupt.h) の形になる。

```
 ESP+0x00  ES     ┐
 ESP+0x04  DS     │
 ESP+0x08  EDI    │
 ESP+0x0C  ESI    │ SAVE_ALL が積む
 ESP+0x10  EBP    │
 ESP+0x14  EBX    │
 ESP+0x18  EDX    │
 ESP+0x1C  ECX    │
 ESP+0x20  EAX    ┘
 ESP+0x24  EIP    ┐
 ESP+0x28  CS     │ CPU が積む
 ESP+0x2C  EFLAGS ┘
 ESP+0x30  ESP    ┐ Ring 3 から来たときだけ
 ESP+0x34  SS     ┘
```

そのあと DS / ES にカーネルのデータセレクタ (0x10) を入れる。割り込まれた処理が
ユーザーのセレクタで動いていた場合でも、C のコードがカーネルのデータを扱えるようにするためである。

C の処理が終わると `RESTORE_ALL` が逆順に取り出し、`iret` が EIP / CS / EFLAGS
(Ring 3 へ戻るときは ESP / SS も) を取り出して、割り込まれた場所から実行を再開する。

---

## 7. 例外

| 受け口 | ベクタ | 表示する内容 |
|--------|-------:|-------------|
| `intr_gp` | 13 (#GP) | エラーコード、EIP、CS |
| `intr_pf` | 14 (#PF) | 原因のアドレス (CR2)、エラーコード、EIP、CS |
| `intr_unexpected` | その他すべて | 「unexpected interrupt or exception」 |

どの例外も、メッセージを表示して CPU を止める (`cli; hlt`)。戻らないので、
例外の受け口では SAVE_ALL / RESTORE_ALL を使わない。

- #GP は、不正なセレクタをセグメントレジスタに入れた、Ring 3 から特権命令を実行した、
  などで起きる。エラーコードには、原因のセレクタが入ることが多い
- #PF は、ページングが有効なときに、存在しないページや権限のないページに触れると起きる
- 共通の受け口 `intr_unexpected` は、どのベクタで呼ばれたかを知る方法がない
  (CPU はベクタ番号を積まない)。区別したい例外ができたら、専用の受け口を足す

Ring 3 のタスクが保護に触れたときの表示例を示す。

| Ring 3 で実行したもの | 表示 | 理由 |
|----------------------|------|------|
| `cli` | `#GP error=0 ... cs=1b` | 割り込みフラグの操作は特権命令 (IOPL = 0 のため) |
| `int $0x80` | `#GP error=402 ... cs=1b` | ゲート 0x80 の DPL は 0。エラーコード 0x402 = ベクタ 0x80 × 8 + 2 (ビット 1 =「IDT のエントリ」) |

---

## 8. TSS

§6.1 のとおり、Ring 3 で動いているときに割り込みが来ると、CPU はカーネル用のスタックに
切り替えてからフレームを積む。ユーザーのスタックは信用できないからである。
切り替え先は TSS (Task State Segment) に書いておく。

```
 Ring 3 で割り込み発生
   │  CPU が Task Register の指す TSS を読む
   ▼
 SS = tss.ss0 (0x10)、ESP = tss.esp0   ← ここからカーネルスタック
   │
   ▼
 SS, ESP, EFLAGS, CS, EIP を積んで受け口へ
```

- TSS は本来、ハードウェアによるタスク切り替えのための構造体 (104 バイト) である。
  このカーネルはその機能を使わず、CPU が読む `esp0` と `ss0` だけを設定する
- CPU ごとに別のタスクが動くので、TSS も CPU ごとに 1 つ持つ (`tss[2]`)
- `esp0` は「次に Ring 3 から割り込まれたときに使うカーネルスタックの一番上」である。
  タスクを切り替えるたびに、そのタスクのカーネルスタックの一番上へ更新する (`tss_set_esp0()`)
- `iomap_base` に TSS の大きさ以上の値を入れると「I/O 許可マップなし」を意味し、
  Ring 3 からの `in` / `out` 命令は必ず #GP になる

### 8.1 GDT への登録

CPU は TSS を GDT のディスクリプタ経由で参照する。`tss_init(cpu)` が GDT の 0x28 (CPU 0) または
0x30 (CPU 1) の枠にディスクリプタを書き込み、`ltr` 命令で Task Register にそのセレクタを入れる。

```
 ベース   = &tss[cpu]           リミット = 103 (104 バイト - 1)
 access   = 0x89                存在 | DPL 0 | タイプ 9 (32 ビット TSS、未使用中)
 flags    = 0                   リミットをバイト単位で数える
```

この 2 枠は start.s では 0 のまま空けてある。ディスクリプタはベースアドレスを 3 つに分けて持つが、
`tss[cpu]` のアドレスはリンク時に決まるため、アセンブラのコード中で分解して書けない。
そこで、実行時に C のコードで書き込む。

---

## 9. システムコール

### 9.1 流れ

```
 Ring 3: print_at(4, 0, "...", 0x07)                          lib/lib.c
           │  call_kernel(): EAX = 機能コード, EBX〜EDI = 引数
           │  int $0x99
           ▼
 Ring 0: intr_syscall                                          intr.s
           │  SAVE_ALL        (ユーザーの EAX〜EDI が pt_regs に入る)
           │  push ESP        (= struct pt_regs * を引数にする)
           ▼
         c_intr_syscall(regs)                                 interrupt.c
           │  regs->eax = syscall_dispatch(regs->eax, regs->ebx, ...)
           ▼
         syscall_dispatch(fncd, a1..a5)                        kernel/syscall.c
           │  switch (fncd) で各サービスの関数を呼ぶ
           ▼
         intr_return: RESTORE_ALL  (regs->eax がユーザーの EAX に戻る)
                      iret         (Ring 3 へ)
```

### 9.2 レジスタの約束

| レジスタ | 呼び出し時 | 戻り時 |
|---------|-----------|--------|
| EAX | 機能コード (`TFN_*`) | 戻り値 |
| EBX | 引数 1 | 変わらない |
| ECX | 引数 2 | 変わらない |
| EDX | 引数 3 | 変わらない |
| ESI | 引数 4 | 変わらない |
| EDI | 引数 5 | 変わらない |

- 機能コードは μITRON 4.0 仕様の値 (負の数) を使う。
  拡張サービス (画面出力など) は -0xE3 以降で、v0.0.1 と同じ値である (`include/itron.h`)
- 戻り値は、`c_intr_syscall()` がフレームの EAX の位置 (`regs->eax`) に書き込む。
  `RESTORE_ALL` がそれを EAX に戻すので、ユーザー側の `int $0x99` の直後には EAX に戻り値が入っている
- 引数をレジスタで渡すので、カーネルがユーザーのスタックを読む必要はない

### 9.3 ディスパッチ

`syscall_dispatch()` は機能コードの `switch` 文である。未対応の機能コードには
`E_NOSPT` を返す。引数はレジスタの値 (整数) として届くので、
各 `case` でサービスが期待する型 (ポインタなど) に変換してから渡す。

---

## 10. Ring 3 への入り方

CPU には「Ring 3 へジャンプする」命令がない。Ring 0 から Ring 3 へ移る方法は、
Ring 3 のセレクタが入ったフレームから `iret` することである。

`start_task(frame)` (intr.s) は、`proc_setup()` (proc.c) が手で組んだ `pt_regs` フレームを ESP に入れ、
共通の戻り道の後半 `intr_resume` (RESTORE_ALL + iret) へジャンプする。
CPU から見ると、「タスクの入口で割り込まれていたタスクに戻る」のと区別がつかない。

```
 タスクのカーネルスタック                          一番上 (= tss.esp0)
 ┌──────────── ... ──────┬──────────────────────────────┐
 │    (下へ伸びる)         │ pt_regs                      │
 └──────────── ... ──────┴──────────────────────────────┘
                         ^ frame
   es, ds   = 0x23       (ユーザーデータ)
   eip      = タスクの入口
   cs       = 0x1B       (ユーザーコード、RPL 3 → iret で Ring 3 に下りる)
   eflags   = 0x202      (IF = 1: Ring 3 に入った瞬間から割り込みを受け付ける)
   esp, ss  = ユーザースタックの一番上, 0x23
```

フレームはカーネルスタックの一番上に置く。こうすると、タスクが Ring 3 で割り込まれたとき、
CPU と SAVE_ALL はまったく同じ位置に次のフレームを作る。

ユーザースタックには、C の関数が呼ばれた直後と同じ形で「戻りアドレス」と引数 `exinf` を積む。
戻りアドレスは 0 である。タスクの関数から戻ることは想定していない (`ext_tsk` は未実装)。

---

## 11. コンテキストスイッチ

### 11.1 仕組み

タスクを切り替える場所は 1 か所だけで、すべての割り込みとシステムコールの出口 `intr_return` である。

```
 intr_return:
	pushl	%esp			# 引数 = いまのタスクのフレーム
	call	switch_task		# EAX = 再開するフレーム
	movl	%eax, %esp		# ← ここでスタックが別のタスクのものになる
 intr_resume:
	RESTORE_ALL
	iret
```

`switch_task(frame)` (proc.c) は、再開すべきタスクのフレームのアドレスを返す。
切り替えないなら受け取った `frame` をそのまま返し、切り替えるなら別のタスクのフレームを返す。
それを ESP に入れてから RESTORE_ALL + iret を実行すると、別のタスクのレジスタが戻り、
そのタスクが前回止まった場所から動き出す。

```
 タスク A のカーネルスタック              タスク B のカーネルスタック
 ┌──────────────┐                     ┌──────────────┐
 │ A の pt_regs │ ◀─ いまの ESP         │ B の pt_regs │ ◀─ tsk[B].kern_esp
 └──────────────┘                     └──────────────┘
        │ switch_task:
        │   tsk[A].kern_esp = ESP      (A の続きの場所を覚える)
        │   B = schedule(cpu)
        │   tss.esp0 = B のカーネルスタックの一番上
        │   return tsk[B].kern_esp
        ▼
 movl %eax, %esp → RESTORE_ALL → iret   B が動き出す
```

- A のフレームは A のカーネルスタックに残ったままになる。いつか A が選ばれたら、
  同じ手順で `tsk[A].kern_esp` から再開する
- TSS の `esp0` も B のスタックに変える。次に B が Ring 3 で割り込まれたとき、
  CPU が B のカーネルスタックに切り替えるためである (§8)

### 11.2 いつ切り替えるか

`switch_task()` が実際にスケジューラを呼ぶのは、`switch_request[cpu]` が 1 のときだけである。
タスクの状態が変わる操作 (`make_ready()` / `make_wait()`、[kernel.md](kernel.md)) がこのフラグを立てる。
何も変わっていなければ、タイマー割り込みのたびに同じタスクへそのまま戻る。
もう一方の CPU が立てた要求には、その CPU の次の APIC タイマー割り込み (約 8.4 ms ごと) で気づく
([smp.md §4](smp.md#4-apic-タイマー))。
このカーネルのタスク切り替えは、タイムスライスではなくイベントで起きる。

```
 Task 1: wup_tsk(3) → int $0x99 → sys_wup_tsk → make_ready(3)  → switch_request = 1
                                  intr_return → switch_task → schedule: Task 1 のまま (同じ優先度は割り込まない)
 Task 1: slp_tsk()  → int $0x99 → sys_slp_tsk → make_wait(1)   → switch_request = 1
                                  intr_return → switch_task → schedule: Task 3 を選ぶ
                                  iret → Task 3 が slp_tsk の直後から動き出す
```

### 11.3 割り込みは入れ子にならない

すべての IDT ゲートは割り込みゲート (§3) なので、CPU はカーネルに入った瞬間に IF = 0 にし、
`iret` で Ring 3 へ戻るまで IF = 0 のままである。そのため、カーネルの実行中に別の割り込みが
割り込むことはない。v0.0.1 にあった割り込みの入れ子の深さ (`k_nest0/1`) を数える必要もない。

また、割り込みは常に Ring 3 で受けることになり、フレームは常に SS / ESP まで含む完全な形になる。
`switch_task()` が扱うフレームは、どれも同じ大きさである。

2 つの CPU が同時にカーネルに入ることは、割り込み禁止では防げない。こちらはカーネルロックで防ぐ
([smp.md §5](smp.md#5-カーネルロック))。入口の SAVE_ALL の直後にロックを取り、
`intr_resume` の RESTORE_ALL の直前に放す。

### 11.4 システムコールの戻り値と待ち

`slp_tsk()` のように待ちに入るサービスも、C の関数としてはその場で `E_OK` を返す。
`c_intr_syscall()` はそれを呼び出したタスク自身のフレーム (`regs->eax`) に書いてから
`intr_return` へ進み、そこで別のタスクに切り替わる。
待っていたタスクが後で選ばれると、フレームに書かれていた `E_OK` を EAX に受け取って
`slp_tsk()` から戻る。

`main()` は割り込みを許可しない (`sti` を実行しない)。最初のタスクに入る `iret` が、
IF = 1 の EFLAGS を読み込むことで割り込みが有効になる。

---

## 12. キーボード (IRQ 1)

### 12.1 流れ

キーを押すと、キーボードコントローラが IRQ 1 を上げる。受け口はタイマーと同じ形で、
`intr_irq1` (intr.s) → `c_intr_irq1()` (interrupt.c) → `key_intr()` (keyboard.c) と進む。

```
 キー ──▶ キーボードコントローラ ──IRQ 1──▶ PIC ──ベクタ 0x81──▶ CPU 0
   intr_irq1:  SAVE_ALL → c_intr_irq1()
                            key_intr():  inb(0x60) でスキャンコードを読む
                                         文字に変換する
                                         sys_ipsnd_dtq(key_dtq_id, 文字)
                            PIC に EOI を送る
               intr_return → switch_task → RESTORE_ALL → iret
```

割り込みハンドラは文字をデータキューに送るだけで、画面への表示はしない。
表示するのはキーボードタスク (Task 4) で、`rcv_dtq` で文字を待っている
([kernel.md §7](kernel.md#7-セマフォデータキューメッセージバッファ))。
`sys_ipsnd_dtq()` が待っている Task 4 を実行可能にすると `switch_request` が立ち、
同じ IRQ 1 の出口 `intr_return` で Task 4 に切り替わる。

送り先のデータキュー ID `key_dtq_id` は、Task 4 が起動時に拡張サービス `set_key_dtq(2)` で設定する。
それまでの 0 のあいだ、キーは捨てる。

### 12.2 スキャンコード

キーボードコントローラはポート 0x60 に「スキャンコード」を置く。
キーを押したときと離したときの両方で 1 バイトずつ届き、離したときはビット 7 が 1 になる
(BIOS の初期設定のスキャンコードセット 1)。

| スキャンコード | 意味 | `key_intr()` の処理 |
|---------------|------|-------------------|
| 0x2a / 0x36 (離すと 0xaa / 0xb6) | 左右の Shift | `shift_down` を 1 / 0 にする |
| 0x1d (離すと 0x9d) | Ctrl | `ctrl_down` を 1 / 0 にする |
| 0x01〜0x39 | 主要なキー | `normal_map[]` / `shift_map[]` で文字にする |
| ビット 7 が 1 のもの | キーを離した | 無視する |
| 0x3a 以上 | ファンクションキーなど | 無視する |

Enter は `'\r'`、Backspace は `'\b'` になる。

### 12.3 Ctrl+C

Ctrl を押したまま C (スキャンコード 0x2e) を押すと、`key_intr()` は画面に
「System halted.」と出し、キーボードコントローラのポート 0x64 にコマンド 0xFE を書く。
0xFE は CPU のリセット線を動かすコマンドである。`run.sh` は QEMU を `-no-reboot` 付きで
起動するので、QEMU は再起動せずに終了する。

---

## 関連ドキュメント

- [boot.md](boot.md) — GDT とセレクタの値
- `i386/video.c` — `printk` (例外メッセージの表示に使う)
