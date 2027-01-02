# 7. コードを読む: 割り込みの入口とタスク切り替え

割り込み・例外・システムコールが CPU をカーネルに入れてから、同じタスクか別のタスクへ戻るまでのコードを 1 行ずつ読む。
どの命令の時点でも、カーネルスタックに何が積まれているかを描けるようになることが目標である。

| ファイル | 行数 | 役割 |
|---|---:|---|
| `i386/interrupt.h` | 40 | `struct pt_regs` (保存したレジスタの並び)、ベクタ番号、`HZ` |
| `i386/intr.s` | 198 | `SAVE_ALL` / `RESTORE_ALL`、割り込みの入口、共通の出口 `intr_return`、`start_task` |
| `i386/interrupt.c` (後半) | 約 70 | C のハンドラ `c_intr_irq0` / `c_intr_irq1` / `c_intr_syscall` / `c_intr_fault` / `c_intr_unexpected` |
| `i386/proc.c` / `proc.h` | 123 / 9 | タスクのスタック、最初のフレーム、`switch_task()`、`run_first_task()` |

`interrupt.c` の前半 (IDT・TSS・PIC・PIT の初期化) は [06-code-init.md](06-code-init.md) で読んだ。
APIC タイマーの C ハンドラ `c_intr_apic_timer()` とカーネルロックは smp.c にあり、[12-code-smp.md](12-code-smp.md) で読む。

この章は、次の章 ([08-kernel.md](08-kernel.md)) で説明するカーネルのデータと関数を、名前と役割だけ先に使う。

| 名前 | 役割 | 詳しい説明 |
|---|---|---|
| `tsk[]` | タスクの表 (TCB)。添字がタスク ID。`kern_esp` は、動いていないタスクの保存フレームのアドレス | [08 §3](08-kernel.md#3-tcb-タスク管理ブロック) |
| `TTS_RUN` / `TTS_RDY` / `TTS_WAI` | タスクの状態: 実行中 / 実行可能 / 待ち | [08 §2](08-kernel.md#2-タスクの状態) |
| `run_tskid[cpu]` | その CPU で実行中のタスクの ID | [08 §3](08-kernel.md#3-tcb-タスク管理ブロック) |
| `make_ready()` / `make_wait()` | タスクを実行可能 / 待ちにする。どちらも `switch_request[]` を両方の CPU に立てる | [08 §2](08-kernel.md#2-タスクの状態) |
| `switch_request[cpu]` | 「次にカーネルを出るとき、動かすタスクを選び直せ」という印 | [08 §2](08-kernel.md#2-タスクの状態) |
| `schedule(cpu)` | その CPU の実行可能なタスクから、優先度で次に動かすものを選ぶ | [08 §4](08-kernel.md#4-スケジューラ) |
| `cpu_id()` | いま動いている CPU の番号 (0 / 1) を返す (smp.c) | [11 §2.1](11-smp.md#21-自分はどの-cpu-か) |
| `kernel_lock()` / `kernel_unlock()` | 2 つの CPU が同時にカーネルのデータに触れないようにする 1 つのロックを取る / 放す (smp.c) | [11 §5](11-smp.md#5-カーネルロック) |

---

## 1. フレームの形 (interrupt.h)

### 1.1 struct pt_regs

```c
struct pt_regs {
	unsigned long	es, ds;
	unsigned long	edi, esi, ebp, ebx, edx, ecx, eax;
	unsigned long	eip, cs, eflags;
	unsigned long	esp, ss;
};
```

`struct pt_regs` は、割り込まれたタスクのレジスタがカーネルスタック上にどう並ぶかを C から見た形である。
フィールドは**低いアドレスから順**に書いてある。スタックは低いアドレスへ伸びるので、
最後に積んだもの (ES) が先頭、最初に積んだもの (SS) が末尾になる。

| オフセット | フィールド | 積んだもの |
|---:|---|---|
| 0x00〜0x20 | `es` `ds` `edi` `esi` `ebp` `ebx` `edx` `ecx` `eax` | `SAVE_ALL` (§2.3) |
| 0x24〜0x2C | `eip` `cs` `eflags` | CPU (§2.2) |
| 0x30〜0x34 | `esp` `ss` | CPU (Ring 3 から来たときだけ) |

全体は 14 ワード = 56 バイト (0x38) である。このカーネルでは割り込みを常に Ring 3 で受けるので
([05-interrupt.md §11.3](05-interrupt.md#113-割り込みは入れ子にならない))、`esp` と `ss` のない短いフレームは作られない。
図は [05-interrupt.md §6.2](05-interrupt.md#62-save_all-が作るフレーム) にある。
このフレームは、`c_intr_syscall()` が引数と戻り値を読み書きし (§3.4)、`proc_setup()` が新しいタスクのために手で組み (§4.2)、
`switch_task()` がアドレスを `tsk[].kern_esp` に記録してタスクを切り替える (§4.3) のに使う。

### 1.2 定数と宣言

```c
#define VECT_IRQ0	0x80
#define VECT_IRQ8	0x90
#define VECT_SYSCALL	0x99
#define HZ		60

extern volatile unsigned long timer_ticks;

void key_intr(void);
```

| 名前 | 値 | 根拠 |
|---|---|---|
| `VECT_IRQ0` / `VECT_IRQ8` | 0x80 / 0x90 | マスタ / スレーブ PIC の IRQ に割り当てるベクタ。32 以上なら何でもよく、v0.0.1 の値を引き継いだ決め打ち。IRQ 1 は `VECT_IRQ0 + 1` = 0x81 になる |
| `VECT_SYSCALL` | 0x99 | `int $0x99` のベクタ。空いていれば何でもよい決め打ち |
| `HZ` | 60 | PIT の割り込み回数 / 秒。`pit_init()` の設定値 1193182 / 60 = 19886 はここから計算で決まる ([05-interrupt.md §5](05-interrupt.md#5-pit-i8254)) |

`timer_ticks` の実体は interrupt.c にある (§3.2)。`key_intr()` は keyboard.c の関数で、`c_intr_irq1()` から呼ぶためにここで宣言する。
残りの宣言 (`idt_init` 〜 `irq_unmask`) は初期化の関数で、[06-code-init.md](06-code-init.md) で読んだ。
C のハンドラ (`c_intr_irq0` など) はどのヘッダでも宣言しない。呼ぶのは intr.s だけで、アセンブラは C の宣言を必要としないからである。

---

## 2. 入口と出口 (intr.s)

### 2.1 この章でのスタックの書き方

この章では、タスクのカーネルスタックの一番上のアドレスを **T** と書く。T は `kernel_stack_top(tskid)` (§4.1) の値で、
そのタスクが Ring 3 で動いている間 `tss[cpu].esp0` に入っている ([05-interrupt.md §8](05-interrupt.md#8-tss))。
Ring 3 で動いている間、カーネルスタックは空である。スタックは「アドレス: 中身」を高いアドレスから順に書き、`◀ ESP` が現在の ESP を表す。

### 2.2 CPU が積む 5 ワード

受け口の最初の命令を実行する前に、CPU 自身が次のことをする (Ring 3 で割り込まれた場合)。

1. TSS から SS = `ss0` (0x10)、ESP = `esp0` (= T) を読み、カーネルスタックに切り替える
2. 割り込まれたときの SS、ESP、EFLAGS、CS、EIP をこの順に push する
3. 割り込みゲートなので EFLAGS.IF を 0 にし、ゲートに書かれた CS:EIP (0x08:受け口) へ飛ぶ

```
 T-0x04: SS      0x23 (ユーザーのデータセレクタ)
 T-0x08: ESP     ユーザースタックの位置
 T-0x0C: EFLAGS  IF = 1 のはず (Ring 3 は常に IF = 1)
 T-0x10: CS      0x1B (ユーザーのコードセレクタ)
 T-0x14: EIP     割り込まれた命令 (int $0x99 なら、その次の命令) ◀ ESP
```

DS と ES は CPU が変えないので、受け口に入った時点ではまだユーザーの 0x23 のままである。
#GP と #PF だけは、この下にさらにエラーコードを 1 ワード積む (§2.10)。図は [05-interrupt.md §6.1](05-interrupt.md#61-cpu-が積むもの)。

### 2.3 SAVE_ALL

```asm
.macro SAVE_ALL
	pushl	%eax
	pushl	%ecx
	pushl	%edx
	pushl	%ebx
	pushl	%ebp
	pushl	%esi
	pushl	%edi
	pushl	%ds
	pushl	%es
	movw	$0x10, %ax
	movw	%ax, %ds
	movw	%ax, %es
.endm
```

`SAVE_ALL` は、CPU が積まなかったレジスタを全部積み、`struct pt_regs` の形を完成させるマクロである。
9 回の push の後、ESP = T-0x38 になり、ESP がそのままフレームの先頭 (`struct pt_regs *`) を指す。

```
 T-0x04〜T-0x14: SS ESP EFLAGS CS EIP   (CPU)
 T-0x18: EAX     ← ユーザーの EAX (システムコールなら機能コード)
 T-0x1C: ECX
 T-0x20: EDX
 T-0x24: EBX
 T-0x28: EBP
 T-0x2C: ESI
 T-0x30: EDI
 T-0x34: DS      0x23
 T-0x38: ES      0x23                    ◀ ESP = フレームの先頭
```

- push の順番は `struct pt_regs` のフィールドの逆順である。ここを変えたら interrupt.h も変える必要がある
- `pushl %ds` はセレクタを 4 バイトの枠に積むが、上位 16 ビットは CPU によって 0 とは限らない。`popl %ds` は下位 16 ビットしか使わない
- 最後の 3 命令で DS と ES をカーネルのデータセレクタ 0x10 (`SEL_KDATA`、x86.h) にする。
  intr.s は C のヘッダを読めないので、値を直接書いている。EAX はもう積んであるので、`%ax` を壊してよい
- このカーネルの GDT では、ユーザーのデータセグメント (0x23) もベース 0・4 GB なので、0x23 のままでも
  カーネルのデータは読める ([03-boot.md §4.3](03-boot.md#43-gdt))。それでも入れ替えるのは、カーネルは自分のセレクタで動く、
  という前提を崩さないためである (GDT の設定を変えても、ここは壊れない)
- SS (TSS の `ss0`) と CS (ゲートの 0x08) は CPU がもうカーネルの値にしてある。FS と GS はどこでも使わないので積まない

### 2.4 RESTORE_ALL

```asm
.macro RESTORE_ALL
	popl	%es
	popl	%ds
	popl	%edi
	popl	%esi
	popl	%ebp
	popl	%ebx
	popl	%edx
	popl	%ecx
	popl	%eax
.endm
```

`SAVE_ALL` の逆順に 9 ワードを取り出す。ESP がフレームの先頭 (T-0x38) を指している状態で使うと、
終わったときに ESP = T-0x14 (CPU が積んだ EIP の位置) になり、すぐに `iret` できる。
ES と DS はここでユーザーの 0x23 に戻る。まだ Ring 0 だが、DPL 3 のデータセグメントは Ring 0 からも読み込めるので問題ない。
EAX に入るのは、フレームの `eax` の位置にその時点で書かれている値である。
システムコールの戻り値はこの仕組みで返る (§3.4)。

### 2.5 intr_irq0 / intr_irq1 / intr_apic_timer

```asm
intr_irq0:
	SAVE_ALL
	call	kernel_lock
	call	c_intr_irq0
	jmp	intr_return
```

3 つのハードウェア割り込みの受け口は同じ 4 命令で、3 つ目の `call` だけが違う (`intr_irq1` は `c_intr_irq1`、`intr_apic_timer` は `c_intr_apic_timer`)。
IDT の 0x80、0x81、0x9A がそれぞれを指す ([06-code-init.md](06-code-init.md))。

| 命令 | スタック | 説明 |
|---|---|---|
| `SAVE_ALL` | ESP = T-0x38 | フレームが完成する (§2.3) |
| `call kernel_lock` | 呼び出し中は T-0x3C に戻りアドレス | もう一方の CPU がカーネルにいれば、出るまで空回りで待つ ([11-smp.md §5](11-smp.md#5-カーネルロック)) |
| `call c_intr_...` | 同上。C の関数は T-0x3C より下を使う | 仕事をする (§3) |
| `jmp intr_return` | ESP = T-0x38 | 共通の出口へ (§2.7)。`call` ではないので何も積まない |

- ロックを SAVE_ALL の**後**に取るのは、`kernel_lock` が C の関数で、EAX・ECX・EDX を壊してよい約束 (cdecl) だからである。
  積み終えた後なら、C の関数がどのレジスタを壊しても構わない。出口の RESTORE_ALL はフレームから読み直す
- カーネルに入った時点で IF = 0 なので、ロックを待つ間も、ハンドラの実行中も、この CPU に割り込みは来ない。
  また、同じ CPU が `kernel_lock` を 2 回呼ぶこと (自分で自分を待つこと) もない

### 2.6 intr_syscall

```asm
intr_syscall:
	SAVE_ALL
	call	kernel_lock
	pushl	%esp
	call	c_intr_syscall
	addl	$4, %esp
	jmp	intr_return
```

ユーザータスクの `int $0x99` (lib.c の `call_kernel()`) がここに来る。IDT の 0x99 だけは DPL 3 のゲートで、Ring 3 から `int` で呼べる。
違うのは、C の関数にフレームのアドレスを引数として渡すことである。

```
 T-0x38: ES ... (フレーム)                   ← regs
 T-0x3C: T-0x38  (pushl %esp で積んだ値)     ← c_intr_syscall の引数 1
 T-0x40: 戻りアドレス (call が積む)          ◀ ESP (c_intr_syscall に入った直後)
```

- `pushl %esp` は、push する**前**の ESP の値を積む (Intel の仕様)。SAVE_ALL の直後なので、
  その値はフレームの先頭 T-0x38 であり、`struct pt_regs *regs` になる
- cdecl では引数を呼ぶ側が片付ける。`addl $4, %esp` で引数を捨て、ESP = T-0x38 に戻してから出口へ進む
- 機能コードと引数は EAX と EBX〜EDI でカーネルに届き、SAVE_ALL がそれをフレームに積んでいる。
  C の側はフレームから読むので、ユーザースタックを読む必要がない ([05-interrupt.md §9.2](05-interrupt.md#92-レジスタの約束))

### 2.7 intr_return: タスクの切り替え

```asm
intr_return:
	pushl	%esp
	call	switch_task
	movl	%eax, %esp
```

すべての IRQ とシステムコールが通る共通の出口で、タスクの切り替えが起きる唯一の場所である。
入ってきたとき ESP = T-0x38 (入ってきたタスク A のフレーム) である。

| 命令 | スタックとレジスタ |
|---|---|
| `pushl %esp` | T-0x3C に A のフレームのアドレス (T-0x38) を積む。`switch_task(frame)` の引数になる |
| `call switch_task` | T-0x40 に戻りアドレス。`switch_task()` (§4.3) が、再開するフレームのアドレスを EAX で返す |
| `movl %eax, %esp` | ESP = 再開するタスク B のフレーム (B の T-0x38)。切り替えないときは A のフレームのまま |

- `movl %eax, %esp` がコンテキストスイッチそのものである。この 1 命令で、以降の pop はすべて B のカーネルスタックから読む
- `switch_task` に積んだ引数と戻りアドレス (A の T-0x3C と T-0x40) は片付けない。ESP を入れ替えたので、
  それらは A のフレームより下にある「使われていない場所」になり、次に A がカーネルに入ったとき上書きされる
- A のフレームは A のスタックに残り、`switch_task()` がそのアドレスを `tsk[A].kern_esp` に書いておく。
  いつか A が選ばれると、別のタスクの出口で同じ `movl` によって A のフレームに戻ってくる
- `intr_return` と次の `intr_resume` には `.globl` がない。intr.s の中からしか飛んでこないからである。
  図は [05-interrupt.md §11.1](05-interrupt.md#111-仕組み)

### 2.8 intr_resume

```asm
intr_resume:
	call	kernel_unlock
	RESTORE_ALL
	iret
```

`intr_return` からそのまま続く後半で、`start_task` (§2.9) もここへ飛んでくる。入ってきたとき ESP = B の T-0x38 である。

| 命令 | スタックとレジスタ |
|---|---|
| `call kernel_unlock` | B の T-0x3C に戻りアドレス。フレームより下なので何も壊さない。カーネルロックを放す |
| `RESTORE_ALL` | ES〜EAX を取り出す。ESP = B の T-0x14 |
| `iret` | EIP、CS、EFLAGS を取り出す。CS の RPL が 3 なので、続けて ESP、SS も取り出す。Ring 3 の B が、止まった場所から動き出す |

- ロックを放すのは、カーネルの仕事の一番最後である。`switch_task()` が B を選ぶところまで、カーネルデータ (`tsk[]`、`switch_request[]`) を
  読み書きする処理はすべてロックの中で済んでいる。放した後に残るのは、B のフレームからレジスタを取り出すことだけである ([11-smp.md](11-smp.md))
- ESP はすでに B のフレームの上にあり、`call` が積む戻りアドレスはフレームより下の空いた場所に入る。
  A のフレームも B のフレームも、そのタスクが載っている CPU (この CPU) 以外は触らないので、ロックを放した後にもう一方の CPU に書き換えられることはない
- `iret` が取り出す EFLAGS は IF = 1 なので、ここで初めてこの CPU に割り込みが届くようになる
- `iret` の後、カーネルスタックは空になる (ESP は B のユーザースタック)。次に B が割り込まれると、CPU は
  TSS の `esp0` = B の T からまた同じ位置にフレームを作る

### 2.9 start_task

```asm
start_task:
	movl	4(%esp), %esp
	jmp	intr_resume
```

`run_first_task()` (§4.4) が C から `start_task(frame)` として呼び、各 CPU で最初のタスクに入る。

```
 呼ばれた直後 (ESP は main() / ap_main() の起動時のスタック、0x7A0000 / 0x770000 の少し下):
   ESP+4: frame   最初のタスクのフレーム (proc_setup() が作ったもの、T-0x38)
   ESP+0: 戻りアドレス (run_first_task の中。使われない)
 movl 4(%esp), %esp の後:
   ESP = T-0x38   最初のタスクのカーネルスタック
```

ESP に `frame` を入れると、スタックの形は「タスクが入口で割り込まれて、これから戻るところ」と同じになる。
あとは `intr_resume` がロックを放し、RESTORE_ALL + `iret` で Ring 3 のタスクの先頭へ入る。
CPU には「Ring 3 へジャンプする」命令がないので、この形にする ([05-interrupt.md §10](05-interrupt.md#10-ring-3-への入り方))。
起動時のスタックには二度と戻らない。

### 2.10 intr_gp / intr_pf

```asm
intr_gp:
	pushl	%esp
	pushl	$13
	call	c_intr_fault

intr_pf:
	pushl	%esp
	pushl	$14
	call	c_intr_fault
```

#GP (ベクタ 13) と #PF (ベクタ 14) の受け口である。どちらも CPU がエラーコードを積むので、入った時点のスタックは次のとおり。

```
 T-0x04: SS       ┐ Ring 3 で起きたときだけ
 T-0x08: ESP      ┘
 T-0x0C: EFLAGS
 T-0x10: CS
 T-0x14: EIP      原因の命令
 T-0x18: エラーコード             ◀ ESP (入口)
 T-0x1C: T-0x18   (pushl %esp)    → c_intr_fault の引数 2 frame
 T-0x20: 13 / 14  (pushl $13/$14) → 引数 1 vector
 T-0x24: 戻りアドレス              ◀ ESP (c_intr_fault に入った直後)
```

- `c_intr_fault(vector, frame)` は cdecl なので、引数は右 (frame) から積む。frame はエラーコードのアドレスなので、
  C からは `frame[0]` = エラーコード、`frame[1]` = EIP、`frame[2]` = CS と読める (§3.6)
- 表示して止まるだけで戻らないので、SAVE_ALL / RESTORE_ALL もカーネルロックもない。
  `call` の後に命令がないのも同じ理由である (`intr_gp` から戻ってしまうと `intr_pf` に落ちていくが、戻らないので起きない)
- カーネルのバグで Ring 0 のときに起きた場合、CPU はスタックを切り替えず、SS と ESP も積まない。
  そのときは上の図の T ではなく、そのときの ESP の下に EFLAGS から積まれる。`frame[0]`〜`frame[2]` の意味は変わらない

### 2.11 intr_unexpected

```asm
intr_unexpected:
	call	c_intr_unexpected
```

IDT の残りすべてのベクタ (例外 0〜31 のうち 13 と 14 以外、使っていない IRQ、Local APIC の spurious 割り込み 0xFF) がここを指す。
CPU はベクタ番号を積まないので、どのベクタで来たかは分からない。エラーコードを積む例外 (#DF など) とそうでないものでスタックの形も違うが、
`c_intr_unexpected()` は何も読まずに止まるので、それで困らない。

---

## 3. C のハンドラ (interrupt.c 後半)

### 3.1 宣言

```c
ER_UINT syscall_dispatch(FN fncd, VP_INT a1, VP_INT a2, VP_INT a3,
			 VP_INT a4, VP_INT a5);

void intr_irq0(void);
	...
void intr_unexpected(void);
```

`syscall_dispatch()` は kernel/syscall.c の関数で ([10-code-ipc.md](10-code-ipc.md))、`c_intr_syscall()` だけが使うのでここで宣言する。
`intr_irq0` から `intr_unexpected` までの 7 つ (§2.5〜§2.11 の順) は intr.s のラベルである。C からは呼ばないが、`idt_init()` がそのアドレスを IDT に書くために、関数として宣言しておく。

### 3.2 c_intr_irq0 と timer_ticks

```c
volatile unsigned long timer_ticks;

void
c_intr_irq0(void)
{
	timer_ticks++;
	sched_tick();

	video_write_dec_at(2, 16, timer_ticks, 10, 0x07);

	outb(PIC_MASTER_CMD, PIC_EOI);
}
```

PIT の IRQ 0 (1/60 秒ごと) で `intr_irq0` から呼ばれる。PIC は IRQ を CPU 0 にしか配らないので、この関数も CPU 0 だけで動く。

- `timer_ticks` は起動からの IRQ 0 の回数である (.bss なので 0 から始まる)。GDB で見るための変数で、カーネルの動作には使わない
- `sched_tick()` (kernel/sched.c、[09-code-kernel.md](09-code-kernel.md)) が `dly_tsk` で待っているタスクの残りティックを 1 減らし、
  0 になったタスクを `make_ready()` で実行可能にする。そのタスクが CPU 1 のものでも、`switch_request[]` は両方の CPU に立つ
- `video_write_dec_at(2, 16, ...)` は、デモの画面の「Timer tick =」の行 (0 から数えて行 2、列 16 から 10 桁の右詰め、属性 0x07 = 黒地に明るい灰色) に
  ティック数を書く。ラベルはデモのタスク (user.c) が描くが、数字は v0.0.1 と同じく毎ティック変わるようにここで書く
- 最後にマスタ PIC のコマンドポート 0x20 へ EOI (0x20) を書く。これを送るまで PIC は次の IRQ 0 を渡さない
  ([05-interrupt.md §4.2](05-interrupt.md#42-eoi))。EOI を送っても、IF = 0 なので次の IRQ は `iret` の後まで届かない

### 3.3 c_intr_irq1

```c
void
c_intr_irq1(void)
{
	key_intr();
	outb(PIC_MASTER_CMD, PIC_EOI);
}
```

キーボードの IRQ 1 で `intr_irq1` から呼ばれる (CPU 0 だけ)。スキャンコードの読み出しと文字への変換は
`key_intr()` (keyboard.c、[12-code-smp.md](12-code-smp.md)) がする。ここは EOI を送るだけである。
`key_intr()` が待っている Task 4 を起こすと、出口の `switch_task()` でタスクが切り替わる (CPU 1 の Task 4 なら、CPU 1 の次の APIC タイマー割り込みで)。

### 3.4 c_intr_syscall

```c
void
c_intr_syscall(struct pt_regs *regs)
{
	regs->eax = syscall_dispatch(regs->eax, regs->ebx, regs->ecx,
				     regs->edx, regs->esi, regs->edi);
}
```

`intr_syscall` が積んだ引数 `regs` (= フレームの先頭、§2.6) からユーザーのレジスタを読み、`syscall_dispatch()` に渡す。

- `regs->eax` は機能コード (`TFN_*`、負の数)、`regs->ebx`〜`regs->edi` は引数 1〜5 である。
  どのレジスタが何番目の引数かは lib.c の `call_kernel()` との約束で決まる ([05-interrupt.md §9.2](05-interrupt.md#92-レジスタの約束))
- 戻り値は、同じフレームの `eax` の位置 (T-0x18) に書く。`RESTORE_ALL` の `popl %eax` がそれをユーザーの EAX に入れ、
  `call_kernel()` の `"=a"(ret)` が受け取る。EBX〜EDI は書き換えないので、ユーザーには呼ぶ前と同じ値が戻る
- `rcv_dtq()` のように待ちに入るサービスでも、`sys_rcv_dtq()` はその場で `E_OK` を返し、ここで書かれる。
  このカーネルの待ちはタイムアウトも強制解除もなく、すべて正常に終わるので、タスクが再開したときに返す値もこの `E_OK` のままでよい。
  後から戻り値を書き直す処理はない (`make_wait()` のコメント、[09-code-kernel.md](09-code-kernel.md)、[05-interrupt.md](05-interrupt.md))

### 3.5 halt_forever

```c
static void
halt_forever(void)
{
	for (;;)
		__asm__ volatile ("cli; hlt");
}
```

この CPU を止める。`hlt` は次の割り込みまで CPU を休ませる命令で、`cli` で IF = 0 にしておけば通常の割り込みでは起きない。
ただし NMI などでは起きることがあるので、ループで何度でも `hlt` に戻す。止まるのはこの CPU だけで、もう一方の CPU は動き続ける。

### 3.6 c_intr_fault

```c
void
c_intr_fault(unsigned long vector, unsigned long *frame)
{
	unsigned long	cr2;

	if (vector == 13) {
		printk("\n#GP error=%x eip=%x cs=%x\n",
			frame[0], frame[1], frame[2]);
	} else {
		__asm__ volatile ("movl %%cr2, %0" : "=r"(cr2));
		printk("\n#PF address=%x error=%x eip=%x cs=%x\n",
			cr2, frame[0], frame[1], frame[2]);
	}
	halt_forever();
}
```

`intr_gp` / `intr_pf` (§2.10) から、ベクタ番号とエラーコードのアドレスを受け取る。

- #PF のときは、CPU が原因のアドレスを CR2 に入れている。CR2 は C から読めないので、インラインアセンブラの `movl %cr2` で読む
- `cs` を見ると、どちらの Ring で起きたかがわかる (0x1b なら Ring 3 のタスク、0x8 ならカーネル)。表示例とエラーコードの読み方は
  [05-interrupt.md §7](05-interrupt.md#7-例外)
- 受け口は SAVE_ALL を通らないので、DS と ES はユーザーの 0x23 のままで `printk` を実行する。§2.3 のとおり 0x23 もベース 0 の
  フラットなセグメントなので、カーネルのデータと VGA のメモリを問題なく読み書きできる
- カーネルロックは取らない。Ring 3 で起きた例外ならこの CPU はロックを持っていないので、もう一方の CPU は動き続ける。
  カーネルの中 (ロックを持った状態) で起きた場合はロックが放されないので、もう一方の CPU も次にカーネルに入るところで
  `kernel_lock` を待ち続けて止まる

### 3.7 c_intr_unexpected

```c
void
c_intr_unexpected(void)
{
	printk("\nunexpected interrupt or exception\n");
	halt_forever();
}
```

`intr_unexpected` (§2.11) から呼ばれ、メッセージを出して止まる。IDT の全 256 個をまずこの受け口で埋めてあるので
([05-interrupt.md §3](05-interrupt.md#3-idt))、想定していない割り込みが来ても、知らない番地へ飛んで暴走することはない。

---

## 4. タスクのスタックと切り替え (proc.c, proc.h)

### 4.1 2 本のスタック

```c
#define STACK_WORDS	1024

void start_task(struct pt_regs *frame);

static unsigned long kernel_stack[MAX_TSKID + 1][STACK_WORDS];
static unsigned long user_stack[MAX_TSKID + 1][STACK_WORDS]
	__attribute__((section(".bss.user_stack")));

static unsigned long
kernel_stack_top(ID tskid)
{
	return (unsigned long)&kernel_stack[tskid][STACK_WORDS];
}
```

タスクは 1 つごとに、Ring 3 で使うユーザースタックと、割り込まれたときに CPU と SAVE_ALL が使うカーネルスタックを持つ。

- `STACK_WORDS` = 1024 ワード = 4 KB は決め打ちの値である。カーネルの中で最も深い呼び出しでもフレーム 56 バイトと数段の C 関数で足りると見込み、
  デモのタスクも大きな局所変数を持たない。あふれても検出する仕組みはない
- 配列の 1 次元目は `MAX_TSKID + 1` = 17 で、添字をタスク ID (1〜16) にそのまま使う。添字 0 は使わない。
  どちらの配列も 17 × 4 KB = 68 KB (0x11000) である
- `kernel_stack[]` は普通の .bss (カーネルのページ) に置く。Ring 3 から触れると、他のタスクの保存フレームを書き換えられてしまうからである
- `user_stack[]` は Ring 3 から触れる必要があるので、セクション名 `.bss.user_stack` を付け、kernel.ld がユーザーのページ
  (`__user_start`〜`__user_end`) に置く ([03-boot.md §5](03-boot.md#5-メモリマップ)、[04-code-boot.md](04-code-boot.md))。名前が `.bss.` で始まるので、
  中身のないセクションとして扱われ、カーネルのイメージを大きくしない
- `kernel_stack_top(tskid)` は「配列のひとつ先」のアドレス、つまりスタックの一番上 T を返す。スタックは最初の push で T-4 から使われる。
  C では配列の終わりの次のアドレスを作ることは許されている (そこを読み書きしなければよい)
- `start_task` は intr.s のラベル (§2.9) で、`run_first_task()` から呼ぶためにここで宣言する

### 4.2 proc_setup: 最初のフレーム

```c
void
proc_setup(ID tskid, const T_CTSK *pk_ctsk)
{
	struct pt_regs	*frame = (struct pt_regs *)kernel_stack_top(tskid) - 1;
	unsigned long	*usp;

	if (pk_ctsk->stk != NULL)
		usp = (unsigned long *)((char *)pk_ctsk->stk + pk_ctsk->stksz);
	else
		usp = &user_stack[tskid][STACK_WORDS];
	usp--;
	*usp = pk_ctsk->exinf;
	usp--;
	*usp = 0;
```

`sys_cre_tsk()` (kernel/sys_tsk.c、[09-code-kernel.md](09-code-kernel.md)) が、タスクを生成するたびに呼ぶ。新しいタスクが
「入口の命令で割り込まれて、カーネルに入っている」ように見える状態を作り、`switch_task()` や `start_task` が普通のタスクと同じ手順で始められるようにする。
呼ばれるのはカーネルの中 (ロックを持った状態) である。

- `frame` は T から `struct pt_regs` 1 個分 (0x38 バイト) 下、つまり T-0x38 である。ポインタから 1 を引くと
  構造体 1 個分のバイト数だけ下がる。この位置は、タスクが Ring 3 で割り込まれたときに CPU と SAVE_ALL がフレームを作る位置と同じである
- ユーザースタックは、`T_CTSK` の `stk` が指定されていればそれを使い、`NULL` なら `user_stack[tskid]` を使う。
  デモのタスクはすべて `stk = NULL` で生成する。`stk` を指定する場合、その領域がユーザーのページにあるかは確かめない
- ユーザースタックには、上から引数 `exinf` と戻りアドレス 0 を積む。C の関数が `call` された直後と同じ形 (`[ESP]` = 戻りアドレス、
  `[ESP+4]` = 第 1 引数) なので、タスクの関数 `void task(VP_INT exinf)` は普通に引数を読める
- 戻りアドレス 0 は「戻ってはいけない」の印である。`ext_tsk` は実装していない。戻るとページ 0 (割り当てていない) から命令を読もうとして
  #PF になり、カーネルは表示して止まる ([05-interrupt.md §7](05-interrupt.md#7-例外))

```c
	frame->es = SEL_UDATA;
	frame->ds = SEL_UDATA;
	frame->edi = 0;
	...
	frame->eax = 0;
	frame->eip = (unsigned long)pk_ctsk->task;
	frame->cs = SEL_UCODE;
	frame->eflags = 0x202;
	frame->esp = (unsigned long)usp;
	frame->ss = SEL_UDATA;

	tsk[tskid].kern_esp = (unsigned long)frame;
}
```

| フィールド | 値 | 意味 |
|---|---|---|
| `es` `ds` `ss` | `SEL_UDATA` = 0x23 | ユーザーのデータセレクタ (GDT の 0x20 に RPL 3) |
| `cs` | `SEL_UCODE` = 0x1B | ユーザーのコードセレクタ。RPL が 3 なので `iret` が Ring 3 へ移り、`esp` / `ss` も取り出す |
| `eip` | `pk_ctsk->task` | タスクの関数の先頭 |
| `esp` | `usp` | 上で戻りアドレスと `exinf` を積んだユーザースタック |
| `eflags` | 0x202 | ビット 9 (IF) = 1 で割り込みを受ける。ビット 1 は CPU の仕様で常に 1。IOPL (ビット 12〜13) = 0 なので Ring 3 の `cli` や `in` / `out` は #GP |
| 汎用レジスタ | 0 | タスクは C の関数として始まるので、何が入っていてもよい。0 にしておくと GDB で見たときに分かりやすい |

最後に、フレームのアドレスを `tsk[tskid].kern_esp` に書く。これで、スケジューラがこのタスクを選んだとき、`switch_task()` が
このフレームを返せる。図は [05-interrupt.md §10](05-interrupt.md#10-ring-3-への入り方)。

### 4.3 switch_task

```c
struct pt_regs *
switch_task(struct pt_regs *frame)
{
	int	cpu = cpu_id();
	ID	old = run_tskid[cpu];
	ID	new;

	if (!switch_request[cpu])
		return frame;
	switch_request[cpu] = 0;

	tsk[old].kern_esp = (unsigned long)frame;
	new = schedule(cpu);

	tss_set_esp0(cpu, kernel_stack_top(new));
	return (struct pt_regs *)tsk[new].kern_esp;
}
```

`intr_return` (§2.7) から、すべての IRQ とシステムコールの出口で呼ばれる。引数 `frame` はカーネルに入ってきたタスク (`old`) のフレーム、
戻り値は再開するフレームである。呼ばれるときはカーネルロックを持っている。

1. `cpu_id()` (smp.c) で自分の CPU 番号を得て、`run_tskid[cpu]` から実行中のタスク `old` を得る
2. `switch_request[cpu]` が 0 なら、タスクの状態は何も変わっていないので `frame` をそのまま返す。状態を変えなかった割り込みはここで終わる
3. 要求を 0 に戻し、`old` のフレームの場所を `tsk[old].kern_esp` に書く。`old` が選ばれなかったとき、後でここから再開するためである
4. `schedule(cpu)` ([09-code-kernel.md](09-code-kernel.md)) がこの CPU で動かすタスク `new` を選び、`TTS_RUN` にして `run_tskid[cpu]` に書く。
   `new` が `old` と同じこともある (例: `psnd_dtq` で同じ優先度のタスクを起こしたとき)。そのときは `frame` と同じアドレスが返る
5. TSS の `esp0` を `new` のカーネルスタックの一番上にする。`new` が次に Ring 3 で割り込まれたとき、CPU が `new` のスタックを使うためである
6. `new` のフレームのアドレスを返す。`intr_return` がそれを ESP に入れる

どのタスクのフレームも必ず自分の T-0x38 にできる (割り込みは常に Ring 3 で受け、入れ子にならない) ので、
実際には `kern_esp` の値はタスクごとに一定である (例: いまのビルドでは `kernel_stack[]` が 0x17920 から始まるので、Task 1 の `kern_esp` は
常に `kernel_stack_top(1)` - 0x38 = 0x19920 - 0x38 = 0x198E8。GDB での見方は [14-debug.md](14-debug.md))。それでも場所を記録して使うのは、「フレームがどこにあるか」を
コードから追えるようにするためであり、入れ子の割り込みなどでフレームの位置が変わる設計にしても同じ手順で動くからである。

### 4.4 run_first_task と proc.h

```c
void
run_first_task(int cpu)
{
	ID	first = schedule(cpu);

	tss_set_esp0(cpu, kernel_stack_top(first));
	start_task((struct pt_regs *)tsk[first].kern_esp);
}
```

```c
void run_first_task(int cpu);
```

proc.h が宣言するのはこの関数だけで、`main()` (CPU 0) と `ap_main()` (CPU 1) が最後に呼ぶ ([06-code-init.md](06-code-init.md))。
呼ぶ時点で、呼び出し元は起動時のタスク (CPU 0 は Task 1 と 5、CPU 1 は Task 2 と 6) を生成し終え、カーネルロックを持っている。

- `schedule(cpu)` の時点では `run_tskid[cpu]` は 0 (.bss) で、`tsk[0]` は使われていないので `TTS_RUN` ではない。そのため「実行中のタスクを
  いったん `TTS_RDY` に戻す」処理は何もせず、この CPU の `TTS_RDY` のタスクから選ぶ。CPU 0 では Task 1 (優先度 15) が
  アイドルの Task 5 (16) に勝ち、CPU 1 では Task 2 が選ばれる
- `switch_task()` と同じく、`esp0` を選んだタスクのスタックに合わせてから `start_task` (§2.9) に渡す。`start_task` は戻らないので、
  この関数も戻らない。ロックは `start_task` → `intr_resume` で放される
- `make_ready()` が立てた `switch_request[cpu]` はここでは 0 に戻さない。そのため、最初の割り込みの出口で一度 `schedule()` が呼ばれるが、
  同じタスクが選ばれるだけである

---

## 5. 通しで見る: Task 3 の rcv_dtq から Task 1 へ

CPU 0 で Task 3 が `rcv_dtq(3, &data)` を呼んで待ちに入り、Task 1 に切り替わるまでを、ここまでの節をつないで追う。
T3、T1 はそれぞれ Task 3、Task 1 のカーネルスタックの一番上である。データキュー 3 は空で、Task 1 は
データキュー 4 を待っていたが、直前の Task 3 の `psnd_dtq(4, data)` で文字を受け取り、すでに `TTS_RDY` になっているとする
(デモのリレーの 1 場面。[05-interrupt.md §11.2](05-interrupt.md#112-いつ切り替えるか))。

| 段階 | 実行するもの | ESP | 状態 |
|---|---|---|---|
| 1 | Task 3: `call_kernel()` の `int $0x99` | Task 3 のユーザースタック | EAX = `TFN_RCV_DTQ` |
| 2 | CPU (§2.2) | T3-0x14 | TSS の `esp0` = T3 から 5 ワードを積んだ |
| 3 | `SAVE_ALL` (§2.3) | T3-0x38 | Task 3 のフレームが完成 |
| 4 | `kernel_lock`、`c_intr_syscall(regs)` (§3.4) | T3-0x40 まで使って T3-0x38 に戻る | `sys_rcv_dtq()` → `make_wait(3, ...)`。`switch_request[0]` = 1。フレームの `eax` = `E_OK` |
| 5 | `switch_task(T3-0x38)` (§4.3) | T3-0x40 まで使う | `tsk[3].kern_esp` = T3-0x38、`schedule(0)` が Task 1 を選ぶ、`esp0` = T1。T1-0x38 を返す |
| 6 | `movl %eax, %esp` (§2.7) | T1-0x38 | ここから Task 1 のスタック |
| 7 | `kernel_unlock` (§2.8) | T1-0x3C を一時的に使う | ロックを放す |
| 8 | `RESTORE_ALL`、`iret` | Task 1 のユーザースタック | Task 1 が、前回の `int $0x99` (`rcv_dtq(4, &data)`) の次の命令から動き出す。EAX は Task 1 のフレームに書かれていた `E_OK` |

Task 3 のフレームは T3-0x38 に残り、CPU 1 の Task 2 が `psnd_dtq(3, data)` で次の文字を送った後の、CPU 0 のどこかの出口で、段階 6 と同じ `movl` によって再開される。
そのとき Task 3 の EAX には、段階 4 で書いた `E_OK` が入っている。

---

## 関連ドキュメント

- [05-interrupt.md](05-interrupt.md) — 割り込み・例外・システムコール・コンテキストスイッチの仕組み
- [08-kernel.md](08-kernel.md) — `schedule()` の選び方、待ちと戻り値
- [11-smp.md](11-smp.md) — カーネルロック、APIC タイマー
- [14-debug.md](14-debug.md) — 保存したフレームを GDB で見る

---

[← 6. コードを読む: main() と初期化](06-code-init.md) ・ [目次](00-guide.md) ・ [8. カーネル: タスクとスケジューラ →](08-kernel.md)
