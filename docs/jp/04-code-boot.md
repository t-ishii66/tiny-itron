# 4. コードを読む: ビルドとブート

`make` がどのファイルからどのファイルを作るかと、BIOS がブートセクタを読んでから C の `main()` / `ap_main()` が呼ばれるまでのコードを読む。
仕組みの全体像は [03-boot.md](03-boot.md) にあり、この章はそのコード側の説明である。

| ファイル | 行数 | 役割 |
|---|---:|---|
| `Makefile` | 17 | kernel → lib → i386 の順にサブディレクトリの make を呼ぶ |
| `kernel/Makefile`、`lib/Makefile` | 26、26 | `kernel/libkernel.a`、`lib/libc.a` を作る |
| `i386/Makefile` | 71 | ブートセクタ、カーネル (`_kernel` / `kernel`)、イメージ `i386` を作る |
| `i386/kernel.ld` | 61 | リンカスクリプト。カーネルとユーザーのセクションを分けて並べる |
| `run.sh` | 66 | フロッピーイメージを作り、QEMU を起動する |
| `i386/boot/boot.s` | 154 | ブートセクタ。カーネルを 0x3000 に読み込む |
| `i386/start.s` | 166 | リアルモード → プロテクトモード、GDT、両 CPU の入口 |

`i386/boot/` には Makefile がない。ブートセクタは `i386/Makefile` の規則 (§1.3) が作る。

---

## 1. ビルド (Makefile)

### 1.1 トップレベルと kernel/・lib/ の Makefile

```make
all:
	$(MAKE) -C kernel
	$(MAKE) -C lib
	$(MAKE) -C i386
```

トップレベルの `make` は、サブディレクトリの make を kernel → lib → i386 の順に呼ぶだけである (`clean` も同じ順)。
`i386/Makefile` は `../kernel/libkernel.a` と `../lib/libc.a` をリンクするが、それを作る規則を持たないので、この順番が必要である。

kernel/Makefile と lib/Makefile は同じ形で、違うのは `OBJS` と `HEADERS` の範囲だけである。

```make
OBJS    = syscall.o sched.o sys_tsk.o sys_sem.o sys_dtq.o user.o

libkernel.a: $(OBJS)
	rm -f $@
	ar rcs $@ $(OBJS)

HEADERS = $(wildcard *.h ../i386/*.h ../include/*.h)
$(OBJS): $(HEADERS)
```

- `kernel/*.c` → `kernel/libkernel.a`、`lib/lib.c` → `lib/libc.a` (lib/ の `HEADERS` は `../include/*.h` だけ)。CFLAGS は i386/Makefile と同じ (§1.2)
- `ar rcs` は r = メンバーの追加・置換、c = 黙って新規作成、s = シンボル索引の作成である。`ar r` は古いメンバーを消さないので、先に `rm -f $@` で消して作り直す
- `user.o` (デモのタスク) は Ring 3 で動くが、`libkernel.a` に入る。ユーザーページに置くかどうかは kernel.ld がファイル名 `*libkernel.a:user.o` で決める (§2.2)
- `$(OBJS): $(HEADERS)` は「どのヘッダが変わってもすべての .o を作り直す」規則である。依存を正確に書くと書き漏れたときに古い構造体レイアウト (たとえば `T_TSK`) の .o が残り、その誤りは動作を見ても気づきにくい。ビルド全体が数秒なので、粗いが確実な方法を選んでいる。i386/Makefile も同じ規則を持つ

### 1.2 i386/Makefile: フラグ

```make
CFLAGS  = -Wall -m32 -ffreestanding -fno-pie -fno-stack-protector \
          -fno-asynchronous-unwind-tables -g
ASFLAGS = --32 -g
LDFLAGS = -m elf_i386 -T kernel.ld --no-warn-rwx-segments --no-warn-execstack

OBJS    = start.o main.o video.o intr.o interrupt.o proc.o keyboard.o smp.o page.o
LIBS    = ../kernel/libkernel.a ../lib/libc.a
KERNEL_MAX = 65536
```

開発機は 64 ビットの Linux で、そこで 32 ビットの、OS なしで動くコードを作るためのフラグである。

| フラグ | なぜ必要か |
|---|---|
| `-m32` / `--32` / `-m elf_i386` | 何も付けないと x86-64 のコード・オブジェクトになる |
| `-ffreestanding` | libc のない環境向けにコンパイルする。コンパイラ付属の `<stdarg.h>` (video.c の `printk` が使う) は使える |
| `-fno-pie` | Ubuntu の GCC は既定で位置独立コードを作るが、kernel.ld は絶対アドレス (0x3000〜) に置く |
| `-fno-stack-protector` | スタック検査に失敗すると libc の `__stack_chk_fail` を呼ぶが、それは存在しない |
| `-fno-asynchronous-unwind-tables` | 巻き戻し用の表 `.eh_frame` を作らない。誰も使わない |
| `-g` | `_kernel` を GDB で読むためのデバッグ情報 ([14-debug.md](14-debug.md)) |
| `--no-warn-rwx-segments` / `--no-warn-execstack` | カーネルは読み書き実行可能な 1 つのセグメントで、GNU-stack の印もない。W^X を強制する OS がないので、わざとそうしている。その警告を止める |

- `OBJS` の並び順は配置に関係しない。0x3000 に来るのは kernel.ld が先頭に置く `.start` セクション (start.s) である (§2.1)
- `KERNEL_MAX` = 65536 は、boot.s が読む `SECTORS` (= 128) × 512 バイトから決まる値である (§4.1)。2 つの値は手で揃える

### 1.3 i386/Makefile: ブートセクタ、カーネル、イメージ

```make
i386: boot/boot kernel
	cat boot/boot kernel > i386

boot/boot: boot/boot.s
	$(AS) --32 -o boot/boot.o boot/boot.s
	$(LD) -m elf_i386 --oformat binary -Ttext 0x0 -e start -o boot/boot boot/boot.o

kernel: $(OBJS) $(LIBS) kernel.ld
	$(LD) $(LDFLAGS) -o _kernel $(OBJS) $(LIBS)
	$(OBJCOPY) -O binary _kernel kernel
	@size=$$(wc -c < kernel); \
	if [ $$size -gt $(KERNEL_MAX) ]; then \
		echo "kernel is $$size bytes; boot.s loads only $(KERNEL_MAX)"; \
		rm -f kernel; exit 1; \
	fi
```

![make が作るファイル](../images/jp/build-flow.svg)

- **ブートセクタ**: `boot/boot.s` → `boot/boot.o` (ELF) → `boot/boot` (512 バイト)。`--oformat binary` は ELF のヘッダを付けずに中身のバイト列だけを出す。BIOS はセクタをそのまま実行するからである。
  `-Ttext 0x0` で、ラベルの値をセクタ先頭からのオフセットにする。boot.s は 0x70000 に移った後 CS = DS = 0x7000 で動くので、これで正しいアドレスになる (§4.2)
- **カーネル**: `ld` が 9 個の .o と 2 つのライブラリを kernel.ld に従ってリンクし、`_kernel` (ELF、シンボル付き、GDB 用) を作る。
  `objcopy -O binary` は、メモリに読み込まれ中身を持つセクションだけをアドレス順に書き出して `kernel` を作る。先頭のバイトが 0x3000 に置かれる前提のバイト列である (`.debug_*` は入らない)
- **大きさの検査**: `kernel` が `KERNEL_MAX` を超えたら `kernel` を消して失敗する。消すのは、次の `make` で規則をもう一度走らせるためである。
  レシピの中のシェル変数は `$$` と書く (`$` 1 つだと make の変数として展開される)。いまの `kernel` は約 10 KB である
- **イメージ**: `cat` が `boot/boot` と `kernel` をつなげて `i386` を作る。2 セクタ目以降がカーネルになる
- `$(LIBS)` を `$(OBJS)` の後ろに置くのは、ld がアーカイブからは「それまでに参照されて未定義のシンボル」を含むメンバーだけを取り出すからである。
  `user.o` は `main.o` が `first_task` を参照するので取り込まれ、`user.o` が呼ぶ `print_at` などは後ろの `libc.a` から取り出される
- `clean` は `*.o boot/boot.o boot/boot _kernel kernel i386` を消す。`run.sh` が作る `floppy.img` は消さない

---

## 2. リンカスクリプト (kernel.ld)

各セクションの順番と理由の全体像は [03-boot.md §2.4](03-boot.md#24-リンカスクリプト-kernelld) にある。ここでは規則を 1 つずつ読む。

![kernel.ld が並べるセクション](../images/jp/kernel-layout.svg)

### 2.1 先頭とカーネルのセクション

```ld
OUTPUT_FORMAT("elf32-i386")
ENTRY(start)

SECTIONS
{
    . = 0x3000;
    .start  : { *(.start) }
    .text   : { *(EXCLUDE_FILE(*libkernel.a:user.o *libc.a:*) .text .text.*) }
    .rodata : { *(EXCLUDE_FILE(*libkernel.a:user.o *libc.a:*) .rodata .rodata.*) }
    .data   : { *(EXCLUDE_FILE(*libkernel.a:user.o *libc.a:*) .data .data.*) }
```

- `ENTRY(start)` は ELF ヘッダの入口を start.s の `start` にする。使うのは GDB など ELF を読む道具だけで、実際には boot.s の `ljmp $0x0300, $0` が 0x3000 に入る
- `. = 0x3000` は、CPU 1 が SIPI のベクタ 3 で実行を始める 3 × 0x1000 から決まる値である ([03-boot.md §3.2](03-boot.md#32-アドレスの選び方))。そこに `.start` を置くので、`kernel` の先頭バイトが `start` の最初の命令になる
- `.text` / `.rodata` / `.data` はカーネル側のコード・定数・初期値付き変数である。ld は 1 つの入力セクションが複数の規則に当てはまると先に書いた規則を使うので、
  `EXCLUDE_FILE(...)` でユーザー側 (`libkernel.a` の `user.o` と `libc.a` の全メンバー) を除かないと、ユーザーのコードがここに入ってしまう
- カーネル側に初期値付きのグローバル変数はないので、いまのビルドでは `.data` は空で、ELF からも消える

### 2.2 ユーザーページ

```ld
    . = ALIGN(4096);
    __user_start = .;
    .user_text : { *libkernel.a:user.o(.text .text.*) *libc.a:*(.text .text.*) }
    .user_data : {
        *libkernel.a:user.o(.rodata .rodata.* .data .data.*)
        *libc.a:*(.rodata .rodata.* .data .data.*)
    }
    .user_bss  : {
        __bss_start = .;
        *libkernel.a:user.o(.bss .bss.* COMMON)
        *libc.a:*(.bss .bss.* COMMON)
        *(.bss.user_stack)
    }
    . = ALIGN(4096);
    __user_end = .;
```

Ring 3 のタスクが触ってよいものを、4 KB 境界で始まり 4 KB 境界で終わる 1 つの区間にまとめる。

- 4 KB に揃えるのは、ページングの保護がページ単位だからである。`paging_init()` (page.c) は `__user_start` 以上 `__user_end` 未満のページだけを Ring 3 に開ける ([06-code-init.md](06-code-init.md))。揃えないと、同じページに入ったカーネルの変数まで Ring 3 から触れてしまう
- `*libkernel.a:user.o(...)` は「`libkernel.a` の中の `user.o` の、そのセクション」という書き方である
- `*(.bss.user_stack)` は proc.c の `user_stack[]` を拾う。proc.c が `__attribute__((section(".bss.user_stack")))` でこの名前を付けている。名前が `.bss.` で始まるので GCC は中身なしのセクションにする
- `__bss_start` を `.user_bss` の先頭に置くので、start.s の 1 回のクリア (§5.5) でユーザー側とカーネル側の .bss が両方消える
- これらのシンボルは C からは `extern char __user_start[];` のように配列として宣言し、アドレスとして使う
- いまのビルドでは区間は 0x5000〜0x17000 で、大部分は `user_stack[]` (17 × 4 KB = 68 KB) である

### 2.3 .bss と捨てるセクション

```ld
    .bss    : {
        *(.bss .bss.*) *(COMMON)
        __bss_end = .;
    }

    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }
}
```

- `*(.bss .bss.*)` は user.o・libc.a・`.bss.user_stack` にも当てはまるが、§2.2 の規則が先に取っているので、ここにはカーネル側の .bss (`tsk[]`、`idt[]`、ページテーブル、`kernel_stack[]` など) だけが来る。
  `COMMON` は `-fcommon` のときの初期値なしグローバル変数の入れ物で、いまの GCC の既定 (`-fno-common`) では空である
- `/DISCARD/` は出力しない。`.comment` はコンパイラのバージョン文字列、`.note*` は GNU-stack などの注記、`.eh_frame` は巻き戻し用の表である
- .bss を最後に置くのは、`objcopy -O binary` が中身を持つ最後のセクション (いまは `.user_data`) までしか書かないからである。
  そのため `kernel` (約 10 KB) は .bss まで含めた全体 (約 170 KB) よりずっと小さく、0 で埋めるのは start.s の仕事になる

---

## 3. run.sh

### 3.1 ビルドとフロッピーイメージ

```sh
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
IMAGE="$SCRIPT_DIR/i386/i386"
FLOPPY="$SCRIPT_DIR/i386/floppy.img"

make -C "$SCRIPT_DIR"

dd if=/dev/zero of="$FLOPPY" bs=512 count=2880 2>/dev/null
dd if="$IMAGE" of="$FLOPPY" conv=notrunc 2>/dev/null
```

- `set -e` で、どれかのコマンドが失敗したらそこで止める。`make` の失敗後に古いイメージで起動することがない。`SCRIPT_DIR` (リポジトリの先頭) を基準にするので、どこから実行してもよい
- 1 つ目の `dd` が 0 で埋めた 2880 セクタ (80 シリンダ × 2 ヘッド × 18 セクタ = 1.44 MB) の `i386/floppy.img` を作り、2 つ目が `i386/i386` を先頭に書く (`conv=notrunc` で後ろを切り詰めない)
- `i386/i386` は 64 KB より短いが、boot.s は常に 128 セクタを読む (§4.4)。残りは 0 のセクタなので害はない

### 3.2 オプションと QEMU の起動

```sh
DISPLAY_OPT="-display curses"
while getopts "dgnG" opt; do
    case $opt in
        d) EXTRA_OPTS="$EXTRA_OPTS -d int,cpu_reset -D qemu.log"
	...
        G) EXTRA_OPTS="$EXTRA_OPTS -s -S"
	...
if [ "$DISPLAY_OPT" = "-display curses" ]; then
    qemu-system-i386 \
        -drive file="$FLOPPY",format=raw,if=floppy \
        -boot a \
        -m 16 \
        -cpu pentium3 \
        -accel tcg,thread=multi \
        -smp 2 \
        $DISPLAY_OPT \
        -no-reboot \
        $EXTRA_OPTS || true
    reset
else
    exec qemu-system-i386 \
	...
        -no-shutdown \
        $EXTRA_OPTS
fi
```

| オプション / 引数 | 意味と値の理由 |
|---|---|
| (なし) / `-g` / `-n` | `-display curses` (端末に VGA テキスト画面) / `-display gtk,grab-on-hover=off` (GTK ウィンドウ、Ctrl+Alt+G でグラブ解除) / `-nographic` (VGA を出さない。このカーネルはシリアルに何も出さないので何も見えない) |
| `-d` → `-d int,cpu_reset -D qemu.log` | 割り込み・例外と CPU リセットのログ ([14-debug.md §5](14-debug.md#5-割り込みのログ)) |
| `-G` → `-s -S` | ポート 1234 で GDB を待ち、CPU は止めたまま ([14-debug.md §1](14-debug.md#1-起動と接続)) |
| `-drive ...,if=floppy` / `-boot a` | `floppy.img` をドライブ A: にして、そこから起動する |
| `-m 16` | 16 MB。カーネルが使うのは CPU 0 の起動時スタック 0x7A0000 より下なので、それより大きければよい決め打ちの値 |
| `-cpu pentium3` | GCC は `cmov` など Pentium Pro 以降の命令を出すので、`-cpu 486` では動かない |
| `-accel tcg,thread=multi` | 2 つの仮想 CPU をホストの別スレッドで並列に動かす。2 つの CPU が同時にカーネルのデータに触れる競合が実際に起きうる (カーネルはそれを 1 つのロックで防ぐ。[11-smp.md §5](11-smp.md#5-カーネルロック)) |
| `-smp 2` | CPU 2 つ (最初から動く BSP = CPU 0 と、CPU 0 に起こされる AP = CPU 1。[11-smp.md §1](11-smp.md#1-bsp-と-ap)) |
| `-no-reboot` | CPU リセットで QEMU を終了する。Ctrl+C でリセットを起こす keyboard.c はこれを前提にしている |
| `-no-shutdown` | (curses 以外) ゲストが止まってもウィンドウを閉じない |

curses モードは端末の設定を書き換えるので、QEMU が終わったら (失敗しても `|| true` で進み) `reset` で端末を戻す。それ以外は `exec` でシェルを QEMU に置き換える。

---

## 4. ブートセクタ (boot.s)

BIOS は起動ドライブのセクタ 0 を 0x7C00 に読み込み、16 ビットのリアルモードでそこへジャンプする ([03-boot.md §3.1](03-boot.md#31-bios-から渡される状態))。boot.s の仕事は、残りのセクタ (カーネル) を 0x3000 に読み込んでそこへジャンプすることだけである。

### 4.1 定数

```asm
.equ BOOT_SEG,  0x07c0
.equ RELOC_SEG, 0x7000
.equ LOAD_SEG,  0x0300
.equ SECTORS,   128
.equ SPT,       18
.equ HEADS,     2
```

リアルモードのアドレスは `セグメント × 16 + オフセット` なので、セグメント値は物理アドレスの 1/16 である。

| 定数 | 値 (物理アドレス) | 根拠 |
|---|---|---|
| `BOOT_SEG` | 0x07C0 (0x7C00) | BIOS の決まり |
| `RELOC_SEG` | 0x7000 (0x70000) | 読み込み範囲 0x3000〜0x12FFF より上、EBDA (約 0x9FC00) より下ならどこでもよい決め打ちの値 |
| `LOAD_SEG` | 0x0300 (0x3000) | SIPI のベクタ 3 × 0x1000 から決まる ([03-boot.md §3.2](03-boot.md#32-アドレスの選び方)) |
| `SECTORS` | 128 (= 64 KB) | カーネルの上限として選んだ値。`KERNEL_MAX` (i386/Makefile) と揃える |
| `SPT` / `HEADS` | 18 / 2 | 1.44 MB フロッピーの 1 トラックのセクタ数とヘッド数 |

### 4.2 自分を 0x70000 へ移す

```asm
.code16
.text
.globl start
start:
		movw	$BOOT_SEG, %ax
		movw	%ax, %ds
		xorw	%si, %si
		movw	$RELOC_SEG, %ax
		movw	%ax, %es
		xorw	%di, %di
		movw	$512, %cx
		cld
		rep	movsb
		ljmp	$RELOC_SEG, $relocated
relocated:
		movw	%ax, %ds
		movw	%ax, %ss
		movw	$0x1000, %sp
```

読み込み先 0x3000〜0x12FFF は 0x7C00 を含むので、そのまま読むと実行中の boot.s を上書きする ([03-boot.md §3.3](03-boot.md#33-自分自身を移動する理由))。そこで先に自分を移す。

- `rep movsb` は DS:SI → ES:DI へ CX バイトをコピーする。DS:SI = 0x07C0:0000、ES:DI = 0x7000:0000、CX = 512。`cld` で SI / DI を増やす向きにする
- BIOS から来るときの CS:IP は 0x0000:7C00 のことも 0x07C0:0000 のこともあるが、ここまでの命令はラベルを使わないのでどちらでも動く。DS も BIOS の値に頼らず自分で入れる
- `ljmp` で CS = 0x7000、IP = `relocated` に移る。`-Ttext 0x0` (§1.3) でラベルはセクタ先頭からのオフセットなので、コピー先の同じ命令に着く
- AX には `RELOC_SEG` が残っているので、それを DS (バナーを読む) と SS に入れる。SP = 0x1000 で、スタックは 0x71000 から下へ伸び、0x70000〜0x701FF のコードとは重ならない

### 4.3 バナーの表示

```asm
		movw	$banner, %si
print:
		lodsb
		testb	%al, %al
		jz	load
		movb	$0x0e, %ah
		int	$0x10
		jmp	print
```

`lodsb` が DS:SI の 1 バイトを AL に読んで SI を進め、AL が 0 (文字列の終わり) なら `load` へ進む。`int $0x10` の AH = 0Eh は BIOS の「テレタイプ出力」で、AL の文字を書いてカーソルを進める。

### 4.4 カーネルの読み込み

```asm
load:
		movw	$LOAD_SEG, %ax
		movw	%ax, %es
		movw	$1, %si
next_sector:
		movw	%si, %ax
		movb	$SPT * HEADS, %bl
		divb	%bl
		movb	%al, %ch
		movb	%ah, %al
		xorb	%ah, %ah
		movb	$SPT, %bl
		divb	%bl
		movb	%al, %dh
		movb	%ah, %cl
		incb	%cl
		movb	$0, %dl
		xorw	%bx, %bx
		movb	$0x02, %ah
		movb	$1, %al
		int	$0x13
		movw	%es, %ax
		addw	$0x20, %ax
		movw	%ax, %es
		incw	%si
		cmpw	$SECTORS, %si
		jbe	next_sector
```

1 回の `int $0x13` で 1 セクタずつ、SI = 1〜128 の 128 回読む。ループ中のレジスタは次のとおりである。

```
 SI = いま読む論理セクタ番号 (0 はブートセクタなので 1 から)
 ES = 読み込み先のセグメント (0x0300 から、1 セクタごとに +0x20)
 BX = 0 (ES の中のオフセット。固定)
```

- SI を CHS に直す (式は [03-boot.md §3.4](03-boot.md#34-セクタの読み込み))。`divb %bl` は AX ÷ BL の商を AL、余りを AH に入れる。SI ≤ 128 なので商は 8 ビットに収まる。
  1 回目 (÷ 36) の商がシリンダ → CH、2 回目 (余り ÷ 18) の商がヘッド → DH、その余り + 1 がセクタ → CL (CHS のセクタは 1 から数える)
- `int $0x13` の AH = 02h は「AL 個のセクタを、ドライブ DL の CH / DH / CL から ES:BX へ読む」である。DL = 0 はフロッピー A:
- 読み込み先は BX ではなく ES を 0x20 (= 512 / 16) ずつ進める。BX を進めると 64 KB で 0 に戻ってしまう
- 読み込みエラー (CF = 1) は調べない。QEMU のフロッピーは失敗しないからである。終わったとき、カーネルは 0x3000〜0x12FFF にある

### 4.5 start.s へのジャンプとシグネチャ

```asm
		ljmp	$LOAD_SEG, $0
banner:
		.ascii	"Booting TinyITRON 0.2.0 ..."
		.byte	0x0d, 0x0a, 0
		.org	510
		.word	0xaa55
```

- `ljmp $LOAD_SEG, $0` で CS:IP = 0x0300:0000 (0x3000) に移る。CPU 1 が SIPI で起動されたときと同じ値なので、2 つの CPU は同じ状態で start.s に入る ([03-boot.md §3.5](03-boot.md#35-starts-へのジャンプ))
- `banner` は CR、LF、終わりの 0 で終わる
- `.org 510` はオフセット 510 まで 0 で埋める (コードが長すぎるとアセンブルが失敗する)。`.word 0xaa55` はリトルエンディアンで 0x55 0xAA と並び、BIOS はこの 2 バイトのないセクタを起動しない

---

## 5. リアルモードからプロテクトモードへ (start.s)

start.s はカーネルイメージの先頭 (0x3000) にあり、両方の CPU が 16 ビットのリアルモードで入ってくる。

```
 CPU 0:  boot.s の ljmp $0x0300, $0 から。CS:IP = 0x0300:0000
 CPU 1:  smp.c の SIPI (ベクタ 3) から。  CS:IP = 0x0300:0000、INIT 直後の状態
```

### 5.1 定数、セクション、入口

```asm
.equ SEL_KCODE, 0x08
.equ SEL_KDATA, 0x10
.equ CPU0_STACK, 0x7a0000
.equ CPU1_STACK, 0x770000

.section .start, "ax"
.code16
.globl start
start:
		cli
		xorw	%ax, %ax
		movw	%ax, %ds
		movw	%ax, %ss
		movw	$0x3000, %sp
```

- `SEL_KCODE` / `SEL_KDATA` は GDT (§5.7) の 1 番目・2 番目のディスクリプタのセレクタ (番号 × 8) である。C 側の同じ値は `i386/x86.h` にある ([06-code-init.md](06-code-init.md))
- `CPU0_STACK` / `CPU1_STACK` は、`main()` / `ap_main()` が最初のタスクに入るまで使うスタックの一番上である。カーネルイメージとも互いとも離れていて、16 MB に収まればよい決め打ちの値である
- `.section .start, "ax"` は以下を割り当て (a)・実行可能 (x) な `.start` セクションに入れる。kernel.ld がこれを 0x3000 に置く (§2.1)。
  w (書き込み可) はないが、`cpu_num` と `gdt` は実行時に書き換わる。実行時の保護はページの PTE だけで決まり、カーネルのページはすべて書き込み可なので問題ない
- `cli` で割り込みを止める。IDT がまだないからである。IF は、最初のタスクに入る `iret` が EFLAGS を読み込むまで 0 のままである ([05-interrupt.md §11.3](05-interrupt.md#113-割り込みは入れ子にならない))
- DS = 0 にすると、0x3000 以降のリニアアドレスが付いたラベルが `0 × 16 + ラベル` でそのまま正しいアドレスになる ([03-boot.md §4.1](03-boot.md#41-16-ビット部分のアドレス))。CS は 0x0300 のままだが、16 ビット部分のジャンプは相対ジャンプと飛び先を明示した far jump だけなので問題ない
- SS:SP = 0000:3000 (0x3000 の直下から下へ伸びる)。16 ビット部分には push も call もないので実際には使われず、既知の値にしておくだけである

### 5.2 A20、GDT、プロテクトモード

```asm
		inb	$0x92, %al
		orb	$0x02, %al
		outb	%al, $0x92
		lgdt	gdt_desc
		movl	%cr0, %eax
		orl	$0x00000001, %eax
		movl	%eax, %cr0
		ljmpl	$SEL_KCODE, $start32
```

- ポート 0x92 を読んでビット 1 (A20 有効) を立てて書き戻す ([03-boot.md §4.2](03-boot.md#42-a20-の有効化))。ビット 0 はリセットなので、読んでから OR して他のビットを変えない。マシン全体の設定なので、CPU 1 がもう一度行っても何も変わらない
- `lgdt gdt_desc` は 6 バイトの記述 (§5.7) を GDTR に読み込む。GDTR は CPU ごとのレジスタなので CPU 1 も自分で行う。
  16 ビットコードの `lgdt` はベースの下位 24 ビットだけを使い、`gdt_desc` へは 16 ビットのオフセットで届く必要があるが、どちらも 0x3000 台なので問題ない
- CR0 のビット 0 (PE) を立てるとプロテクトモードになる。その時点の CS にはまだリアルモードの値が入っているので、`ljmpl` (32 ビットのオフセットを持つ far jump) で CS = 0x08、EIP = `start32` を入れる。ここから 32 ビットのコードになる ([03-boot.md §4.4](03-boot.md#44-モード切り替え))

### 5.3 start32: データセグメント

```asm
.code32
start32:
		movw	$SEL_KDATA, %ax
		movw	%ax, %ds
		movw	%ax, %es
		movw	%ax, %fs
		movw	%ax, %gs
		movw	%ax, %ss
```

DS / ES / FS / GS / SS に、ベース 0・リミット 4 GB のカーネルデータセグメント 0x10 を入れる。以後アドレスはリニアアドレスそのもの (ページングを有効にするまでは物理アドレス) である。
ESP の上位 16 ビットはまだ決まっていないが、次にスタックを使う前に `CPU0_STACK` / `CPU1_STACK` を入れる。

### 5.4 CPU の判定

```asm
		cmpl	$0, cpu_num
		jne	ap_entry
```

![cpu_num による CPU 0 と CPU 1 の分岐](../images/jp/cpu-branch.svg)

`cpu_num` (§5.6) が 0 なら CPU 0、0 でなければ CPU 1 である。CPU 0 の `smp_start_ap()` (smp.c) が、CPU 1 を起こす直前に 1 を書く ([12-code-smp.md](12-code-smp.md))。

### 5.5 CPU 0: .bss のクリアと main()

```asm
		movl	$__bss_start, %edi
		movl	$__bss_end, %ecx
		subl	%edi, %ecx
		xorl	%eax, %eax
		cld
		rep	stosb
		movl	$CPU0_STACK, %esp
		call	main
		jmp	halt
```

- `rep stosb` は AL を ES:EDI に ECX 回書く。EDI = `__bss_start`、ECX = `__bss_end - __bss_start` (どちらも kernel.ld、§2.2・§2.3)、AL = 0 である
- C のグローバル変数 (`tsk[]`、ページテーブル、`idt[]` など) は「0 で始まる」前提で書いてある。.bss は `kernel` に含まれない (§2.3) ので、ここで消さないと RAM の元の値が残る
- ESP = 0x7A0000 にして `main()` (main.c、[06-code-init.md](06-code-init.md)) を呼ぶ。`main()` は戻らないが、戻った場合に備えて `jmp halt` を置く

### 5.6 CPU 1、halt、cpu_num

```asm
ap_entry:
		movl	$CPU1_STACK, %esp
		call	ap_main
halt:
		hlt
		jmp	halt

.globl cpu_num
.align 4
cpu_num:	.long	0
```

- CPU 1 は .bss をクリアしない。CPU 0 が初期化して使っている最中の変数 (`tsk[]` など) を消してしまうからである。ESP = 0x770000 にして `ap_main()` を呼ぶ。戻った場合は次の `halt` に落ちる
- `hlt` は割り込みが来ると次の命令に進むので、`jmp halt` でまた止める
- `cpu_num` は初期値 0 の 4 バイト変数で、`.start` の中、つまり `kernel` の中身にある。CPU 0 が最初に読むときは、フロッピーから読んだ 0 が必ず入っている。
  C の普通のグローバル変数にすると .bss に入り、§5.4 の時点ではまだクリアされていないので値が決まらない ([03-boot.md §4.5](03-boot.md#45-bss-のクリアと-cpu-の判定))。smp.c は `extern volatile int cpu_num;` として書く

### 5.7 GDT と gdt_desc

```asm
.align 8
.globl gdt
gdt:
		.quad	0
		.word	0xffff, 0x0000
		.byte	0x00, 0x9a, 0xcf, 0x00
		.word	0xffff, 0x0000
		.byte	0x00, 0x92, 0xcf, 0x00
		.word	0xffff, 0x0000
		.byte	0x00, 0xfa, 0xcf, 0x00
		.word	0xffff, 0x0000
		.byte	0x00, 0xf2, 0xcf, 0x00
		.quad	0
		.quad	0
gdt_end:

gdt_desc:
		.word	gdt_end - gdt - 1
		.long	gdt
```

1 つのディスクリプタは 8 バイトで、`limit[15:0]`、`base[15:0]`、`base[23:16]`、`access`、`flags << 4 | limit[19:16]`、`base[31:24]` の順に並ぶ。

![GDT のディスクリプタ](../images/jp/gdt-descriptor.svg)

| セレクタ | access | 内容 |
|---|---|---|
| 0x00 | — | ヌル。CPU の決まりで 0 番は使わない |
| 0x08 | 0x9A | カーネルコード (存在、DPL 0、コード、読み出し可) |
| 0x10 | 0x92 | カーネルデータ・スタック (存在、DPL 0、データ、書き込み可) |
| 0x18 | 0xFA | ユーザーコード (DPL 3)。RPL 3 を付けた 0x1B で使う |
| 0x20 | 0xF2 | ユーザーデータ・スタック (DPL 3)。0x23 で使う |
| 0x28、0x30 | — | CPU 0 と CPU 1 の TSS (割り込みで Ring 3 から Ring 0 に入るときに CPU が使うスタックの場所を書いておく構造体。[05-interrupt.md §8](05-interrupt.md#8-tss))。ここでは 0 |

- 4 つのセグメントはどれもベース 0、リミット 0xFFFFF (`0xffff` と `0xcf` の下位 4 ビット)。`0xcf` の上位 4 ビット 0xC は G (4 KB 単位) と D/B (32 ビット) で、リミットは 4 GB になる (フラットモデル、[03-boot.md §4.3](03-boot.md#43-gdt))
- TSS の 2 枠を空けておくのは、ディスクリプタがベースアドレスを 3 つに分けて持ち、リンク時に決まる `tss[]` のアドレスをアセンブラが分解して書けないからである。
  C の `tss_init()` (interrupt.c) が実行時に書く ([06-code-init.md](06-code-init.md))。`gdt` を `.globl` にしているのはそのためである
- `gdt_desc` は `lgdt` に渡す 6 バイトで、リミット = 大きさ − 1 = 7 × 8 − 1 = 55、ベース = `gdt` のリニアアドレスである

---

## 関連ドキュメント

- [03-boot.md](03-boot.md) — ブートとビルドの仕組み、メモリマップ、ページング
- [11-smp.md](11-smp.md) — CPU 1 が SIPI で start.s に入るまで
- [14-debug.md](14-debug.md) — `_kernel` を GDB で読む
- [00-guide.md](00-guide.md) — 読み方ガイド: 読む順番とファイルの地図

---

[← 3. ブートとビルド](03-boot.md) ・ [目次](00-guide.md) ・ [5. 割り込みと例外 →](05-interrupt.md)
