# コードを読む 6: 2 つ目の CPU とキーボード

CPU ごとの Local APIC の使い方、CPU 1 の起こし方、両 CPU が共有するカーネルロック、キーボードの割り込み処理を、関数ごとに読む。
仕組みの全体像は [smp.md](smp.md) と [interrupt.md §12](interrupt.md#12-キーボード-irq-1) にある。

| ファイル | 行数 | 役割 |
|---|---:|---|
| `i386/smp.h` | 17 | APIC タイマーのベクタと、smp.c の関数の宣言 |
| `i386/smp.c` | 163 | Local APIC (CPU 番号、有効化、タイマー、EOI)、CPU 1 の起動、カーネルロック |
| `i386/keyboard.c` | 95 | スキャンコード → 文字 → データキュー、Ctrl+C でリセット |

節の順番は、CPU 0 の `main()` がこれらを使う順 (`lapic_init()` → `apic_timer_init()` → `kernel_lock()` → `smp_start_ap()`) に合わせ、
最後にキーボードを読む。

---

## 1. smp.h

```c
#define VECT_APIC_TIMER	0x9a

void lapic_init(void);
void apic_timer_init(void);
void smp_start_ap(void);
void kernel_lock(void);
void kernel_unlock(void);
```

`VECT_APIC_TIMER` は APIC タイマーの割り込みベクタで、両方の CPU で同じ値を使う。32 以上の空いているベクタなら何でもよく、
0x9A は v0.0.1 から引き継いだ決め打ちの値である。`idt_init()` がこのベクタに `intr_apic_timer` を登録する ([code-init.md](code-init.md))。

ここにない smp.c の関数が 2 つある。`cpu_id()` はカーネル (kernel/*.c) からも使うので `kernel/kernel.h` で宣言し、
`c_intr_apic_timer()` は intr.s からしか呼ばないのでどこでも宣言しない。

---

## 2. Local APIC の基本

### 2.1 レジスタと定数

```c
#define LAPIC_BASE	0xfee00000
#define LAPIC_ID	0x020
#define LAPIC_EOI	0x0b0
#define LAPIC_SVR	0x0f0
#define LAPIC_ICR_LOW	0x300
#define LAPIC_LVT_TIMER	0x320
#define LAPIC_TIMER_INIT 0x380
#define LAPIC_TIMER_DIV	0x3e0

#define SVR_ENABLE	0x100
```

Local APIC は CPU ごとに 1 つある割り込みコントローラで、レジスタは物理アドレス 0xFEE00000 からの 4 KB に並んでいる
([smp.md §2](smp.md#2-local-apic))。0xFEE00000 は Intel が決めた電源投入時の既定のアドレスで、このカーネルは場所を変えない。
オフセットはすべて Intel SDM Vol.3 の 10.4 節の値で、各レジスタは 16 バイト境界に置かれた 32 ビットの値である。

| 定数 | オフセット | このカーネルでの使い方 |
|---|---|---|
| `LAPIC_ID` | 0x020 | ビット 24〜31 の APIC ID を `cpu_id()` が読む (§2.3) |
| `LAPIC_EOI` | 0x0B0 | 0 を書いて APIC タイマーの割り込みの完了を伝える (§3.2) |
| `LAPIC_SVR` | 0x0F0 | `SVR_ENABLE` (ビット 8) で APIC を有効にする (§2.4) |
| `LAPIC_ICR_LOW` | 0x300 | 書くと他の CPU にメッセージ (IPI) を送る (§5.2) |
| `LAPIC_LVT_TIMER` / `LAPIC_TIMER_INIT` / `LAPIC_TIMER_DIV` | 0x320 / 0x380 / 0x3E0 | APIC タイマーのモードとベクタ、初期値、分周 (§3.1) |

0xFEE00000 のページは page.c が「キャッシュしない」設定で対応付けている ([code-init.md](code-init.md))。
APIC のレジスタへの読み書きはメモリではなく APIC への命令なので、キャッシュに溜められては困るからである。

### 2.2 lapic_reg

```c
static volatile unsigned long *
lapic_reg(unsigned long offset)
{
	return (volatile unsigned long *)(LAPIC_BASE + offset);
}
```

オフセットからレジスタのアドレスを作る。戻り値を `volatile` のポインタにしているので、`*lapic_reg(X) = v;` と書くたびに
コンパイラは必ずその番地に 32 ビットの書き込みを出す。同じ値を 2 回書く ICR (§5.2) でも、2 回目が省かれることはない。

### 2.3 cpu_id

```c
int
cpu_id(void)
{
	return *lapic_reg(LAPIC_ID) >> 24;
}
```

この命令を実行している CPU の番号を返す。0xFEE00000 はどの CPU から見ても同じアドレスだが、各 CPU には自分の Local APIC が見えるので、
同じコードが CPU 0 では 0、CPU 1 では 1 を返す ([smp.md §2.1](smp.md#21-自分はどの-cpu-か))。

- QEMU は APIC ID を 0、1 と振るので、ID をそのまま `run_tskid[]`、`switch_request[]`、`tss[]` の添字に使える。
  実機では ID が 0、1 と並ぶとは限らない (このカーネルはそれを想定していない)
- 呼び出し元は 3 つある: `switch_task()` (i386/proc.c)、`sys_cre_tsk()` (kernel/sys_tsk.c、タスクを生成した CPU を `tsk[].cpu` に記録)、
  `running_task()` (kernel/sched.c、サービスを呼んだタスクを `run_tskid[cpu_id()]` で得る)。毎回 APIC を読むので、CPU 番号を変数にしまっておく必要はない

### 2.4 lapic_init

```c
#define VECT_SPURIOUS	0xff

void
lapic_init(void)
{
	*lapic_reg(LAPIC_SVR) = SVR_ENABLE | VECT_SPURIOUS;
}
```

`main()` (CPU 0) と `ap_main()` (CPU 1) が、それぞれ自分の Local APIC に対して呼ぶ。SVR に 0x1FF を書く。

- 電源投入後の Local APIC は、ソフトウェアから無効 (SVR のビット 8 = 0) になっている。無効の間、LVT (タイマーなど) のマスクは
  外せないので、`apic_timer_init()` より前に呼ぶ必要がある
- SVR の下位 8 ビットは spurious 割り込みのベクタである。spurious 割り込みは、APIC が割り込みを渡そうとして取り消したときに出る「空の」割り込みで、
  値は必ず何か書く必要がある。0xFF にするのは、古い CPU では下位 4 ビットが 1111 に固定されているからである
- IDT の 0xFF には専用の受け口がなく、`intr_unexpected` になる ([code-entry.md](code-entry.md))。spurious 割り込みが来ると、その CPU は表示して止まる

---

## 3. APIC タイマー

### 3.1 apic_timer_init

```c
#define TIMER_DIV_16	0x03
#define TIMER_PERIODIC	0x20000
#define TIMER_COUNT	0x80000

void
apic_timer_init(void)
{
	*lapic_reg(LAPIC_TIMER_DIV) = TIMER_DIV_16;
	*lapic_reg(LAPIC_LVT_TIMER) = TIMER_PERIODIC | VECT_APIC_TIMER;
	*lapic_reg(LAPIC_TIMER_INIT) = TIMER_COUNT;
}
```

この CPU の APIC タイマーを、約 8.4 ms ごとに `VECT_APIC_TIMER` (0x9A) の割り込みを入れる周期モードで動かす。`main()` と `ap_main()` が呼ぶ。
APIC タイマーが必要な理由 (CPU 1 には PIC の割り込みが来ない) は [smp.md §4.1](smp.md#41-なぜ必要か)。

| 書く値 | 意味 | 根拠 |
|---|---|---|
| Divide Config = 0x03 | バスクロックを 16 分周して数える | 0x03 は SDM の符号化で「÷16」。v0.0.1 の値 |
| LVT Timer = 0x20000 \| 0x9A | ビット 17〜18 = 01 (周期モード)、ビット 16 (マスク) = 0、ベクタ 0x9A | 周期モードは 0 になると初期値に戻って数え直す |
| Initial Count = 0x80000 | 初期値 524,288。書いた時点で数え始める | v0.0.1 の値 |

周期は、QEMU の APIC のバスクロックが 1 GHz (1 ns) なので、0x80000 × 16 × 1 ns ≈ 8.4 ms (1 秒に約 120 回) になる
([smp.md §4.2](smp.md#42-周期))。実機ではバスクロックが違うので周期も変わるが、APIC タイマーは時間を数えないので (数えるのは PIT)、
周期がずれても動作は変わらない。初期値を最後に書くのは、モードとベクタを決めてから数え始めるためである。

この時点では IF = 0 なので、APIC タイマーが 0 になっても割り込みは CPU に入らず、Local APIC の中で保留される。
最初のタスクに入る `iret` が IF = 1 にしたところで届く。

### 3.2 c_intr_apic_timer

```c
void
c_intr_apic_timer(void)
{
	*lapic_reg(LAPIC_EOI) = 0;
}
```

`intr_apic_timer` (intr.s) から、両方の CPU で約 8.4 ms ごとに呼ばれる ([code-entry.md](code-entry.md))。EOI レジスタに 0 を書くだけである。
EOI を書かないと、Local APIC はこれ以下の優先度の割り込みを次から渡さない。

この関数自体は何もしない。大事なのは、戻った後に `intr_return` → `switch_task()` を通ることである。もう一方の CPU が
`switch_request[]` を立てていれば (例: CPU 0 のキー入力で CPU 1 の Task 4 が起きた)、この出口で `schedule()` が呼ばれる。
CPU 0 にも APIC タイマーの割り込みは来るが、PIT の割り込みもあるので、出口を通る回数が増えるだけで害はない。

---

## 4. カーネルロック

### 4.1 kernel_lk と xchg

```c
static volatile int	kernel_lk;

static int
xchg(volatile int *lock, int value)
{
	__asm__ volatile ("xchgl %0, %1"
		: "+r"(value), "+m"(*lock)
		:
		: "memory");
	return value;
}
```

`kernel_lk` はカーネルのデータ全体を守る 1 つのロックで、0 = 空き、1 = 使用中である ([smp.md §5.1](smp.md#51-1-つのロックで全部を守る))。
.bss にあるので 0 (空き) から始まる。`volatile` なので、空回りのループの中でも毎回メモリから読み直される。

`xchg(lock, value)` は、`*lock` に `value` を書き、書く前の値を返す。これを 1 つの命令 `xchgl` で行う。

- `"+r"(value)`: `value` をレジスタに入れて渡し、命令の後のレジスタの値 (= `*lock` の古い値) を `value` に戻す
- `"+m"(*lock)`: `*lock` をメモリのまま読み書きする
- `"memory"`: コンパイラに「この命令はメモリ全体に関わる」と伝える。ロックの前後で、カーネルのデータへの読み書きを
  コンパイラがロックの外へ移動させないようにするためである
- メモリを相手にする `xchgl` は、`lock` 接頭辞を付けなくても CPU がバスをロックして、読み出しと書き込みを 1 つの操作で行う。
  2 つの CPU が同時に実行しても、古い値 0 を受け取るのは一方だけである ([smp.md §5.3](smp.md#53-xchgl-によるスピンロック))

### 4.2 kernel_lock / kernel_unlock

```c
void
kernel_lock(void)
{
	while (xchg(&kernel_lk, 1) != 0)
		;
}

void
kernel_unlock(void)
{
	xchg(&kernel_lk, 0);
}
```

`kernel_lock()` は、古い値が 0 (空いていた) になるまで 1 を書き続ける。古い値が 1 なら、もう一方の CPU が持っているので、空回りで待つ。
`kernel_unlock()` は 0 を書いて放す。x86 では普通の代入でも放せるが、`xchg()` を使うと「memory」の指定とバスロックが付くので、
放す前の書き込みが必ず先に見える、という点を別に考えなくてよい。

取る場所と放す場所は決まっている。

| 場所 | 取る / 放す |
|---|---|
| `intr_irq0` / `intr_irq1` / `intr_apic_timer` / `intr_syscall` (intr.s) | SAVE_ALL の直後に取る |
| `intr_resume` (intr.s) | ESP が再開するタスクのフレームに移った後、RESTORE_ALL の直前に放す ([smp.md §5.2](smp.md#52-放すのが-restore_all-の直前である理由)) |
| `main()` / `ap_main()` (main.c) | タスクを生成する前に取る。`run_first_task()` → `start_task` → `intr_resume` で放す |
| `intr_gp` / `intr_pf` / `intr_unexpected` | 取らない (表示して止まるだけ) |

- 待つ間も IF = 0 (カーネルの中) なので、ロックを持つ CPU は割り込まれず、すぐに放す。待つ側も割り込まれない
- 同じ CPU が 2 回取ることはない。カーネルの中では割り込みが入れ子にならないからである。このロックは同じ CPU からの 2 回目を許さないので、
  もし 2 回取れば自分を待ち続けて止まる
- 画面出力もカーネルの中なので、このロックだけで足りる ([smp.md §5.4](smp.md#54-画面出力にもロックは-1-つで足りる))

---

## 5. CPU 1 を起こす

### 5.1 ICR の値と delay

```c
#define ICR_ALL_BUT_SELF 0x000c0000
#define ICR_INIT	0x00004500
#define ICR_STARTUP	0x00004600
#define SIPI_PAGE	0x03

extern int	cpu_num;

static void
delay(void)
{
	volatile int	i;

	for (i = 0; i < 1000000; i++)
		;
}
```

ICR (Interrupt Command Register) の下位 32 ビットに書く値は、次のビットを組み合わせたものである。

| ビット | 値 | 意味 |
|---|---|---|
| 18〜19 (宛先の略記) | 11 → 0x000C0000 | 自分以外の全員。CPU が 2 つなので CPU 1 のこと。宛先 (ICR の上位 32 ビット) を書かなくてよい |
| 14 (レベル) | 1 → 0x4000 | アサート |
| 8〜10 (配送モード) | 101 → 0x500 / 110 → 0x600 | INIT / STARTUP |
| 0〜7 (ベクタ) | 0x03 | STARTUP のときだけ使う。AP は物理アドレス 0x03 × 0x1000 = 0x3000 から実行を始める |

`SIPI_PAGE` = 3 は計算で決まる値である。boot.s が start.s を 0x3000 に読み込んでいるので ([code-boot.md](code-boot.md))、
0x3000 ÷ 0x1000 = 3 になる。`cpu_num` は start.s の変数で、AP かどうかの目印である。

`delay()` は、起動の手順が求める待ち時間 (INIT の後 10 ms、STARTUP の後 200 μs) のための空ループである。
`i` を `volatile` にしているので、コンパイラはループを消せない。100 万回は実測で決めた値ではなく、十分に長いと見込んだ決め打ちで、
QEMU では待たなくても動く。

### 5.2 smp_start_ap

```c
void
smp_start_ap(void)
{
	cpu_num = 1;

	*lapic_reg(LAPIC_ICR_LOW) = ICR_ALL_BUT_SELF | ICR_INIT;
	delay();
	*lapic_reg(LAPIC_ICR_LOW) = ICR_ALL_BUT_SELF | ICR_STARTUP | SIPI_PAGE;
	delay();
	*lapic_reg(LAPIC_ICR_LOW) = ICR_ALL_BUT_SELF | ICR_STARTUP | SIPI_PAGE;
	delay();
}
```

CPU 0 の `main()` が、Task 1 と 5 を生成した後、カーネルロックを持ったまま呼ぶ。手順の図は [smp.md §3.1](smp.md#31-手順)。

1. `cpu_num = 1` を、INIT を送る**前**に書く。CPU 1 は start.s の中でこの値を見て、CPU 0 の道 (.bss のクリアと `main()`) ではなく
   `ap_entry` へ分かれるからである。このビルドはコンパイラの最適化なし (-O なし) で、代入は最初の ICR への書き込みより前に出ている
2. INIT (0x000C4500) を送る。電源投入後止まっていた CPU 1 が初期化され、STARTUP を待つ状態になる
3. STARTUP (0x000C4603) を 2 回送る。2 回送るのは Intel の MultiProcessor Specification の手順で、1 回目で起きていれば 2 回目は無視される
4. 各送信の後は `delay()` で待つだけで、送信が終わったか (ICR のビット 12、Delivery Status) は確かめない

CPU 1 は 0x3000 からリアルモードで start.s を実行し、プロテクトモードに入って `ap_main()` へ進む。その先は CPU 0 と同じ仕組みで、
start.s での分岐は [code-boot.md](code-boot.md)、`ap_main()` の初期化は [code-init.md](code-init.md) で読む。
`ap_main()` はタスクを生成する前に `kernel_lock()` を呼ぶので、CPU 0 が `run_first_task(0)` でロックを放すまでそこで待つ。

---

## 6. キーボード (keyboard.c)

### 6.1 ポートとスキャンコードの定数

```c
#define KBD_DATA	0x60
#define KBD_COMMAND	0x64
#define KBD_RESET_CPU	0xfe

#define SC_RELEASE	0x80
#define SC_LSHIFT	0x2a
#define SC_RSHIFT	0x36
#define SC_CTRL		0x1d
#define SC_C		0x2e
```

PC/AT のキーボードコントローラ (i8042) は、I/O ポート 0x60 にスキャンコードを置き、ポート 0x64 でコマンドを受ける。
どちらも PC/AT の決まった番号である。コマンド 0xFE は「CPU のリセット線を一度動かす」である。

スキャンコードの値は、BIOS の初期設定 (セット 1) のものである。キーを押すと押したコード、離すとビット 7 (`SC_RELEASE`) を立てたコードが届く。
`SC_LSHIFT` 〜 `SC_C` は、それぞれ左 Shift、右 Shift、Ctrl、C キーのコードである ([interrupt.md §12.2](interrupt.md#122-スキャンコード))。

### 6.2 normal_map / shift_map

```c
#define NUM_SCAN_CODES	0x3a

static const char normal_map[NUM_SCAN_CODES] = {
	0,    0x1b, '1', '2', '3', '4', '5', '6',
	'7',  '8',  '9', '0', '-', '=', '\b', '\t',
	'q',  'w',  'e', 'r', 't', 'y', 'u', 'i',
	'o',  'p',  '[', ']', '\r', 0,  'a', 's',
	'd',  'f',  'g', 'h', 'j', 'k', 'l', ';',
	'\'', '`',  0,   '\\', 'z', 'x', 'c', 'v',
	'b',  'n',  'm', ',', '.', '/', 0,   '*',
	0,    ' '
};

static const char shift_map[NUM_SCAN_CODES] = {
	0,    0x1b, '!', '@', '#', '$', '%', '^',
	...
	0,    ' '
};
```

スキャンコードを添字にして文字を引く表で、1 行に 8 個ずつ (0x00、0x08、…、0x38 から) 並べてある。`shift_map` は Shift を押しているときの表で、
形は同じである。

- `NUM_SCAN_CODES` = 0x3A は、主要なキーの最後 (0x39 = スペース) の次である。0x3A (Caps Lock) 以上のファンクションキーなどは扱わない
- 0 は「文字にならないキー」である。0x1D (Ctrl)、0x2A / 0x36 (Shift)、0x38 (Alt) が 0 になっている
- Esc は 0x1B、Backspace は `'\b'`、Tab は `'\t'`、Enter は `'\r'` になる。0x37 はテンキーの `*` である
- `const` なので .rodata (カーネルのページ) に置かれる。読むのは Ring 0 の `key_intr()` だけである

### 6.3 状態の変数

```c
static int	shift_down;
static int	ctrl_down;

ID	key_dtq_id;
```

- `shift_down` / `ctrl_down` は、Shift / Ctrl を押している間 1 になる。キーを押したときと離したときの両方のコードを見て更新する (§6.4)
- `key_dtq_id` は文字を送るデータキューの ID である。キーボードタスク (Task 4) が起動時に拡張サービス `set_key_dtq(2)` を呼ぶと、
  カーネルの `sys_set_key_dtq()` (kernel/syscall.c、[code-ipc.md](code-ipc.md)) が 2 を書く。それまでの 0 の間、キーは捨てる。
  `static` でないのは、syscall.c から書くためと、GDB で `print key_dtq_id` と見るためである

3 つとも .bss (カーネルのページ) にあり、0 から始まる。

### 6.4 key_intr

```c
void
key_intr(void)
{
	unsigned char	code = inb(KBD_DATA);
	unsigned char	key = code & ~SC_RELEASE;
	int		pressed = !(code & SC_RELEASE);
	char		c;

	if (key == SC_LSHIFT || key == SC_RSHIFT) {
		shift_down = pressed;
		return;
	}
	if (key == SC_CTRL) {
		ctrl_down = pressed;
		return;
	}
	if (!pressed || key >= NUM_SCAN_CODES)
		return;
```

IRQ 1 のたびに、`intr_irq1` → `c_intr_irq1()` (interrupt.c、[code-entry.md](code-entry.md)) から呼ばれる。PIC は IRQ を CPU 0 にしか配らないので、
CPU 0 で、カーネルロックを持った状態で動く。全体の流れの図は [interrupt.md §12.1](interrupt.md#121-流れ)。

- 最初に必ずポート 0x60 を読む。読むまでコントローラは次のコードを出さないので、どの道で `return` してもこの読み出しは済んでいる
- `key` はビット 7 を落としたキーの番号、`pressed` は押したとき 1、離したとき 0 である
- Shift と Ctrl は、押しても離しても状態を更新して終わる
- それ以外で離したときのコードと、表の外のコードは無視する。カーソルキーなどが先に送る 0xE0 もビット 7 が立っているので、ここで捨てられる。
  続くコードが表の中にあれば普通のキーとして扱う (右 Ctrl は Ctrl、テンキーの Enter は Enter になる)

```c
	if (ctrl_down && key == SC_C) {
		video_write_at(12, 28, "  System halted.  ", 0x4f);
		outb(KBD_COMMAND, KBD_RESET_CPU);
		for (;;)
			;
	}
```

Ctrl+C のとき、画面の行 12、列 28 (0 から数える) に属性 0x4F (赤地に白) で「System halted.」を出し、キーボードコントローラに 0xFE を送って
CPU をリセットする。リセットが起きるまでは空ループで待つ。EOI もロックの解放もしないが、マシンごとリセットされるので問題ない。
`run.sh` は QEMU を `-no-reboot` 付きで起動するので、QEMU は再起動せずに終了する ([interrupt.md §12.3](interrupt.md#123-ctrlc))。
Ctrl と C 以外のキーの組み合わせでは Ctrl は無視され、普通の文字になる。

```c
	if (shift_down)
		c = shift_map[key];
	else
		c = normal_map[key];
	if (c != 0 && key_dtq_id != 0)
		sys_ipsnd_dtq(key_dtq_id, c);
}
```

Shift の状態で表を選んで文字にし、文字があって送り先が決まっていれば、`sys_ipsnd_dtq()` (kernel/sys_dtq.c、[code-ipc.md](code-ipc.md)) でデータキューに送る。

- 割り込みハンドラは待てないので、待たずに送る `ipsnd_dtq` を使う。カーネルの中なので、システムコールではなくカーネルの関数を直接呼ぶ
- Task 4 が `rcv_dtq(2)` で待っていれば、文字は Task 4 に直接渡り、`release_wait()` で Task 4 の待ちが解ける。`switch_request[]` が両方の CPU に立ち、
  CPU 1 の次の APIC タイマー割り込み (§3.2) の出口で Task 4 が動き出す
- 待っているタスクがなければ、データキューのリングバッファに入る。いっぱいなら `E_TMOUT` が返るが、戻り値は見ずにそのキーを捨てる
- 文字を画面に出すのは Task 4 であり、この関数は表示しない ([code-demo.md](code-demo.md))

---

## 関連ドキュメント

- [smp.md](smp.md) — BSP と AP、Local APIC、APIC タイマー、カーネルロックの仕組み
- [interrupt.md](interrupt.md) — IDT、PIC、キーボード割り込みの流れ
- [kernel.md](kernel.md) — データキューと待ち行列
- [debug.md](debug.md) — GDB で 2 つの CPU とキー入力を追う
- 前の章: [code-ipc.md](code-ipc.md) — 同期・通信とシステムコール
- 次の章: [code-demo.md](code-demo.md) — デモのタスク
- 関連する章: [code-boot.md](code-boot.md) (start.s の分岐)、[code-init.md](code-init.md) (`ap_main()`)、[code-entry.md](code-entry.md) (intr.s の入口と出口)
