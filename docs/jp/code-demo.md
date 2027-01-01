# コードを読む 7: デモのタスク

画面に見えている 6 つのタスク (`kernel/user.c`) を、関数・マクロ・変数の 1 つずつについて読む。
画面の見方とタスクの役割は [demo.md](demo.md) にまとめてあり、この章はそのコードの中身と、起動後にどのタスクがいつ動くかを説明する。

| ファイル | 行数 | 役割 |
|---|---:|---|
| `kernel/user.c` | 361 | デモのタスク 6 つ (Task 1〜6) と、その補助関数。Ring 3 で動く |

---

## 1. user.c の置き場所: Ring 3 で動くコード

### 1.1 ユーザーページに置かれる

`user.c` は `kernel/` にあり、`kernel/Makefile` が他のカーネルのファイルと同じフラグで `user.o` にして `libkernel.a` に入れる。
カーネルと違うのは置き場所だけで、それを決めるのはリンカスクリプト `i386/kernel.ld` である。カーネル用の `.text` などの規則は `EXCLUDE_FILE` で `user.o` と `libc.a` を除き、`__user_start`〜`__user_end` (4 KB 境界) の中の次の規則がそれらを拾う。

```ld
    .user_text : { *libkernel.a:user.o(.text .text.*) *libc.a:*(.text .text.*) }
	...
        *libkernel.a:user.o(.rodata .rodata.* .data .data.*)
	...
        *libkernel.a:user.o(.bss .bss.* COMMON)
	...
        *(.bss.user_stack)              /* user_stack[] in proc.c */
```

- `user.o` のコード (`.text`) は `.user_text` に、文字列と `spin_chars` (`.rodata`) は `.user_data` に、`shared_count` と `task_count` (`.bss`/`COMMON`) は `.user_bss` に入る
- タスクのローカル変数 (`first_task` の `line[]` など) は、タスクのユーザースタック `user_stack[]` (i386/proc.c) の上にある。これも `.user_bss` に入る
- `page.c` の `paging_init()` は、`__user_start`〜`__user_end` のページにだけ U/S ビットを立てる。この範囲だけが Ring 3 から読み書きできる ([boot.md §6.1](boot.md#61-何のために使うか))

仕組み全体は [boot.md §2.4](boot.md#24-リンカスクリプト-kernelld)、`kernel.ld` の 1 行ずつの説明は [code-boot.md](code-boot.md) にある。

### 1.2 触れるもの・触れないもの

タスクは `proc_setup()` (i386/proc.c) が作る最初のフレーム (CS = 0x1B、EFLAGS = 0x202) から `iret` で Ring 3 に入る ([interrupt.md §10](interrupt.md#10-ring-3-への入り方))。
そのため、`user.c` のコードにできること・できないことは次のように決まる。

| 操作 | 結果 | 理由 |
|---|---|---|
| `shared_count`、`task_count[]`、自分のスタックを読み書きする | できる | ユーザーページにある |
| VGA 画面 (0xB8000) に直接書く | #PF | カーネルページ。だから画面出力は `print_at` などのシステムコールで行う ([demo.md §4.2](demo.md#42-拡張サービス)) |
| `tsk[]` などカーネルの変数を読む、`sys_wup_tsk()` を直接呼ぶ | #PF | カーネルのデータもコードもカーネルページにある。リンクは通ってしまうので、実行して初めてわかる |
| `in` / `out` 命令 (キーボード、PIC など) | #GP | EFLAGS の IOPL = 0 なので、Ring 3 からは I/O ポートに触れない |
| `cli` / `sti` / `hlt` | #GP | 特権命令。アイドルタスクが `hlt` を使わない理由でもある (§7) |

例外が起きたときの表示は [interrupt.md §7](interrupt.md#7-例外) を参照。
`user.c` がインクルードするのは `include/itron.h` と `include/exd.h` だけで、`kernel/kernel.h` は読まない。
使えるのは、`lib/lib.c` のスタブ (`int $0x99` を呼ぶ関数、[code-ipc.md](code-ipc.md)) を通したサービスコールだけである。

---

## 2. 先頭: 変数とマクロ

### 2.1 GDB で見るグローバル変数

```c
UW	shared_count;
UW	task_count[7];
```

- `shared_count` は Task 2 と Task 3 が共有するカウンタである。増やすのは `add_shared()` (§4.2) だけで、そのタスクがセマフォ 1 を持っているときだけ呼ばれる。
  2 つのタスクは別々の CPU で同時に動くので、`shared_count++` (読んで、足して、書く) をセマフォなしで行うと増え方が失われうる。それを防ぐのがセマフォ 1 である
- `task_count[id]` は Task `id` のループの回数 (Task 4 は受け取ったキーの数) である。添字をタスク ID にしたので、大きさは最大の ID 6 に 1 を足した 7 である。Task 1〜4 だけが使い、0 とアイドルタスクの 5、6 は 0 のままである
- どちらも初期値のない変数なので `.user_bss` に入り、start.s が 0 にクリアする。GDB では `print shared_count`、`print task_count` で見る ([debug.md §3.1](debug.md#31-主な変数))

### 2.2 オブジェクトの ID

```c
#define SEM_ID		1
#define KEY_DTQ_ID	2
#define LINE_MBF_ID	1
```

ID は 1〜`MAX_SEMID` (4) などの範囲ならどれでもよい、決め打ちの値である。
データキューだけ 2 なのは v0.0.1 と同じ番号にしたためで、`kbd_task` が `set_key_dtq(KEY_DTQ_ID)` でキーボードの割り込みハンドラに伝えるので、カーネル側には番号が埋め込まれていない。

### 2.3 色と位置

`ATTR_DARK` (0x08) 〜 `ATTR_WHITE` (0x0F) の 8 つは VGA のセルの属性バイト (背景が黒なので上位 4 ビットは 0、下位 4 ビットが文字の色) である。値と色の対応は [demo.md §4.1](demo.md#41-vga-テキスト画面) の表にある。

`ROW_*` と `COL_*` は画面の行 (0〜24) と列 (0〜79) で、v0.0.1 と同じ画面になるように選んだ値である。互いの関係だけは決まっている。

| マクロ | 値 | 関係 |
|---|---:|---|
| `ROW_TASK1` / `ROW_KBD` | 5 / 13 | Task 1 の行とキー入力の行。間の 6 行目と 12 行目は空ける |
| `ROW_TASK3` / `ROW_ARROW_UP` / `ROW_SHARED` / `ROW_ARROW_DN` / `ROW_TASK2` | 7 / 8 / 9 / 10 / 11 | 矢印の行は、タスクの行と `Shared` の行のあいだ |
| `COL_SEM` | 30 | `[LOCK]---+` (10 文字) の `+` が 39 列に来る |
| `COL_DIAG` | 40 | `+` の右下 (Task 3) または右上 (Task 2) に `\` / `/` を置く |
| `COL_SHARED` | 41 | 矢印の先に `+---> Shared (sem 1)` の `+` が来る |
| `COL_SHARED_N` | 67 | 65 列の `#` の後ろに 8 桁 (67〜74 列) |
| `COL_SPIN` / `COL_COUNT` | 15 / 19 | 回転する記号と、18 列の `#` の後ろの 8 桁 (19〜26 列) |
| `COL_MSG` | 36 | 31 列の `mbf:` の後ろ。受け取った行は最大 80 − 36 = 44 文字見える |
| `COL_INPUT` / `LINE_MAX` | 20 / 56 | 入力欄は 20〜75 列の 56 文字。`LINE_MAX` は 1 行の最大長を兼ねる |

### 2.4 速さを決める定数

```c
#define MBF_WAIT	20
#define STEP_PAUSE	6
```

単位はティック (PIT の割り込み 1 回、HZ = 60 なので 1/60 秒) である ([kernel.md §6.2](kernel.md#62-残り時間を数える))。

- `MBF_WAIT` = 20 ティック (1/3 秒): Task 1 が 1 回のループで行を待つ上限。v0.0.1 と同じ値
- `STEP_PAUSE` = 6 ティック (0.1 秒): Task 2 と Task 3 が 1 回数えるごとに休む時間。v0.0.1 は空ループで速さを決めていたので、QEMU 上でその空ループにかかっていた時間に合わせた

どちらも「画面が落ち着いて見える速さ」から選んだ値で、計算で決まる値ではない。実際の速さ (Task 1 と Task 3 は 26 ティックに 1 回、Task 2 は 6 ティックに 1 回) は §9 で導く。
セマフォ用の `SEM_HOLD` と `SEM_REST` は §4.1 で扱う。

```c
static const char	spin_chars[4] = { '|', '/', '-', '\\' };
```

回転する記号の 4 コマである。`const` なので `.rodata` → `.user_data` に入る。

---

## 3. 画面の部品

### 3.1 new_task: タスクを作って動かす

```c
static void
new_task(ID tskid, void (*task)(VP_INT), PRI pri)
{
	T_CTSK	ctsk;

	ctsk.tskatr = TA_HLNG;
	ctsk.exinf = tskid;
	ctsk.task = (FP)task;
	ctsk.itskpri = pri;
	ctsk.stksz = 0;
	ctsk.stk = NULL;
	cre_tsk(tskid, &ctsk);
	act_tsk(tskid);
}
```

Task 1 が Task 3 を、Task 2 が Task 4 を作るのに使う。

- `tskatr = TA_HLNG` (0) で `TA_ACT` を付けないので、`cre_tsk` の後のタスクは休止状態 (`TTS_DMT`) である。続く `act_tsk` が `make_ready()` で実行可能にする。結果は `main()` の `create_task()` が使う `TA_HLNG | TA_ACT` と同じで、こちらはソース中でただ 1 か所 `act_tsk` を呼ぶ場所になっている
- `exinf` (タスク関数の引数) にはタスク ID を入れる。どのタスク関数も `exinf` を使わないので、何を入れてもよい
- `stk = NULL` はカーネルにスタックを任せる指定で、`proc_setup()` が `user_stack[tskid]` (4 KB) を使う
- `ctsk` は呼び出し側のスタックにあるが、`sys_cre_tsk()` は呼ばれている間に中身を読み終えるので、戻った後に消えてよい
- 新しいタスクは `cre_tsk` を呼んだ CPU に固定される (`tsk[].cpu = cpu_id()`)。Task 3 が CPU 0、Task 4 が CPU 1 で動くのはこのためである ([kernel.md §4.3](kernel.md#43-cpu-アフィニティとアイドルタスク))

### 3.2 count_up と show_count: 1 回数える

```c
static void
count_up(ID tskid, int row, UB attr)
{
	char	s[2];

	task_count[tskid]++;
	s[0] = spin_chars[task_count[tskid] % 4];
	s[1] = '\0';
	print_at(row, COL_SPIN, s, attr);
}

static void
show_count(ID tskid, int row, UB attr)
{
	count_up(tskid, row, attr);
	print_dec_at(row, COL_COUNT, task_count[tskid], 8, attr);
}
```

- `count_up` は `task_count[tskid]` を 1 増やし、回数を 4 で割った余りで選んだ記号を `COL_SPIN` 列に書く。`print_at` は文字列を受け取るので、1 文字を `s[2]` に入れて '\0' で終える
- `show_count` はさらに回数を 8 桁の右寄せで書く。8 桁は、いちばん速い Task 2 (1 秒に約 10 回) でも 10^8 / 10 秒 = 約 115 日あふれない幅である
- Task 4 は回数を表示しないので `count_up` だけを呼び、他のタスクは `show_count` を呼ぶ
- `print_at` と `print_dec_at` は 1 回ずつシステムコールになる。カーネルの中で画面に書くので、2 つの CPU の書き込みはカーネルロックで順番に並ぶ ([smp.md §5.4](smp.md#54-画面出力にもロックは-1-つで足りる))

### 3.3 draw_screen: 変わらない部分を描く

```c
static void
draw_screen(void)
{
	clear_screen();
	print_at(0, 2, "TinyITRON/386 SMP (2 CPU)", ATTR_WHITE);
	print_at(0, 56, "[Ctrl+C to quit]", ATTR_GREY);
	fill_at(1, 2, 76, '=', ATTR_GREY);
	print_at(3, 4, "Timer", ATTR_CYAN);
	print_at(3, 14, "tick =", ATTR_GREY);
	...
	fill_at(ROW_KBD, COL_INPUT, LINE_MAX, ' ', ATTR_YELLOW);
	set_cursor(ROW_KBD, COL_INPUT);
	...
	print_at(24, 2, "Copyright (c) 2000-2026 t-ishii66. All rights reserved.",
		 ATTR_DARK);
}
```

Task 1 が起動時に 1 回だけ呼び、ラベル・枠・下の図 (16〜22 行) など、以後変わらない部分を描く。

- `clear_screen()` は、`main()` の `printk` が書いた起動メッセージを消す。カーネル側では `video_init()` を呼ぶだけである (kernel/syscall.c)
- 3 行目の `tick =` の後ろの数字 (21 列から 10 桁) は、`user.c` ではなく PIT の割り込みハンドラ `c_intr_irq0()` (i386/interrupt.c) が毎ティック直接書く。ここではラベルだけを描く
- 入力欄を黄色の空白で埋めるのは、ハードウェアのカーソルが下のセルの文字色で描かれるためである ([demo.md §4.2](demo.md#42-拡張サービス))
- `fill_at(1, 2, 76, ...)` の 76 は、2〜77 列に `=` を並べる幅である
- 下の図の `---[ BKL ]---` (18 行 33 列) は、2 つの CPU が 1 つのカーネルロック (Big Kernel Lock) を共有していることを表す ([smp.md §5.1](smp.md#51-1-つのロックで全部を守る))

---

## 4. セマフォのデモ (Task 2 と Task 3 が共有)

### 4.1 SEM_USER と SEM_HOLD / SEM_REST

```c
#define SEM_HOLD	20
#define SEM_REST	40

typedef struct {
	int	row;
	int	arrow_row;
	char	arrow;
	UB	attr;
	BOOL	have_sem;
	INT	steps;
} SEM_USER;
```

Task 2 と Task 3 は同じ関数 `semaphore_step()` でセマフォ 1 を取り合う。タスクごとに違う部分を 1 つの構造体にまとめたのが `SEM_USER` である。

| フィールド | Task 3 | Task 2 | 意味 |
|---|---|---|---|
| `row` | `ROW_TASK3` (7) | `ROW_TASK2` (11) | `[LOCK]` / `[BUSY]` を書く行 |
| `arrow_row` / `arrow` | 8 / `'\\'` | 10 / `'/'` | 矢印を書く行と文字 |
| `attr` | `ATTR_GREEN` | `ATTR_MAGENTA` | 持っている間の `Shared` と `shared_count` の色 |
| `have_sem` | `FALSE` | `FALSE` | いまセマフォを持っているか |
| `steps` | 0 | 0 | 持ってから / 返してからのステップ数 |

構造体はタスク関数のローカル変数 (ユーザースタックの上) なので、2 つのタスクの状態は混ざらない。
1 ステップはタスクのループ 1 回 (= 1 回数える) で、`SEM_REST` = 40 ステップ休み、取れたら `SEM_HOLD` = 20 ステップ持つ。どちらも v0.0.1 と同じ値である。

### 4.2 add_shared と semaphore_step

```c
static void
add_shared(SEM_USER *u)
{
	shared_count++;
	print_dec_at(ROW_SHARED, COL_SHARED_N, shared_count, 8, u->attr);
}

static void
semaphore_step(SEM_USER *u)
{
	if (u->have_sem) {
		add_shared(u);
		u->steps++;
		if (u->steps == SEM_HOLD) {
			sig_sem(SEM_ID);
			u->have_sem = FALSE;
			u->steps = 0;
			...
		}
	} else if (u->steps < SEM_REST) {
		u->steps++;
	} else if (pol_sem(SEM_ID) == E_OK) {
		u->have_sem = TRUE;
		u->steps = 0;
		print_at(u->row, COL_SEM, "[LOCK]---+", ATTR_YELLOW);
		fill_at(u->arrow_row, COL_DIAG, 1, u->arrow, u->attr);
		print_at(ROW_SHARED, COL_SHARED, "+---> Shared (sem 1)", u->attr);
		add_shared(u);
	} else {
		print_at(u->row, COL_SEM, "[BUSY]---+", ATTR_RED);
	}
}
```

1 回の呼び出しは、4 つの場合のどれか 1 つを行う。

1. **持っている** (`have_sem`): `shared_count` を 1 増やし、`steps` を数える。`SEM_HOLD` に達したら `sig_sem(1)` で返し、`[LOCK]---+` と矢印を暗い空白で消し、`Shared` を暗い色に戻す
2. **休んでいる** (`steps < SEM_REST`): `steps` を数えるだけ
3. **取れた**: `pol_sem(1)` が `E_OK`。`[LOCK]---+`、矢印、色付きの `Shared` を描き、この回にも 1 増やす
4. **取れなかった**: `pol_sem(1)` が `E_TMOUT` (相手が持っている)。`[BUSY]---+` を赤で描く。`steps` は `SEM_REST` のままなので、次のステップでまた試す

数えると、取れたステップで 1 回、続く 20 ステップで 1 回ずつ増えるので、1 回持つあいだに `shared_count` は 21 増える。
最初は `steps` = 0 なので、初めて `pol_sem` を試すのは 41 回目のステップである。

`wai_sem` ではなく `pol_sem` を使うのは、取れなくてもタスクを止めずに数え続けさせ、`[BUSY]` を画面に出すためである。`sys_pol_sem()` は `semcnt` が 0 なら待ちに入らず `E_TMOUT` を返す。
セマフォ 1 は Task 1 が作る (§5) ので、CPU 1 の Task 2 が先に `pol_sem` を呼ぶことも理屈の上ではありうる。そのときは `semcnt` が .bss の 0 のままなので `[BUSY]` になるだけで、壊れはしない (実際には 41 ステップ目は約 4 秒後で、とうに作られている)。

---

## 5. Task 1: first_task (CPU 0)

```c
void
first_task(VP_INT exinf)
{
	T_CSEM	csem;
	T_CMBF	cmbf;
	char	line[LINE_MAX + 1];
	ER_UINT	len;
	int	n;

	csem.sematr = TA_TFIFO;
	csem.isemcnt = 1;
	csem.maxsem = 1;
	cre_sem(SEM_ID, &csem);

	cmbf.mbfatr = TA_TFIFO;
	cmbf.maxmsz = LINE_MAX;
	cmbf.mbfsz = 256;
	cmbf.mbf = NULL;
	cre_mbf(LINE_MBF_ID, &cmbf);

	new_task(3, usr_main, TMAX_TPRI - 1);
	draw_screen();
```

`main()` が CPU 0 で作る最初のタスク (優先度 `TMAX_TPRI - 1` = 15) である。初めに、CPU 0 側で使うものをすべて作る。

- **セマフォ 1**: `isemcnt = 1` (最初は空いている)、`maxsem = 1` でバイナリセマフォ。`sys_cre_sem()` が見るのは `isemcnt` だけで、`maxsem` と `sematr` は μITRON の形に合わせて書いてある。`pol_sem` しか使わないので待ち行列の順番 (`TA_TFIFO`) も効かない
- **メッセージバッファ 1**: `mbf = NULL` でカーネルの `mbf_area[]` (256 バイト) を使う。`mbfsz` = 256 はその大きさの上限いっぱいで、56 文字の行 (長さ 4 バイト + 56 バイト = 60 バイト) なら 4 行たまる。`maxmsz` はカーネルが検査しない
- **Task 3**: Task 1 と同じ優先度 15。`act_tsk` で実行可能になっても、同じ優先度の Task 1 が先に実行可能になっていたので Task 1 は追い出されない ([kernel.md §4.2](kernel.md#42-order-による先着順))。Task 3 が初めて動くのは、Task 1 が `trcv_mbf` で待ちに入ったときである

```c
	for (;;) {
		show_count(1, ROW_TASK1, ATTR_GREEN);

		len = trcv_mbf(LINE_MBF_ID, line, MBF_WAIT);
		if (len > 0) {
			n = len;
			if (n > 80 - COL_MSG)
				n = 80 - COL_MSG;
			line[n] = '\0';
			fill_at(ROW_TASK1, COL_MSG, 80 - COL_MSG, ' ', ATTR_YELLOW);
			print_at(ROW_TASK1, COL_MSG, line, ATTR_YELLOW);
		} else if (len == 0) {
			fill_at(ROW_TASK1, COL_MSG, 80 - COL_MSG, ' ', ATTR_DARK);
			print_at(ROW_TASK1, COL_MSG, "-", ATTR_DARK);
		}

		wup_tsk(3);
		slp_tsk();
	}
}
```

ループ 1 回は「数える → 行を待つ → Task 3 に番を渡して眠る」である。

- `trcv_mbf(1, line, 20)` の戻り値 (`ER_UINT`) は 3 通りある。正なら受け取った行の長さ、0 なら空の行 (Enter だけ)、負 (`E_TMOUT` = -50) なら 20 ティックのあいだ何も来なかった
- 行が届いていれば待たずにすぐ戻る。Task 1 が待っているあいだに Task 4 が `psnd_mbf` で送ると、カーネルが `line[]` に直接コピーし、待ちはその場で終わる ([kernel.md §7.3](kernel.md#73-データの受け渡し))。どちらの場合も、時間切れを待たないぶんループが速く回る
- 受け取った行は '\0' で終わっていないので、`line[]` を `LINE_MAX + 1` バイト取り、長さの位置に '\0' を書く。画面の右端 (80 − 36 = 44 文字) を超える分は切る
- `E_TMOUT` のときは何も描かず、前に受け取った行を残す
- `wup_tsk(3)` と `slp_tsk()` で Task 3 と交互に動く。流れは [kernel.md §5.1](kernel.md#51-slp_tsk-と-wup_tsk) の図のとおりで、`wup_tsk(3)` の直後は Task 1 がまだ走り続け、`slp_tsk()` で待ちに入ったときに CPU 0 が Task 3 に切り替わる

---

## 6. Task 3 / Task 2 / Task 4

### 6.1 usr_main (Task 3、CPU 0)

```c
void
usr_main(VP_INT exinf)
{
	SEM_USER	u = { ROW_TASK3, ROW_ARROW_UP, '\\', ATTR_GREEN, FALSE, 0 };

	slp_tsk();
	for (;;) {
		show_count(3, ROW_TASK3, ATTR_GREEN);
		semaphore_step(&u);
		dly_tsk(STEP_PAUSE);
		wup_tsk(1);
		slp_tsk();
	}
}
```

- 最初の `slp_tsk()` は「最初の番を待つ」。Task 3 が初めて動くのは Task 1 が 1 回目の `trcv_mbf` で待ちに入ったときなので、ここでいきなり数えると Task 1 より先に Task 3 の番が来てしまう
- ループは「数える → セマフォの 1 ステップ → 6 ティック休む → Task 1 を起こして眠る」である。`dly_tsk(6)` のあいだ CPU 0 は Task 5 (アイドル) を動かす
- 関数名が `usr_main` なのは v0.0.1 の名前を引き継いだためである

### 6.2 second_task (Task 2、CPU 1)

```c
void
second_task(VP_INT exinf)
{
	T_CDTQ		cdtq;
	SEM_USER	u = { ROW_TASK2, ROW_ARROW_DN, '/', ATTR_MAGENTA, FALSE, 0 };

	cdtq.dtqatr = TA_TFIFO;
	cdtq.dtqcnt = 16;
	cdtq.dtq = NULL;
	cre_dtq(KEY_DTQ_ID, &cdtq);

	new_task(4, kbd_task, TMIN_TPRI);

	for (;;) {
		show_count(2, ROW_TASK2, ATTR_MAGENTA);
		semaphore_step(&u);
		dly_tsk(STEP_PAUSE);
	}
}
```

`ap_main()` が CPU 1 で作る最初のタスク (優先度 15) である。

- **データキュー 2**: `dtq = NULL` でカーネルの `dtq_area[]` を使い、`dtqcnt` = 16 はその上限いっぱいである。Task 4 が動く前に打たれたキーをためておく数で、普通に打つ分には足りる。あふれたキーは `sys_ipsnd_dtq()` が捨てる
- **Task 4**: 優先度 `TMIN_TPRI` = 1 (最高)。データキューを Task 4 より先に作るのは、Task 4 が `set_key_dtq(2)` で割り込みハンドラにこの番号を教えた瞬間からキーが送られてくるためである
- `act_tsk(4)` のシステムコールの出口で、CPU 1 は優先度の高い Task 4 に切り替わる。Task 2 はそのあいだ実行可能のまま待たされる
- ループには `wup_tsk` / `slp_tsk` がなく、CPU 1 で他に動くのは Task 4 だけなので、Task 2 は 6 ティックごとに数える。Task 3 より約 4 倍速い

### 6.3 kbd_task (Task 4、CPU 1)

```c
void
kbd_task(VP_INT exinf)
{
	char	line[LINE_MAX];
	INT	len = 0;
	VP_INT	data;
	char	c;
	char	s[2];

	set_key_dtq(KEY_DTQ_ID);

	for (;;) {
		rcv_dtq(KEY_DTQ_ID, &data);
		c = (char)data;
		count_up(4, ROW_KBD, ATTR_YELLOW);

		if (c == '\b') {
			if (len > 0)
				len--;
			fill_at(ROW_KBD, COL_INPUT + len, 1, ' ', ATTR_YELLOW);
		} else if (c >= ' ' && c < 0x7f) {
			line[len] = c;
			len++;
			s[0] = c;
			s[1] = '\0';
			print_at(ROW_KBD, COL_INPUT + len - 1, s, ATTR_YELLOW);
		}
		if (c == '\r' || len == LINE_MAX) {
			psnd_mbf(LINE_MBF_ID, line, len);
			fill_at(ROW_KBD, COL_INPUT, LINE_MAX, ' ', ATTR_YELLOW);
			len = 0;
		}
		set_cursor(ROW_KBD, COL_INPUT + len);
	}
}
```

![キーが Task 1 に届くまで](../images/jp/key-path.svg)

- `set_key_dtq(2)` は `keyboard.c` の `key_dtq_id` に 2 を書く。それまで `key_dtq_id` は 0 で、`key_intr()` はキーを捨てる
- `rcv_dtq(2, &data)` は、キューが空なら待ちに入る (`TTW_RDTQ`)。CPU 0 のキーボード割り込みが `sys_ipsnd_dtq()` で `data` に文字を書いて起こす ([interrupt.md §12](interrupt.md#12-キーボード-irq-1))。CPU 1 が切り替わるのは、CPU 1 で次にカーネルから出るとき (Task 2 のシステムコールか、遅くとも約 8.4 ms 後の APIC タイマー割り込み、[smp.md §4.1](smp.md#41-なぜ必要か)) である
- データキューは 1 語 (`VP_INT`) を運ぶので、`(char)` で 1 文字に戻す
- 回転する記号は 1 キーごとに 1 コマ進む。Task 4 が起きたことがこれでわかる
- 文字の扱いは 3 通りである。`'\b'` (Backspace) は 1 文字戻して空白を書く。表示できる文字 (0x20〜0x7E) は `line[]` に足して表示する。Tab や Esc など、それ以外の文字は数えるだけで無視する
- Enter (`'\r'`) か 56 文字で `psnd_mbf(1, line, len)` を呼ぶ。`psnd_mbf` は待たない送信で、バイトをコピーするので `line[]` はすぐ使い回せる。入力欄を消して `len` を 0 に戻す。Enter だけなら長さ 0 の行を送り、Task 1 は `-` を表示する
- メッセージバッファがいっぱい (Task 1 が受け取る前に 4 行以上送った) なら `psnd_mbf` は `E_TMOUT` を返し、その行は捨てられる。戻り値は見ていない
- 最後に `set_cursor` でカーソルを次の入力位置に動かす

---

## 7. idle_task (Task 5 / Task 6)

```c
void
idle_task(VP_INT exinf)
{
	for (;;)
		;
}
```

`main()` が CPU 0 に Task 5 を、`ap_main()` が CPU 1 に Task 6 を、同じ関数で作る。優先度は最低の `TMAX_TPRI` (16) で、決して待たない。
その CPU の他のタスクがすべて待っていても `schedule()` が必ず選べるタスクがあるように置く ([kernel.md §4.3](kernel.md#43-cpu-アフィニティとアイドルタスク))。
本当は `hlt` で CPU を休ませたいが、Ring 3 では特権命令なので空ループにしている。空ループでも、PIT や APIC タイマーの割り込みは受けるので、待ちが解けたタスクにはすぐ切り替わる。

---

## 8. 関数の宣言

```c
void	usr_main(VP_INT exinf);
void	kbd_task(VP_INT exinf);
```

`new_task()` に渡すために、後ろで定義する 2 つのタスク関数を先に宣言している。
`first_task`、`second_task`、`idle_task` は `i386/main.c` が自分で宣言して使う。タスク関数はどれも `return` しない。`proc_setup()` が戻りアドレスを 0 にしているので、戻ると #PF で止まる ([boot.md §6.1](boot.md#61-何のために使うか))。

---

## 9. 起動から最初の 1 秒

### 9.1 CPU 1 が動き出すまで

`main()` は `kernel_lock()` を取ったまま Task 1 と Task 5 を作り、`smp_start_ap()` で CPU 1 を起こす。
CPU 1 は start.s から `ap_main()` に入るが、`kernel_lock()` で回って待つ。
CPU 0 が `run_first_task(0)` → `intr_resume` でロックを放して Task 1 に入った直後に、CPU 1 がロックを取り、Task 2 と Task 6 を作って Task 2 に入る。
そのため、Task 1 と Task 2 はほぼ同時に動き出す。以下、時刻は Task 1 が最初に数えた PIT ティックを t = 0 とした目安である。

### 9.2 CPU 0

| t (ティック) | 動いているタスク | できごと (状態を変えるサービスコール) |
|---:|---|---|
| 0 | Task 1 | `cre_sem`、`cre_mbf`、`cre_tsk(3)` + `act_tsk(3)` (Task 3 は実行可能)、`draw_screen`、1 回目を数える。`trcv_mbf(1, line, 20)` で待つ |
| 0 | Task 3 | 初めて動く。最初の `slp_tsk()` で待つ (`wupcnt` = 0) |
| 0〜20 | Task 5 | アイドル |
| 20 | Task 1 | `sched_tick()` が `trcv_mbf` を `E_TMOUT` で終わらせ、PIT 割り込みの出口で Task 1 に戻る。`wup_tsk(3)`、`slp_tsk()` で待つ |
| 20 | Task 3 | 1 回目を数え、セマフォの休みを 1 ステップ進める。`dly_tsk(6)` で待つ |
| 26 | Task 3 | `dly_tsk` が `E_OK` で終わる。`wup_tsk(1)`、`slp_tsk()` で待つ |
| 26 | Task 1 | 2 回目を数え、`trcv_mbf` で待つ |
| 46 / 52 | Task 3 / Task 1 | 同じことを繰り返す (Task 3 が 2 回目、Task 1 が 3 回目) |

Task 1 の番で 20 ティック、Task 3 の番で 6 ティック待つので、2 つのタスクはそれぞれ 26 ティック (約 0.43 秒) に 1 回数える。
最初の 1 秒 (60 ティック) で、Task 1 は 3 回、Task 3 は 2 回数える。
待ちが解けるのはいつも PIT の割り込みの中 (`sched_tick()`) で、その直後に待ちに入るので、`dly_tsk(6)` と `trcv_mbf(…, 20)` はほぼちょうど 6 ティック、20 ティックになる。
(ティックの途中で呼べば、最初の 1 減らしが 1 ティック未満で来るので、待つ時間は n − 1〜n ティックになる。)

### 9.3 CPU 1

| t (ティック) | 動いているタスク | できごと |
|---:|---|---|
| 0 | Task 2 | `cre_dtq(2)`、`cre_tsk(4)` + `act_tsk(4)`。出口で Task 4 に切り替わる |
| 0 | Task 4 | `set_key_dtq(2)`、`rcv_dtq(2)` で待つ |
| 0 | Task 2 | 1 回目を数える。`dly_tsk(6)` で待つ |
| 0〜6 | Task 6 | アイドル |
| 6, 12, … | Task 2 | CPU 0 の `sched_tick()` が待ちを解き、CPU 1 は次の APIC タイマー割り込み (約 8.4 ms 以内) の出口で Task 2 に切り替わる。数えて `dly_tsk(6)` |

Task 2 は 6 ティックごと、1 秒に約 10 回数える。待ちを解くのは CPU 0 なので、CPU 1 で Task 2 が動き出すのは最大で約半ティック遅れるが、次の `dly_tsk(6)` もそのティックの中で呼ぶので周期はずれない。
キーを押せば、そのたびに Task 4 が起きる (§6.3)。

### 9.4 セマフォが動き出すのは数秒後

最初の 1 秒では、どちらのタスクもまだ休みの 40 ステップの途中である。

| | Task 2 | Task 3 |
|---|---|---|
| 1 ステップ | 6 ティック | 26 ティック |
| 初めて `pol_sem` (41 ステップ目) | 約 240 ティック (4 秒) | 約 1,060 ティック (18 秒) |
| 1 回持つ時間 (21 ステップ) | 126 ティック (約 2 秒) | 546 ティック (約 9 秒) |

最初に取るのは Task 2 で、以後は Task 2 が約 6 秒 (61 ステップ) ごとに取る。Task 3 は約 26 秒ごとに試し、相手が持っていれば `[BUSY]` を出しながら 1 ステップごとに試し直す。
QEMU のモニタで値を読むと、`timer_ticks` = 402 のとき `task_count` = {Task 1: 16, Task 2: 67, Task 3: 15}、`shared_count` = 21 (Task 2 が 1 回持ち終えたところ) で、この計算と合う。

---

## 関連ドキュメント

- [demo.md](demo.md) — 画面の見方、タスクの役割、数値の根拠
- [kernel.md](kernel.md) — タスクの状態、`slp_tsk` / `wup_tsk`、タイムアウト、セマフォ・データキュー・メッセージバッファ
- [interrupt.md](interrupt.md) — Ring 3 への入り方、システムコール、キーボード割り込み
- [smp.md](smp.md) — 2 つの CPU、APIC タイマー、カーネルロック
- [boot.md](boot.md) — メモリマップとページング (ユーザーページ)
- [debug.md](debug.md) — GDB で `shared_count` や `tsk[]` を見る
- 前の章: [code-smp.md](code-smp.md) (コードを読む 6: 2 つ目の CPU とキーボード)
- 読む順番と地図: [code.md](code.md)
