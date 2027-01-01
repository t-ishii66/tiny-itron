# コードを読む 2: main() と初期化

start.s から呼ばれた `main()` (CPU 0) と `ap_main()` (CPU 1) が、画面・ページング・IDT・TSS・PIC・PIT を用意し、最初のタスクを作るまでを、呼ばれる順に読む。
[code-boot.md](code-boot.md) の続きで、この章の終わりで両方の CPU が最初のタスクに入る。

| ファイル | 行数 | 役割 |
|---|---:|---|
| `i386/main.c` | 98 | `main()` (CPU 0)、`ap_main()` (CPU 1)、`create_task()` |
| `i386/x86.h` | 33 | GDT のセレクタの値、`inb` / `outb` |
| `i386/video.c` / `video.h` | 202 / 19 | VGA テキスト画面への出力、`printk` |
| `i386/page.c` / `page.h` | 106 / 10 | ページテーブルの作成とページングの有効化 |
| `i386/interrupt.c` (前半) | 1〜237 行 | IDT・TSS・PIC・PIT の初期化 |

`interrupt.c` の後半 (`c_intr_irq0`、`c_intr_irq1`、`c_intr_syscall`、例外の `c_intr_fault` / `c_intr_unexpected`) は割り込みが来てから動く部分なので、[code-entry.md](code-entry.md) で読む。
`smp.c` の関数 (`lapic_init` など) は 1〜2 文の説明にとどめ、詳しくは [code-smp.md](code-smp.md) で読む。

---

## 1. main.c

### 1.1 main() の全体

```c
int
main(void)
{
	video_init();
	printk("TinyITRON/386 for PC/AT (SMP)\n");
	printk("Copyright (c) 2000-2026 by t-ishii66. All rights reserved.\n");
	printk("\n");

	paging_init();
	paging_enable();
	idt_init();
	idt_load();
	tss_init(0);
	pic_init();
	pit_init();
	irq_unmask(0);
	irq_unmask(1);
	lapic_init();
	apic_timer_init();

	kernel_lock();
	create_task(1, first_task, TMAX_TPRI - 1, 1);
	create_task(5, idle_task, TMAX_TPRI, 5);

	smp_start_ap();

	run_first_task(0);
	return 0;
}
```

start.s の `call main` から入ったときの CPU 0 の状態は次のとおりである ([code-boot.md](code-boot.md))。

```
 CS = 0x08、DS = ES = FS = GS = SS = 0x10   (32 ビット、フラットなセグメント)
 ESP = 0x7A0000                              (CPU 0 の起動時スタック)
 EFLAGS.IF = 0                               (start.s の cli のまま)
 ページング無効、.bss (__bss_start〜__bss_end) はすべて 0
```

`main()` は上から順に次のことをする。各行の説明は表の節にある。

| 行 | 何をするか | 節 |
|---|---|---|
| `video_init()`、`printk()` | 画面を消し、バナーを出す | §3 |
| `paging_init()`、`paging_enable()` | ページテーブルを作り、ページングを有効にする | §4 |
| `idt_init()`、`idt_load()` | IDT を埋め、CPU に読み込ませる | §5 |
| `tss_init(0)` | CPU 0 の TSS を作り、GDT に登録し、Task Register に読み込む | §6 |
| `pic_init()`、`pit_init()`、`irq_unmask(0 / 1)` | PIC と PIT を設定し、IRQ 0 と 1 だけを通す | §7 |
| `lapic_init()`、`apic_timer_init()` | Local APIC と APIC タイマー (smp.c) | §8 |
| `kernel_lock()`、`create_task()` × 2 | ロックを取り、Task 1 とアイドル Task 5 を作る | §9 |
| `smp_start_ap()` | CPU 1 を起こす (smp.c) | §9.3 |
| `run_first_task(0)` | 最初のタスクに入る。戻らない | §9.4 |

順番のうち必ず守るべきものは、「表を作ってから読み込む」(`paging_init` → `paging_enable`、`idt_init` → `idt_load`)、「PIC を初期化してからマスクを外す」、
「ロックを取ってからタスクを作る」、「CPU 1 を起こす前に CPU 1 が使う共有の表 (ページテーブル、IDT) を作り終える」である。
それ以外の並びは決め打ちでよい。割り込みは最初のタスクに入る `iret` まで止まっている (IF = 0) ので、PIT や APIC タイマーを先に動かし始めても、割り込みが途中で入ることはない。

### 1.2 宣言

```c
#include "../kernel/kernel.h"
#include "video.h"
#include "interrupt.h"
#include "proc.h"
#include "smp.h"
#include "page.h"

void first_task(VP_INT exinf);
void second_task(VP_INT exinf);
void idle_task(VP_INT exinf);
```

`first_task`、`second_task`、`idle_task` はデモのタスクで、`kernel/user.c` にある ([code-demo.md](code-demo.md))。
user.c のヘッダはないので、main.c が自分で宣言する。この参照があるので、ld は `libkernel.a` から `user.o` を取り込む ([code-boot.md](code-boot.md))。

---

## 2. x86.h: セレクタと inb / outb

### 2.1 セレクタ

```c
#define SEL_KCODE	0x08
#define SEL_KDATA	0x10
#define SEL_UCODE	0x1b
#define SEL_UDATA	0x23
#define SEL_TSS0	0x28
```

start.s の GDT ([boot.md §4.3](boot.md#43-gdt)) の番号 × 8 に、要求特権レベル (RPL) を足した値である。ユーザー用の 2 つは RPL 3 なので 0x18 | 3 = 0x1B、0x20 | 3 = 0x23 になる。

| マクロ | 使う場所 |
|---|---|
| `SEL_KCODE` | IDT のゲートのセレクタ (`set_gate`、§5.2) |
| `SEL_KDATA` | TSS の `ss0` (`tss_init`、§6.2) |
| `SEL_UCODE` / `SEL_UDATA` | タスクの最初のフレームの CS / DS / ES / SS (`proc_setup`、[code-entry.md](code-entry.md)) |
| `SEL_TSS0` | CPU 0 の TSS。CPU 1 は `SEL_TSS0 + 8` = 0x30 (§6.2) |

start.s にも `SEL_KCODE` / `SEL_KDATA` の `.equ` があり、GDT と合わせて 3 か所の値を手で揃えている。

### 2.2 inb / outb

```c
static inline unsigned char
inb(unsigned short port)
{
	unsigned char	val;
	__asm__ volatile ("inb %1, %0" : "=a"(val) : "Nd"(port));
	return val;
}

static inline void
outb(unsigned short port, unsigned char val)
{
	__asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}
```

x86 にはメモリとは別に 64 K の I/O ポート空間があり、PIC・PIT・キーボード・VGA の CRT コントローラはそこにつながっている。
そこに届くのは `in` / `out` 命令だけなので、C から使うために GCC のインラインアセンブリで包む。

- `"=a"(val)` / `"a"(val)`: 値は AL レジスタに置く (`in` / `out` のデータは AL に決まっている)
- `"Nd"(port)`: ポート番号が 0〜255 の定数なら即値 (N)、そうでなければ DX レジスタ (d) に置く。`in` / `out` が受け付けるのはこの 2 つの形だけである
- `volatile` は、結果を使わない `outb` でも、コンパイラに消したり並べ替えたりさせないためである
- `static inline` にしてヘッダに置くので、使う .c ごとに展開され、関数呼び出しにならない

---

## 3. 画面 (video.c)

VGA テキスト画面の形 (80 × 25 個の 16 ビットのセル、0xB8000) は [demo.md §4.1](demo.md#41-vga-テキスト画面) にある。

![VGA テキスト画面のセル](../images/jp/vga-cell.svg)

### 3.1 定数とカーソル位置

```c
#define VGA_TEXT	((volatile unsigned short *)0xb8000)
#define VGA_COLS	80
#define VGA_ROWS	25
#define ATTR_GREEN	0x02

static int cur_row;
static int cur_col;
```

- `VGA_TEXT` は物理アドレス 0xB8000 を 16 ビットのセルの配列として使うポインタである。ページングは恒等マッピング (§4) なので、ページングの前後で同じアドレスが使える。
  `volatile` は、書いた値を後で読まないので、コンパイラが書き込みを省いてしまわないための印である
- 0xB8000、80、25 はハードウェア (BIOS が設定したテキストモード 3) の決まりである。`ATTR_GREEN` (黒地に緑) は `printk` 用に選んだ色である
- `cur_row` / `cur_col` は、次に `printk` が書く位置である。画面のカーソル (点滅する下線) とは別物で、それは `video_set_cursor` (§3.5) が動かす

### 3.2 video_init

```c
void
video_init(void)
{
	int	i;
	for (i = 0; i < VGA_COLS * VGA_ROWS; i++)
		VGA_TEXT[i] = (ATTR_GREEN << 8) | ' ';
	cur_row = 0;
	cur_col = 0;
}
```

2000 個のセルすべてに「属性 0x02 の空白」を書いて画面を消し、`printk` の位置を左上に戻す。BIOS のメッセージと boot.s のバナーはここで消える。
`main()` が最初にこれを呼ぶのは、このあとの `printk` が使えるようにするためである。もう 1 か所の呼び出し元は拡張サービス `clear_screen` (kernel/syscall.c) で、Task 1 が起動直後に呼ぶので、`main()` のバナーもすぐに消える。

### 3.3 video_putc と scroll_up

```c
static void
scroll_up(void)
{
	int	i;
	for (i = 0; i < VGA_COLS * (VGA_ROWS - 1); i++)
		VGA_TEXT[i] = VGA_TEXT[i + VGA_COLS];
	for (i = 0; i < VGA_COLS; i++)
		VGA_TEXT[VGA_COLS * (VGA_ROWS - 1) + i] = (ATTR_GREEN << 8) | ' ';
}

void
video_putc(char c)
{
	if (c == '\n') {
		cur_col = 0;
		cur_row++;
	} else {
		VGA_TEXT[cur_row * VGA_COLS + cur_col] =
			(ATTR_GREEN << 8) | (unsigned char)c;
		cur_col++;
		if (cur_col == VGA_COLS) {
			cur_col = 0;
			cur_row++;
		}
	}
	if (cur_row == VGA_ROWS) {
		scroll_up();
		cur_row = VGA_ROWS - 1;
	}
}
```

- `video_putc` は `cur_row × 80 + cur_col` のセルに文字を書いて右へ進む。行の右端 (80 桁目) を越えたら次の行へ折り返す。`'\n'` は次の行の先頭へ進むだけで、何も書かない
- 最後の行を越えたら `scroll_up` で画面全体を 1 行上へずらす。行 1〜24 のセルを 80 個前 (1 行上) へコピーし、行 24 を空白で埋める
- `(unsigned char)c` のキャストは、0x80 以上の文字が負の `char` として符号拡張され、上位バイト (属性) を壊すのを防ぐ

### 3.4 printk と put_number

```c
static void
put_number(unsigned long n, unsigned int base)
{
	char	buf[10];
	int	len = 0;
	do {
		buf[len] = "0123456789abcdef"[n % base];
		len++;
		n = n / base;
	} while (n != 0);
	while (len > 0) {
		len--;
		video_putc(buf[len]);
	}
}
```

`n % base` で最下位の桁から求め、`buf` にためてから逆順に出す。`buf` が 10 文字なのは、32 ビットの最大値 4294967295 が 10 進で 10 桁だからである (16 進なら 8 桁)。
`do ... while` にしているので、`n` = 0 でも "0" が 1 文字出る。

```c
void
printk(const char *fmt, ...)
{
	va_list		ap;
	const char	*s;
	long		d;
	va_start(ap, fmt);
	for (; *fmt != '\0'; fmt++) {
		if (*fmt != '%') {
			video_putc(*fmt);
			continue;
		}
		fmt++;
		switch (*fmt) {
		case 's':
			...
		case 'd':
			d = va_arg(ap, long);
			if (d < 0) {
				video_putc('-');
				d = -d;
			}
			put_number((unsigned long)d, 10);
			break;
		case 'x':
			put_number(va_arg(ap, unsigned long), 16);
			break;
		default:
			video_putc(*fmt);
			break;
		}
	}
	va_end(ap);
}
```

カーネル用の最小の `printf` である。`%s` (文字列を 1 文字ずつ `video_putc`)、`%c`、`%d`、`%x`、`%%` だけを扱い、幅やフラグは扱わない。

- 可変長引数は `<stdarg.h>` の `va_start` / `va_arg` / `va_end` で読む。`-ffreestanding` でもコンパイラ付属のこのヘッダは使える ([code-boot.md](code-boot.md))
- `%d` は `long` で読む。i386 では `int` と `long` がどちらも 32 ビットなので、`int` を渡してもそのまま読める
- 未知の変換文字と `%%` は、その文字をそのまま出す (`default`)
- 呼び出し元は `main()` のバナーと、例外で止まるときのメッセージ (`c_intr_fault` / `c_intr_unexpected`、[code-entry.md](code-entry.md)) だけである。`main()` の呼び出しは CPU 1 が動き出す前なので、画面を取り合う相手はいない

### 3.5 位置を指定して書く関数

残りの 4 つは、タスクが拡張サービス (`print_at` など、[demo.md §4.2](demo.md#42-拡張サービス)) で画面に書くための関数で、kernel/syscall.c から呼ばれる ([code-ipc.md](code-ipc.md))。`printk` の位置 (`cur_row` / `cur_col`) は動かさない。

```c
void
video_write_at(int row, int col, const char *s, unsigned char attr)
{
	for (; *s != '\0' && col < VGA_COLS; s++, col++)
		VGA_TEXT[row * VGA_COLS + col] = (attr << 8) | (unsigned char)*s;
}

void
video_fill_at(int row, int col, int count, char c, unsigned char attr)
{
	int	i;
	for (i = 0; i < count && col + i < VGA_COLS; i++)
		VGA_TEXT[row * VGA_COLS + col + i] = (attr << 8) | (unsigned char)c;
}
```

- `video_write_at` は文字列を (row, col) から属性 `attr` で書く。右端で折り返さず、切り捨てる。デモの画面は位置を決めて描くので、折り返すと次の行の表示を壊してしまう
- `video_fill_at` は同じ文字 `c` を `count` 個書く。右端で止まるのも同じである。Task 4 の入力欄を黄色の空白で埋めるのに使う
- どちらも `row` の範囲は検査しない。呼び出し元は決まった位置にしか書かないからである

```c
#define CRTC_INDEX	0x3d4
#define CRTC_DATA	0x3d5

void
video_set_cursor(int row, int col)
{
	unsigned short	pos = row * VGA_COLS + col;
	outb(CRTC_INDEX, 0x0e);
	outb(CRTC_DATA, pos >> 8);
	outb(CRTC_INDEX, 0x0f);
	outb(CRTC_DATA, pos & 0xff);
}
```

画面のカーソルは VGA カードの CRT コントローラが描く。I/O ポート 0x3D4 にレジスタ番号を書いてから 0x3D5 に値を書く、という 2 段の手順で設定する。
レジスタ 0x0E / 0x0F がセルの番号 (row × 80 + col) の上位 / 下位バイトである。ポート番号とレジスタ番号は VGA ハードウェアの決まりである。

```c
void
video_write_dec_at(int row, int col, unsigned long n, int width,
		   unsigned char attr)
{
	char	buf[11];
	int	len = 0;
	int	i;
	do {
		buf[len] = '0' + n % 10;
		len++;
		n = n / 10;
	} while (n != 0);
	for (i = 0; i < width - len; i++)
		VGA_TEXT[row * VGA_COLS + col + i] = (attr << 8) | ' ';
	col = col + i;
	while (len > 0) {
		len--;
		VGA_TEXT[row * VGA_COLS + col] = (attr << 8) | buf[len];
		col++;
	}
}
```

`n` を 10 進で `width` 桁に右寄せして書く。桁は `put_number` と同じく下から求めてためておき、まず `width - len` 個の空白を書いてから、上の桁から順に書く。
値が短くなっても古い桁が残らないように、空白で埋めてから書く。カウンタの表示 (`print_dec_at`) と、`c_intr_irq0` が毎ティック書く "Timer tick =" の値 (行 3、桁 21、幅 10) がこれを使う。

---

## 4. ページング (page.c)

何を守るためのページングか、2 段の表の形は [boot.md §6](boot.md#6-ページング) にある。ここではコードを読む。page.h は `paging_init` と `paging_enable` の宣言だけである。

![2 段のページング](../images/jp/paging.svg)

### 4.1 定数と表

```c
#define PAGE_SIZE	4096
#define ENTRIES		1024
#define PG_PRESENT	0x001
#define PG_WRITE	0x002
#define PG_USER		0x004
#define PG_NOCACHE	0x010
#define LOW_TABLES	2
#define LAPIC_BASE	0xfee00000

static unsigned long page_dir[ENTRIES] __attribute__((aligned(PAGE_SIZE)));
static unsigned long low_table[LOW_TABLES][ENTRIES]
	__attribute__((aligned(PAGE_SIZE)));
static unsigned long lapic_table[ENTRIES] __attribute__((aligned(PAGE_SIZE)));
extern char	__user_start[], __user_end[];
```

| 名前 | 値 | 根拠 |
|---|---|---|
| `PAGE_SIZE`、`ENTRIES` | 4096、1024 | i386 の 4 KB ページの決まり。1 エントリ 4 バイト × 1024 = 4 KB で、表 1 つがちょうど 1 ページになる |
| `PG_PRESENT` / `PG_WRITE` / `PG_USER` / `PG_NOCACHE` | ビット 0 / 1 / 2 / 4 | PDE・PTE のフラグ (Intel SDM Vol.3 4.3)。PG_NOCACHE は PCD ビット |
| `LOW_TABLES` | 2 | 1 つの表が 1024 × 4 KB = 4 MB を受け持つ。カーネルが使うものはすべて CPU 0 の起動時スタック 0x7A0000 より下なので、8 MB = 表 2 つで足りる |
| `LAPIC_BASE` | 0xFEE00000 | Local APIC のレジスタがある物理アドレス (ハードウェアの既定値) |

- 3 つの表はすべて .bss にあり、start.s のクリアで全エントリが 0 = 「存在しない」から始まる。`paging_init` は割り当てるエントリだけを書けばよい
- `aligned(PAGE_SIZE)` は 4 KB 境界に置く指定である。PDE と CR3 は表のアドレスのビット 31〜12 しか持たないので、表は 4 KB 境界に置く必要がある
- `__user_start` / `__user_end` は kernel.ld が定義するシンボルで、`char` の配列として宣言してアドレスとして使う ([code-boot.md](code-boot.md))

### 4.2 paging_init

```c
void
paging_init(void)
{
	unsigned long	addr;
	unsigned long	flags;
	int		t, i;
	for (t = 0; t < LOW_TABLES; t++) {
		for (i = 0; i < ENTRIES; i++) {
			addr = (t * ENTRIES + i) * PAGE_SIZE;
			if (addr == 0)
				continue;
			flags = PG_PRESENT | PG_WRITE;
			if (addr >= (unsigned long)__user_start
			    && addr < (unsigned long)__user_end)
				flags |= PG_USER;
			low_table[t][i] = addr | flags;
		}
		page_dir[t] = (unsigned long)low_table[t]
			      | PG_PRESENT | PG_WRITE | PG_USER;
	}
	lapic_table[(LAPIC_BASE >> 12) & 0x3ff] =
		LAPIC_BASE | PG_PRESENT | PG_WRITE | PG_NOCACHE;
	page_dir[LAPIC_BASE >> 22] = (unsigned long)lapic_table
				     | PG_PRESENT | PG_WRITE;
}
```

CPU 0 が 1 回だけ呼ぶ。2 つの CPU は同じ表を使う。

- 0〜8 MB の各ページについて、`low_table[t][i]` に「物理アドレス `addr` そのもの | フラグ」を書く。仮想アドレスと物理アドレスが同じになる恒等マッピングである
- `addr == 0` (ページ 0) だけは書かない。NULL ポインタへのアクセスや、タスクの関数からの `return` (戻りアドレス 0) を #PF で捕まえるためである
- すべてのページは書き込み可 (`PG_WRITE`) で、`__user_start`〜`__user_end` (kernel.ld) のページだけに `PG_USER` を付ける。Ring 3 からはこのページにしか触れない。
  Ring 0 のカーネルは `PG_USER` に関係なくすべてを読み書きできる。VGA の 0xB8000 もカーネルのページなので、タスクは拡張サービスで画面に書く
- PDE (`page_dir[t]`) は `PG_USER` まで付けてすべてを許し、実際の許可は PTE で決める。Ring 3 から使えるのは PDE と PTE の両方が許すときだけだからである
- Local APIC のページは、0xFEE00000 のビット 31〜22 = 0x3FB 番の PDE と、ビット 21〜12 = 0x200 番の PTE で引かれる。その 1 つの PTE だけを書く。
  APIC のレジスタへの読み書きはメモリではなく APIC への命令なので、`PG_NOCACHE` でキャッシュさせない。PDE にも PTE にも `PG_USER` を付けないので、Ring 3 からは触れない

### 4.3 paging_enable

```c
#define CR0_PG		0x80000000
#define CR0_CD		0x40000000
#define CR0_NW		0x20000000

void
paging_enable(void)
{
	unsigned long	cr0;
	__asm__ volatile ("movl %0, %%cr3" : : "r"(page_dir));
	__asm__ volatile ("movl %%cr0, %0" : "=r"(cr0));
	cr0 = (cr0 | CR0_PG) & ~(CR0_CD | CR0_NW);
	__asm__ volatile ("movl %0, %%cr0" : : "r"(cr0));
}
```

各 CPU が 1 回ずつ呼ぶ (CR3 と CR0 は CPU ごとのレジスタ)。

- CR3 に `page_dir` のアドレスを入れる。CR3 には物理アドレスを入れる決まりだが、ページングを有効にする前なのでリンクされたアドレスがそのまま物理アドレスである
- CR0 のビット 31 (PG) を立てるとページングが有効になる。恒等マッピングなので、次の命令は同じアドレスから問題なく読める。ESP (0x7A0000 付近) や VGA (0xB8000) もマッピングの範囲内である
- 同時に CD (ビット 30) と NW (ビット 29) を 0 にする。INIT を受けた AP は両方が 1 (キャッシュ無効) で動き出すからである (CPU 0 は BIOS が済ませている)。QEMU では違いが見えないが、実機では CPU 1 がとても遅くなる ([boot.md §6.3](boot.md#63-有効にする))

---

## 5. IDT (interrupt.c)

IDT の役割とゲートの形は [interrupt.md §3](interrupt.md#3-idt) にある。

![IDT のゲート](../images/jp/idt-gate.svg)

### 5.1 ゲートと表

```c
void intr_irq0(void);
void intr_irq1(void);
void intr_apic_timer(void);
void intr_syscall(void);
void intr_gp(void);
void intr_pf(void);
void intr_unexpected(void);

struct gate {
	unsigned short	offset_low;
	unsigned short	selector;
	unsigned char	zero;
	unsigned char	type;
	unsigned short	offset_high;
};

#define GATE_KERNEL	0x8e
#define GATE_USER	0xee

static struct gate idt[256];
```

- `intr_*` は intr.s にある受け口 (割り込みが来たとき CPU が最初にジャンプする場所) で、ここではアドレスを取るために宣言する ([code-entry.md](code-entry.md))。その前にある `syscall_dispatch` の宣言も、後半の `c_intr_syscall` が使うものである
- `struct gate` は CPU が読む 8 バイトのゲートの形そのままで、ハンドラのアドレスをセレクタと型の前後に 16 ビットずつ分けて持つ
- `GATE_KERNEL` = 0x8E は 存在 (0x80) | DPL 0 | 32 ビット割り込みゲート (0x0E)。割り込みゲートは入口で EFLAGS.IF を 0 にするので、カーネルの中に別の IRQ が割り込まない ([interrupt.md §11.3](interrupt.md#113-割り込みは入れ子にならない))
- `GATE_USER` = 0xEE は同じものの DPL 3 版である。ゲートの DPL は `int` 命令でそのベクタを呼べる最も低い特権レベルなので、Ring 3 から `int $0x99` を呼べるのはこのゲートだけになる
- `idt[256]` は CPU が扱えるすべてのベクタの分 (8 バイト × 256 = 2 KB) で、.bss にある

### 5.2 set_gate

```c
static void
set_gate(int vector, void (*handler)(void), unsigned char type)
{
	unsigned long	addr = (unsigned long)handler;
	idt[vector].offset_low = addr & 0xffff;
	idt[vector].selector = SEL_KCODE;
	idt[vector].zero = 0;
	idt[vector].type = type;
	idt[vector].offset_high = addr >> 16;
}
```

ベクタ `vector` のゲートに受け口 `handler` のアドレスを書く。セレクタは常に `SEL_KCODE` (0x08) で、どの割り込みでも受け口は Ring 0 のカーネルコードとして動く。

### 5.3 idt_init

```c
void
idt_init(void)
{
	int	i;
	for (i = 0; i < 256; i++)
		set_gate(i, intr_unexpected, GATE_KERNEL);
	set_gate(13, intr_gp, GATE_KERNEL);
	set_gate(14, intr_pf, GATE_KERNEL);
	set_gate(VECT_IRQ0, intr_irq0, GATE_KERNEL);
	set_gate(VECT_IRQ0 + 1, intr_irq1, GATE_KERNEL);
	set_gate(VECT_APIC_TIMER, intr_apic_timer, GATE_KERNEL);
	set_gate(VECT_SYSCALL, intr_syscall, GATE_USER);
}
```

CPU 0 が 1 回だけ呼ぶ。2 つの CPU は同じ `idt[]` を使う。

まず 256 個すべてを `intr_unexpected` で埋め、使うベクタだけを上書きする。想定していない割り込みや例外 (Local APIC の spurious 割り込み 0xFF を含む) が来ても、暴走せずにメッセージを出して止まる。

| ベクタ | 受け口 | 値の出どころ |
|---|---|---|
| 13、14 | `intr_gp`、`intr_pf` | #GP、#PF。CPU が決めている番号 ([interrupt.md §7](interrupt.md#7-例外)) |
| 0x80、0x81 | `intr_irq0`、`intr_irq1` | `VECT_IRQ0` (interrupt.h)。PIC の ICW2 でこの値にする (§7.1) |
| 0x9A | `intr_apic_timer` | `VECT_APIC_TIMER` (smp.h)。APIC タイマーの LVT に書く値 |
| 0x99 | `intr_syscall` | `VECT_SYSCALL` (interrupt.h)。DPL 3 のゲート |

0x80 / 0x90 / 0x99 / 0x9A は、32 以上 (0〜31 は CPU の例外) の空いた番号なら何でもよく、v0.0.1 から引き継いだ決め打ちの値である ([interrupt.md §2](interrupt.md#2-ベクタ))。

### 5.4 idt_load

```c
void
idt_load(void)
{
	struct {
		unsigned short	limit;
		unsigned long	base;
	} __attribute__((packed)) idtr;
	idtr.limit = sizeof(idt) - 1;
	idtr.base = (unsigned long)idt;
	__asm__ volatile ("lidt %0" : : "m"(idtr));
}
```

`lidt` はメモリ上の 6 バイト (16 ビットのリミット + 32 ビットのベース) を IDTR に読み込む。
`packed` がないと、コンパイラは `base` を 4 バイト境界に揃えるために `limit` の後に 2 バイトの詰め物を入れ、CPU が読む形と合わなくなる。リミットは 大きさ − 1 = 2047 である。
IDTR は CPU ごとのレジスタなので、表を共有していても、CPU 1 は `ap_main()` で自分で `idt_load()` を呼ぶ。

---

## 6. TSS (interrupt.c)

TSS が何のためにあるか、GDT への登録のしかたは [interrupt.md §8](interrupt.md#8-tss) にある。

![TSS からカーネルスタックを得る流れ](../images/jp/tss.svg)

### 6.1 struct tss と tss[]

```c
struct tss {
	unsigned long	prev_task;
	unsigned long	esp0;
	unsigned long	ss0;
	unsigned long	unused[22];
	unsigned short	trap;
	unsigned short	iomap_base;
};

static struct tss tss[2];
extern unsigned char gdt[];
```

- ハードウェアが決めている 104 バイトの形である (4 + 4 + 4 + 22 × 4 + 2 + 2 = 104)。`unused[22]` は Ring 1 / 2 のスタックと、ハードウェアのタスク切り替えで保存されるレジスタ群 (CR3、EIP、EFLAGS、汎用レジスタ、セグメント、LDT) で、このカーネルは使わない
- CPU が読むのは、Ring 3 → Ring 0 の切り替えで使う `esp0` / `ss0` と、`iomap_base` だけである
- `tss[2]` は CPU ごとに 1 つ。CPU ごとに別のタスクが動き、別のカーネルスタックを使うからである
- `gdt` は start.s のラベルで、`tss_init` がディスクリプタを書き込むためにバイトの配列として宣言する

### 6.2 tss_init

```c
void
tss_init(int cpu)
{
	unsigned short	sel = SEL_TSS0 + cpu * 8;
	unsigned char	*d = gdt + sel;
	unsigned long	base = (unsigned long)&tss[cpu];
	unsigned long	limit = sizeof(struct tss) - 1;

	tss[cpu].ss0 = SEL_KDATA;
	tss[cpu].esp0 = 0;
	tss[cpu].iomap_base = sizeof(struct tss);

	d[0] = limit & 0xff;
	d[1] = (limit >> 8) & 0xff;
	d[2] = base & 0xff;
	d[3] = (base >> 8) & 0xff;
	d[4] = (base >> 16) & 0xff;
	d[5] = 0x89;
	d[6] = 0x00;
	d[7] = (base >> 24) & 0xff;

	__asm__ volatile ("ltr %0" : : "r"(sel));
}
```

各 CPU が自分の番号で 1 回ずつ呼ぶ (CPU 0 は `main()`、CPU 1 は `ap_main()`)。

- `sel` は 0x28 (CPU 0) か 0x30 (CPU 1)。RPL が 0 なので、セレクタの値はそのまま GDT の先頭からのバイト位置でもあり、`d = gdt + sel` がそのディスクリプタを指す
- `ss0` = `SEL_KDATA` (0x10): Ring 0 に切り替えるときの SS である
- `esp0` = 0: まだ決まっていない。最初のタスクに入る直前に `run_first_task()` が、以後はタスクを切り替えるたびに `switch_task()` が、`tss_set_esp0()` (§6.3) でそのタスクのカーネルスタックの一番上を書く
- `iomap_base` = 104 (TSS の大きさ): TSS の末尾以降を指すと「I/O 許可マップなし」となり、Ring 3 の `in` / `out` は必ず #GP になる
- `d[0]`〜`d[7]` が 8 バイトのディスクリプタである。並びは start.s の GDT と同じ (limit、base を 3 つに分割、access、flags | limit 上位)。
  access 0x89 は 存在 | DPL 0 | タイプ 9 (使用中でない 32 ビット TSS)、flags 0 はリミットをバイト単位で数える指定である。
  start.s がこの枠を 0 で空けておき、ここで書く理由は [interrupt.md §8.1](interrupt.md#81-gdt-への登録) にある
- `ltr` でこのセレクタを Task Register に読み込む。以後、この CPU が Ring 3 で割り込まれると、CPU はこの TSS の `ss0` / `esp0` にスタックを切り替える。
  `ltr` はディスクリプタのタイプを「使用中」(0x89 → 0x8B) に書き換え、使用中の TSS への `ltr` は #GP になる。2 つの CPU が 1 つのディスクリプタを共有できないのは、この意味でもある
- CPU 1 はロックを取らずにこれを実行するが、触るのは `tss[1]` と GDT の 0x30 の枠だけで、CPU 0 はどちらも使わないので競合しない

### 6.3 tss_set_esp0

```c
void
tss_set_esp0(int cpu, unsigned long esp0)
{
	tss[cpu].esp0 = esp0;
}
```

次に Ring 3 から Ring 0 へ移るときに CPU が使うカーネルスタックを設定する。`tss[]` は interrupt.c の中の `static` なので、proc.c の `run_first_task()` と `switch_task()` はこの関数を通して書く ([code-entry.md](code-entry.md))。

---

## 7. PIC と PIT (interrupt.c)

### 7.1 pic_init

```c
#define PIC_MASTER_CMD	0x20
#define PIC_MASTER_DATA	0x21
#define PIC_SLAVE_CMD	0xa0
#define PIC_SLAVE_DATA	0xa1
#define PIC_EOI		0x20

void
pic_init(void)
{
	outb(PIC_MASTER_CMD, 0x11);
	outb(PIC_MASTER_DATA, VECT_IRQ0);
	outb(PIC_MASTER_DATA, 0x04);
	outb(PIC_MASTER_DATA, 0x01);

	outb(PIC_SLAVE_CMD, 0x11);
	outb(PIC_SLAVE_DATA, VECT_IRQ8);
	outb(PIC_SLAVE_DATA, 0x02);
	outb(PIC_SLAVE_DATA, 0x01);

	outb(PIC_MASTER_DATA, 0xff);
	outb(PIC_SLAVE_DATA, 0xff);
}
```

![マスタとスレーブの PIC](../images/jp/pic.svg)

- ポート 0x20 / 0x21 (マスタ) と 0xA0 / 0xA1 (スレーブ) は PC/AT の決まりである。`PIC_EOI` (0x20) は後半の `c_intr_irq0` / `c_intr_irq1` が送る EOI コマンドである ([interrupt.md §4.2](interrupt.md#42-eoi))
- 各チップに ICW1 をコマンドポートへ、ICW2〜4 をデータポートへ、この順に送る。値の意味は [interrupt.md §4.1](interrupt.md#41-初期化) の表のとおりで、ICW2 の `VECT_IRQ0` (0x80) / `VECT_IRQ8` (0x90) が IRQ 0 / 8 のベクタになる
- 初期化の後のデータポートへの書き込みはマスク (OCW1) の設定になる。0xFF で全 IRQ を止める。QEMU は初期化の後に全 IRQ を通してしまうので、このマスクが必要である

### 7.2 irq_unmask

```c
void
irq_unmask(int irq)
{
	outb(PIC_MASTER_DATA, inb(PIC_MASTER_DATA) & ~(1 << irq));
}
```

マスタのマスクを読み、ビット `irq` だけを 0 にして書き戻す。他の IRQ のマスクは変えない。スレーブ (IRQ 8〜15) は扱わない。このカーネルが使うのは IRQ 0 (PIT) と IRQ 1 (キーボード) だけで、`main()` がこの 2 つを開ける。
マスクを外しても、IF = 0 の間は CPU が受け付けないので、IRQ は最初のタスクに入るまで PIC の中で待つ。PIC の出力は CPU 0 にしかつながっていない ([smp.md §2.2](smp.md#22-外部-irq-は-cpu-0-だけに届く))。

### 7.3 pit_init と timer_ticks

```c
#define PIT_INPUT_HZ	1193182
#define PIT_CHANNEL0	0x40
#define PIT_COMMAND	0x43

volatile unsigned long timer_ticks;

void
pit_init(void)
{
	unsigned int	reload = PIT_INPUT_HZ / HZ;
	outb(PIT_COMMAND, 0x36);
	outb(PIT_CHANNEL0, reload & 0xff);
	outb(PIT_CHANNEL0, reload >> 8);
}
```

- `PIT_INPUT_HZ` (1,193,182 Hz) は PIT に入るクロックで、ハードウェアの決まりである。`HZ` (= 60、interrupt.h) は 1 秒あたりのティック数として選んだ値で、
  `reload` = 1193182 / 60 = 19886 が導出される値である (割り算の切り捨てで、実際の周期は約 60.001 Hz)。16 ビットのカウンタに収まる ([interrupt.md §5](interrupt.md#5-pit-i8254))
- コマンド 0x36 = チャネル 0 (ビット 7〜6 = 00) | 下位・上位バイトの順に書く (ビット 5〜4 = 11) | モード 3 方形波 (ビット 3〜1 = 011) | 2 進 (ビット 0 = 0)。そのとおりに下位・上位の順で `reload` を書く
- `timer_ticks` は起動からの IRQ 0 の回数で、後半の `c_intr_irq0` が増やし、画面の "Timer tick =" に出す。GDB からも `print timer_ticks` で見られる ([debug.md §3.1](debug.md#31-主な変数))。
  `volatile` は、割り込みの中で書き換わる変数であることを示す

---

## 8. Local APIC と APIC タイマー (smp.c)

`main()` の初期化の最後の 2 つは smp.c の関数である ([code-smp.md](code-smp.md))。

- `lapic_init()` は、この CPU の Local APIC の SVR (0xFEE000F0) に「有効」のビットと spurious 割り込みのベクタ 0xFF を書く。Local APIC はこのビットを立てるまで無効で、APIC タイマーの割り込みも出さない
- `apic_timer_init()` は、この CPU の APIC タイマーを約 8.4 ms 周期でベクタ 0x9A を出すように設定する ([smp.md §4](smp.md#4-apic-タイマー))。受けても EOI を送るだけだが、CPU が定期的にカーネルの出口を通るので、他の CPU からの切り替え要求に気づける

Local APIC のレジスタは 0xFEE00000 にあり、ページングを有効にした後なので、`paging_init()` が作った `lapic_table` のマッピング (§4.2) を通して読み書きする。

---

## 9. 最初のタスク

### 9.1 kernel_lock

`kernel_lock()` (smp.c) は、全カーネルデータを守る唯一のロック `kernel_lk` を取る ([smp.md §5](smp.md#5-カーネルロック)、[code-smp.md](code-smp.md))。
このあと触る `tsk[]` などはカーネルデータで、まもなく CPU 1 も `ap_main()` で同じものを触るからである。この時点で CPU 1 はまだ止まっているので、すぐに取れる。
このロックは `main()` の中では放さない。`run_first_task()` から入る `intr_resume` (intr.s) が、最初のタスクへの `iret` の直前に放す。

### 9.2 create_task

```c
static void
create_task(ID tskid, void (*task)(VP_INT), PRI pri, VP_INT exinf)
{
	T_CTSK	ctsk;
	ctsk.tskatr = TA_HLNG | TA_ACT;
	ctsk.exinf = exinf;
	ctsk.task = (FP)task;
	ctsk.itskpri = pri;
	ctsk.stksz = 0;
	ctsk.stk = NULL;
	sys_cre_tsk(tskid, &ctsk);
}
```

起動時のタスクを作って、すぐ実行可能にする。`T_CTSK` (include/itron.h) は `cre_tsk` に渡す「タスク生成情報」のパケットである ([code-kernel.md](code-kernel.md))。

| フィールド | 値 | 意味 |
|---|---|---|
| `tskatr` | `TA_HLNG \| TA_ACT` | C で書いたタスク。`TA_ACT` があるので、生成と同時に `make_ready()` で実行可能 (`TTS_RDY`) になる |
| `exinf` | タスク ID と同じ値 | タスクの関数の引数になる。proc_setup がユーザースタックに積む |
| `task` | `first_task` など | タスクの関数。最初のフレームの EIP になる |
| `itskpri` | 15 (`TMAX_TPRI - 1`) / 16 (`TMAX_TPRI`) | デモのタスクはアイドルタスクの 1 つ上、アイドルタスクは最低優先度 |
| `stksz` / `stk` | 0 / `NULL` | スタックを渡さない。`proc_setup()` (proc.c) が固定の `user_stack[tskid]` を使う |

- `sys_cre_tsk()` (kernel/sys_tsk.c) はサービスコールのカーネル側の本体で、`tsk[tskid].cpu = cpu_id()` を記録するので、タスクは呼んだ CPU に固定される。CPU 0 がここで作るのが Task 1 とアイドル Task 5、CPU 1 が `ap_main()` で作るのが Task 2 とアイドル Task 6 である ([kernel.md §4.3](kernel.md#43-cpu-アフィニティとアイドルタスク))
- タスク向けのスタブ `cre_tsk()` (lib.c、`int $0x99`) ではなく `sys_cre_tsk()` を直接呼ぶ。`main()` はもう Ring 0 のカーネルの中にいて、ロックも持っている。`int $0x99` を使うと、受け口 `intr_syscall` がもう一度 `kernel_lock()` を呼び、自分が持つロックを永遠に待ってしまう
- Task 3 と Task 4 はここでは作らない。Task 1 と Task 2 が自分で作る (同じ CPU に載せるため)

### 9.3 smp_start_ap

`smp_start_ap()` (smp.c) は `cpu_num` を 1 にしてから、Local APIC の ICR で「自分以外の全員」に INIT、STARTUP、STARTUP を送る。CPU 1 はベクタ 3 で 0x3000 の start.s から動き出し、`cpu_num` が 1 なので `ap_main()` に入る (§10、[smp.md §3.1](smp.md#31-手順)、[code-smp.md](code-smp.md))。
呼ぶ時点で、CPU 1 が使う共有の表 (ページテーブル、IDT、GDT) はすべてできている。

### 9.4 run_first_task

`run_first_task()` (proc.c) は、この CPU で最初に動かすタスクを `schedule()` で選び (CPU 0 では優先度 15 の Task 1)、TSS の `esp0` をそのタスクのカーネルスタックの一番上にして、`start_task` (intr.s) から `intr_resume` に入る。
`intr_resume` がカーネルロックを放し、RESTORE_ALL と `iret` で Ring 3 のタスクに入る。この `iret` が EFLAGS を IF = 1 で読み込むので、ここで初めて割り込みが許される。`main()` で `sti` を呼んではいけないのはこのためである。
詳しくは [code-entry.md](code-entry.md)、[interrupt.md §10](interrupt.md#10-ring-3-への入り方)。`run_first_task()` は戻らないので、`return 0` には来ない。起動時スタック (0x7A0000) もこれ以後使わない。

---

## 10. ap_main()

```c
void
ap_main(void)
{
	paging_enable();
	idt_load();
	tss_init(1);
	lapic_init();
	apic_timer_init();

	kernel_lock();
	create_task(2, second_task, TMAX_TPRI - 1, 2);
	create_task(6, idle_task, TMAX_TPRI, 6);

	run_first_task(1);
}
```

CPU 1 が start.s の `ap_entry` から、ESP = 0x770000 で呼ぶ。CPU 0 の `main()` と比べると、CPU ごとの設定だけを行い、共有のものと CPU 0 だけのものは行わない。

| `main()` にあって `ap_main()` にないもの | 理由 |
|---|---|
| `video_init()`、`printk()` | 画面は 1 つで、CPU 0 が済ませている |
| `paging_init()`、`idt_init()` | 表は共有で、CPU 0 が作ってある。CPU 1 は `paging_enable()` / `idt_load()` で自分のレジスタ (CR3・CR0、IDTR) に読み込むだけ |
| `pic_init()`、`pit_init()`、`irq_unmask()` | PIC は CPU 0 にしか IRQ を送らない ([smp.md §2.2](smp.md#22-外部-irq-は-cpu-0-だけに届く)) |
| `smp_start_ap()` | 起こす CPU はもうない |

- `paging_enable()` は CD / NW も 0 にする。INIT を受けた CPU 1 はキャッシュが無効の状態で来るからである (§4.3)
- `tss_init(1)` は GDT の 0x30 に `tss[1]` のディスクリプタを書き、CPU 1 の Task Register に読み込む (§6.2)
- `lapic_init()` / `apic_timer_init()` は CPU 1 の Local APIC に対して行う。Local APIC は CPU ごとにあり、同じアドレス 0xFEE00000 で自分のものが見える。CPU 1 は PIC の IRQ を受けないので、APIC タイマーが CPU 1 に定期的にカーネルの出口を通らせる唯一の割り込みである
- `kernel_lock()` は、CPU 0 がまだロックを持っていれば、CPU 0 が最初のタスクに入って放すまで回って待つ。ここまでの初期化は CPU 1 自身のレジスタと `tss[1]` しか触らないので、ロックなしで CPU 0 と並行して走ってよい
- Task 2 と アイドル Task 6 を作ると、`sys_cre_tsk()` の `cpu_id()` が 1 を返すので、どちらも CPU 1 のタスクになる。`run_first_task(1)` で Task 2 に入る

---

## 関連ドキュメント

- [boot.md](boot.md) — メモリマップとページング
- [interrupt.md](interrupt.md) — IDT、PIC、PIT、TSS、Ring 3 への入り方
- [smp.md](smp.md) — Local APIC、CPU 1 の起動、カーネルロック
- [demo.md](demo.md) — VGA テキスト画面と拡張サービス
- [code.md](code.md) — コードを読む: 読む順番と地図
- 前の章: [code-boot.md](code-boot.md) — コードを読む 1: ビルドとブート
- 次の章: [code-entry.md](code-entry.md) — コードを読む 3: 割り込みの入口とタスク切り替え
