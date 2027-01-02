# 13. コードを読む: デモのタスク

画面に見えている 6 つのタスク (`kernel/user.c`) を、ファイルの先頭から順に、関数・マクロ・変数の 1 つずつについて読む。
画面の見方とタスクの役割は [02-demo.md](02-demo.md) にまとめてあり、この章はそのコードの中身と、1 文字がどのタスクをいつ通るかを説明する。

| ファイル | 行数 | 役割 |
|---|---:|---|
| `kernel/user.c` | 271 | デモのタスク 6 つ (Task 1〜6) と、その補助関数。Ring 3 で動く |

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

- `user.o` のコード (`.text`) は `.user_text` に、文字列 (`.rodata`) は `.user_data` に、`task_count`、`chars_sent`、`chars_shown` (`.bss`/`COMMON`) は `.user_bss` に入る
- タスクのローカル変数 (`relay()` の `len` や `show_char()` の `s[]` など) は、タスクのユーザースタック `user_stack[]` (i386/proc.c) の上にある。これも `.user_bss` に入る
- `page.c` の `paging_init()` は、`__user_start`〜`__user_end` のページにだけ U/S ビットを立てる。この範囲だけが Ring 3 から読み書きできる ([03-boot.md §6.1](03-boot.md#61-何のために使うか))

仕組み全体は [03-boot.md §2.4](03-boot.md#24-リンカスクリプト-kernelld)、`kernel.ld` の 1 行ずつの説明は [04-code-boot.md](04-code-boot.md) にある。

### 1.2 触れるもの・触れないもの

タスクは `proc_setup()` (i386/proc.c) が作る最初のフレーム (CS = 0x1B、EFLAGS = 0x202) から `iret` で Ring 3 に入る ([05-interrupt.md §10](05-interrupt.md#10-ring-3-への入り方))。
そのため、`user.c` のコードにできること・できないことは次のように決まる。

| 操作 | 結果 | 理由 |
|---|---|---|
| `task_count[]`、`chars_sent`、`chars_shown`、自分のスタックを読み書きする | できる | ユーザーページにある |
| VGA 画面 (0xB8000) に直接書く | #PF | カーネルページ。だから画面出力は拡張サービス `print_at` (システムコール) で行う ([02-demo.md §4.2](02-demo.md#42-拡張サービス)) |
| セマフォの値 `sem[].semcnt` などカーネルの変数を読む、`sys_sig_sem()` を直接呼ぶ | #PF | カーネルのデータもコードもカーネルページにある。リンクは通ってしまうので、実行して初めてわかる |
| `in` / `out` 命令 (キーボード、PIC など) | #GP | EFLAGS の IOPL = 0 なので、Ring 3 からは I/O ポートに触れない |
| `cli` / `sti` / `hlt` | #GP | 特権命令。アイドルタスクが `hlt` を使わない理由でもある (§7) |

例外が起きたときの表示は [05-interrupt.md §7](05-interrupt.md#7-例外) を参照。
`user.c` がインクルードするのは `include/itron.h` と `include/exd.h` だけで、`kernel/kernel.h` は読まない。
使えるのは、`lib/lib.c` のスタブ (`int $0x99` を呼ぶ関数、[10-code-ipc.md](10-code-ipc.md)) を通したサービスコールだけである。

---

## 2. 先頭: 見出しのコメント、変数、マクロ

### 2.1 見出しのコメント

ファイルの先頭 (1〜27 行) はコメントだけで、デモ全体を 3 つにまとめている。文字の経路 (キー → dtq 1 → Task 4 → dtq 2 → Task 2 → dtq 3 → Task 3 → dtq 4 → Task 1)、
セマフォ 1 がバケツの数であること (Task 4 が `wai_sem` で取り、Task 1 が `sig_sem` で返すので、流れている文字は `NUM_BUCKETS` 個を超えない)、画面の各行の配置である。
同じ内容を図にしたものが [02-demo.md §3](02-demo.md#3-使っているカーネルの機能) に、描き終えた画面が [02-demo.md §1](02-demo.md#1-画面) にある。

### 2.2 GDB で見るグローバル変数

```c
/* Watch these with GDB: print task_count, print chars_sent - chars_shown */
UW	task_count[7];		/* characters each task handled, index = ID */
UW	chars_sent;		/* by Task 4: buckets taken */
UW	chars_shown;		/* by Task 1: buckets given back */
```

- `task_count[id]` は Task `id` が扱った文字の数である。添字をタスク ID にしたので、大きさは最大の ID 6 に 1 を足した 7 である。
  Task 1〜4 だけが使い、0 とアイドルタスクの 5、6 は 0 のままである。Task 4 は無視したキー (§6.2) を数えないので、4 つの値はリレーが空になればそろう
- `chars_sent` は Task 4 がバケツを取って送り出した文字の数、`chars_shown` は Task 1 が表示してバケツを返した文字の数である。
  差 `chars_sent - chars_shown` が、いま運ばれている文字の数 (使っているバケツの数) になる (§3.4)
- 3 つとも、増やすタスクが 1 つだけ (`task_count[id]` は Task `id`、`chars_sent` は Task 4、`chars_shown` は Task 1) なので、2 つの CPU から同時に `++` しても増え方は失われない。ロックは要らない
- どれも初期値のない変数なので `.user_bss` に入り、start.s が 0 にクリアする。GDB では `print task_count`、`print chars_sent - chars_shown` で見る ([14-debug.md](14-debug.md))

### 2.3 オブジェクトの ID

```c
#define SEM_BUCKET	1
#define KEY_DTQ_ID	1	/* keyboard interrupt -> Task 4 */
				/* dtq 2, 3, 4: into Task 2, 3, 1 */
```

ID は 1〜`MAX_SEMID` / `MAX_DTQID` (4) の範囲ならどれでもよい、決め打ちの値である。
データキューは 4 つ全部を使う。1 がキーボード用、2〜4 がリレー用で、番号は受け取るタスクの順 (Task 2、3、1) に並ぶ。
リレー用の 3 つはマクロにせず、`new_dtq()` と `relay()` の呼び出し (§5、§6) に数字のまま書いてある。

キーボード用の番号は `kbd_task` が `set_key_dtq(KEY_DTQ_ID)` で割り込みハンドラに伝えるので、カーネル側には番号が埋め込まれていない。

### 2.4 バケツの数と速さ

```c
/* Three buckets, one for each runner that holds a character (Task 2, */
/* 3 and 1): all three can be busy at once, and a fourth bucket would */
/* only wait in a queue.  Typing faster than the relay runs out of    */
/* buckets, and Task 4 has to wait.                                   */
#define NUM_BUCKETS	3

/* Each relay task holds a character STEP_PAUSE ticks (1/60 s) before  */
/* it passes it on: 0.2 s a step, slow enough to follow with the eye.  */
#define STEP_PAUSE	12
```

- `NUM_BUCKETS` = 3 は、文字を `dly_tsk` の間持っている走者 (Task 2、3、1) の数から決まる値である。
  3 人が同時に 1 文字ずつ持てば、リレーはいちばん速く流れている。4 個目のバケツがあっても、その文字はどこかのキューで前の文字を待つだけで、速くはならない。
  逆に 3 より少ないと、速く打ったときに走者が遊ぶ。セマフォ 1 の初期値と、データキュー 2〜4 の容量にもこの値を使う (§5.1)
- `STEP_PAUSE` = 12 ティック (HZ = 60 なので 0.2 秒) は、「文字が行から行へ移るのを目で追える速さ」として選んだ決め打ちの値である。
  1 段 0.2 秒なので、文字は Task 2 の行に 0.2 秒後、Task 3 に 0.4 秒後、Task 1 に 0.6 秒後に現れ、リレーは 1 秒に 5 文字まで運べる
- 空ループではなく時間待ち (`dly_tsk`) で遅くしているので、ホストの CPU の速さに関係なく同じ速さで流れる。待つ間 CPU はアイドルタスクを動かす

### 2.5 色と位置

```c
#define ROW_BUCKET	4
#define ROW_TASK4	6
#define ROW_TASK2	8
#define ROW_TASK3	10
#define ROW_TASK1	12

#define COL_TEXT	19	/* where each task's text starts */
#define LINE_MAX	40	/* characters on a line */
#define COL_STATUS	62	/* Task 4: "sem 1: wait" */
```

`ATTR_DARK` (0x08) 〜 `ATTR_WHITE` (0x0F) の 7 つは VGA のセルの属性バイト (背景が黒なので上位 4 ビットは 0、下位 4 ビットが文字の色) である。
CPU 0 のタスクは水色 (`ATTR_CYAN`)、CPU 1 のタスクは紫 (`ATTR_MAGENTA`) で描き、どちらの CPU の表示かを色でも分ける。
値と色の対応は [02-demo.md §4.1](02-demo.md#41-vga-テキスト画面) にある。

`ROW_*` と `COL_*` は画面の行 (0〜24) と列 (0〜79) である。値そのものは読みやすい配置から選んだ決め打ちで、互いの関係だけは決まっている。

| マクロ | 値 | 関係 |
|---|---:|---|
| `ROW_TASK4` 〜 `ROW_TASK1` | 6、8、10、12 | 文字が流れる順に上から並べる。2 行おきにして、間の行 (7、9、11) に `↓ dtq 2` などの矢印を描く |
| `COL_TEXT` | 19 | 2 列から書く見出し `CPU 1  Task 4  >` (16 文字、2〜17 列) の後ろに 1 つ空ける。4 つのタスクの文字を同じ列から並べるので、文字が縦に流れて見える |
| `LINE_MAX` | 40 | 文字は 19〜58 列。40 文字目の後ろで Task 4 の `_` が 59 列に来る |
| `COL_STATUS` | 62 | `sem 1: wait` (11 文字、62〜72 列)。`_` の 59 列と重ならないように 2 列空ける |

2 行目の `Timer tick =` の後ろの数字 (16 列から 10 桁) は、`user.c` ではなく PIT の割り込みハンドラ `c_intr_irq0()` (i386/interrupt.c) が毎ティック直接書く。

### 2.6 VGA フォントの記号

```c
/* Code page 437 characters of the VGA font */
#define CH_BOX		"\xfe"	/* ■ */
#define CH_DOWN		"\x19"	/* ↓ */
#define CH_RIGHT	"\x1a"	/* → */
```

VGA の文字フォント (コードページ 437) は、0x80 以上や 0x20 未満の値にも記号を持っている。`print_at` は文字列のバイトをそのままセルに書くので、
`"\xfe"` と書けばバケツの `■` が出る。ソースファイルに UTF-8 で `■` と書くと 3 バイトになり、3 つの別の記号が並んでしまう。
`CH_DOWN " dtq 2"` のように書くと、C の文字列の連結で 1 つの文字列になる。

### 2.7 関数の宣言

```c
void	usr_main(VP_INT exinf);
void	kbd_task(VP_INT exinf);
```

`new_task()` に渡すために、後ろで定義する 2 つのタスク関数を先に宣言している。
`first_task`、`second_task`、`idle_task` は `i386/main.c` が自分で宣言して使う。タスク関数はどれも `return` しない。`proc_setup()` が戻りアドレスを 0 にしているので、戻ると #PF で止まる ([03-boot.md §6.1](03-boot.md#61-何のために使うか))。

---

## 3. 部品

### 3.1 new_task: タスクを作って動かす

```c
static void
new_task(ID tskid, void (*task)(VP_INT), PRI pri)
{
	T_CTSK	ctsk;

	ctsk.tskatr = TA_HLNG | TA_ACT;
	ctsk.exinf = tskid;
	ctsk.task = (FP)task;
	ctsk.itskpri = pri;
	ctsk.stksz = 0;
	ctsk.stk = NULL;
	cre_tsk(tskid, &ctsk);
}
```

Task 1 が Task 3 を、Task 2 が Task 4 を作るのに使う。

- `sys_cre_tsk()` は属性を見ずに、作ったタスクを必ず実行可能 (`make_ready()`) にする。このカーネルには休止状態も `act_tsk` もない。
  `TA_ACT` (作ったらすぐ動かす) を付けているのは μITRON の書き方に合わせたためで、付けなくても動作は同じである。`main()` の `create_task()` も同じ値を使う
- `exinf` (タスク関数の引数) にはタスク ID を入れる。どのタスク関数も `exinf` を使わないので、何を入れてもよい
- `stk = NULL` はカーネルにスタックを任せる指定で、`proc_setup()` が `user_stack[tskid]` (4 KB) を使う
- `ctsk` は呼び出し側のスタックにあるが、`sys_cre_tsk()` は呼ばれている間に中身を読み終えるので、戻った後に消えてよい
- 新しいタスクは `cre_tsk` を呼んだ CPU に固定される (`tsk[].cpu = cpu_id()`)。Task 3 が CPU 0、Task 4 が CPU 1 で動くのはこのためである ([08-kernel.md §4.3](08-kernel.md#43-cpu-アフィニティとアイドルタスク))

### 3.2 new_dtq: データキューを作る

```c
static void
new_dtq(ID dtqid, UINT dtqcnt)
{
	T_CDTQ	cdtq;

	cdtq.dtqatr = TA_TFIFO;
	cdtq.dtqcnt = dtqcnt;
	cdtq.dtq = NULL;
	cre_dtq(dtqid, &cdtq);
}
```

データキューを 4 つ作るので、パケットを埋める手間を `new_task()` と同じように 1 か所にまとめた。
`dtq = NULL` は必須で、`sys_cre_dtq()` は常にカーネルの `dtq_area[]` (1 つのキューに 16 語) を使うので、`dtqcnt` は 16 以下でなければならない。
どのキューも待つタスクは 1 つなので、`TA_TFIFO` は μITRON の形に合わせて書いてあるだけである。

### 3.3 draw_screen: 変わらない部分を描く

```c
static void
draw_screen(void)
{
	print_at(0, 2, "TinyITRON/386 SMP (2 CPU)", ATTR_WHITE);
	print_at(0, 56, "[Ctrl+C to quit]", ATTR_GREY);
	print_at(2, 4, "Timer tick =", ATTR_GREY);

	print_at(ROW_BUCKET, 2, "sem 1", ATTR_GREY);
	print_at(ROW_BUCKET, 10, "bucket", ATTR_GREY);

	print_at(ROW_TASK4, 2, "CPU 1  Task 4  >", ATTR_MAGENTA);
	print_at(ROW_TASK4, COL_TEXT, "_", ATTR_YELLOW);
	print_at(ROW_TASK4 + 1, COL_TEXT, CH_DOWN " dtq 2", ATTR_DARK);
	print_at(ROW_TASK2, 2, "CPU 1  Task 2", ATTR_MAGENTA);
	print_at(ROW_TASK2 + 1, COL_TEXT, CH_DOWN " dtq 3", ATTR_DARK);
	print_at(ROW_TASK2 + 1, 30, "CPU 1 " CH_RIGHT " CPU 0", ATTR_GREY);
	print_at(ROW_TASK3, 2, "CPU 0  Task 3", ATTR_CYAN);
	print_at(ROW_TASK3 + 1, COL_TEXT, CH_DOWN " dtq 4", ATTR_DARK);
	print_at(ROW_TASK1, 2, "CPU 0  Task 1", ATTR_CYAN);

	print_at(24, 2, "Copyright (c) 2000-2027 t-ishii66. All rights reserved.",
		 ATTR_GREY);
}
```

Task 1 が起動時に 1 回だけ呼び、ラベルなど以後変わらない部分を描く。バケツの `■` は変わる部分なので、ここではなく `draw_buckets()` (§3.4) が描く。

- 画面を消す処理はない。カーネルの `video_init()` (i386/video.c) が起動時に画面を消し、ハードウェアのカーソルも隠している
- 各行の見出しに CPU の番号を書き、色もその CPU の色にする。どの文字をどちらの CPU が書いたかが、見出しを読むだけでわかる
- 矢印の行 (`ROW_TASK* + 1`) は暗い灰色で、その間を通るデータキューの番号を示す。`CPU 1 → CPU 0` は、Task 2 (CPU 1) から Task 3 (CPU 0) へ渡る dtq 3 の行にだけ書く
- `Task 4  >` の後ろの黄色の `_` は、次の文字が入る位置の目印である。ハードウェアのカーソルの代わりに `kbd_task` が動かす (§6.2)

### 3.4 draw_buckets: 使っているバケツを描く

```c
static void
draw_buckets(void)
{
	UW	out = chars_sent - chars_shown;	/* buckets on the way */
	INT	i;

	for (i = 0; i < NUM_BUCKETS; i++)
		print_at(ROW_BUCKET, 17 + 2 * i, CH_BOX,
			 i < out ? ATTR_YELLOW : ATTR_DARK);
}
```

`■` を 17、19、21 列に 3 つ描き、左から `out` 個を黄色 (使用中)、残りを暗い灰色 (空き) にする。

- 数は `chars_sent - chars_shown` から求める。空きバケツの数はセマフォ 1 の値 `semcnt` そのものだが、それはカーネルページの `sem[]` にあり、
  Ring 3 のタスクからは読めない (§1.2)。μITRON にはセマフォの状態を読む `ref_sem` があるが、このカーネルは実装していない ([08-kernel.md §8](08-kernel.md#8-μitron-40-仕様との違い))。
  そこで、取ったタスク (Task 4) と返したタスク (Task 1) がそれぞれ自分の回数を数え、その差を描く
- 呼ぶのは Task 1 の起動時 (§5.1、全部暗い)、Task 4 がバケツを取った後 (§6.2)、Task 1 がバケツを返す前 (§4) の 3 か所である
- Task 4 (CPU 1) と Task 1 (CPU 0) は同時に描くことがあり、一瞬だけ 1 個ずれた表示が残ることがある。
  ただし Task 4 が送った文字は必ず後で Task 1 が表示して描き直すので、リレーが空になれば正しい数 (0 個) に戻る

### 3.5 show_char: 1 文字を行に足す

```c
static void
show_char(int row, INT *len, char c, UB attr)
{
	char	s[2];

	if (c == '\r') {
		for (; *len > 0; (*len)--)
			print_at(row, COL_TEXT + *len - 1, " ", attr);
		return;
	}
	s[0] = c;
	s[1] = '\0';
	print_at(row, COL_TEXT + *len, s, attr);
	(*len)++;
}
```

4 つのタスクが、自分の行に文字を足すのに使う。

- `*len` は行に並んでいる文字の数で、次の文字を書く列は `COL_TEXT + *len` である。`len` は各タスクのローカル変数 (自分のスタックの上) にあり、ポインタで渡す。
  そのため、同じ関数を 4 つのタスクが別々の CPU で同時に呼んでも、行ごとの長さは混ざらない
- Enter (`'\r'`) は表示せず、行の文字を後ろから 1 つずつ空白で消して `*len` を 0 に戻す。Enter も他の文字と同じようにリレーされるので、各行が上から順に 0.2 秒ずつ遅れて消える
- `print_at` は文字列を書くサービスなので、1 文字でも `s[]` に `'\0'` を付けて文字列にする
- 行の長さの上限はここでは見ない。リレーの行に来るのは Task 4 が送った文字だけで、Task 4 が `LINE_MAX` で止めているからである (§6.2)

---

## 4. relay: リレーの走者

```c
/* relay -- the body of Task 2, 3 and 1: take a character from data   */
/* queue in, hold it a moment, show it, and pass it to data queue out. */
/* The last task (out = 0) gives the bucket back instead.              */
static void
relay(ID tskid, ID in, ID out, int row, UB attr)
{
	INT	len = 0;
	VP_INT	data;

	for (;;) {
		rcv_dtq(in, &data);	/* wait for the next character */
		dly_tsk(STEP_PAUSE);	/* carrying it takes a while */
		task_count[tskid]++;
		show_char(row, &len, (char)data, attr);

		if (out != 0) {
			psnd_dtq(out, data);
		} else {
			chars_shown++;
			draw_buckets();
			sig_sem(SEM_BUCKET);	/* may wake Task 4 on CPU 1 */
		}
	}
}
```

デモの中心である。Task 2、3、1 は、引数だけを変えてこの同じ関数を実行する。

| タスク | `tskid` | `in` | `out` | `row` | `attr` |
|---|---:|---:|---:|---|---|
| Task 2 (CPU 1) | 2 | 2 | 3 | `ROW_TASK2` | `ATTR_MAGENTA` |
| Task 3 (CPU 0) | 3 | 3 | 4 | `ROW_TASK3` | `ATTR_CYAN` |
| Task 1 (CPU 0) | 1 | 4 | 0 | `ROW_TASK1` | `ATTR_CYAN` |

ループ 1 回は 1 文字分で、4 つのサービスコールが順に並ぶ。

1. **`rcv_dtq(in, &data)`**: 前の走者から 1 文字受け取る。キューが空なら、`sys_rcv_dtq()` が `make_wait()` でこのタスクを待ち (`TTW_RDTQ`) にする。
   前の走者が `psnd_dtq` を呼ぶと、`sys_ipsnd_dtq()` が `data` に直接文字を書いて起こす ([08-kernel.md §7.3](08-kernel.md#73-データの受け渡し))。
   データキューは 1 語 (`VP_INT`) を運ぶので、文字は `(char)data` で 1 文字に戻す
2. **`dly_tsk(STEP_PAUSE)`**: 12 ティック (約 0.2 秒) 待つ (`TTW_DLY`)。表示の前に待つので、文字は受け取ってから 0.2 秒後に自分の行に現れ、行ごとに 0.2 秒ずつ遅れていく。
   待ちを解くのは CPU 0 の PIT 割り込みの `sched_tick()` である ([08-kernel.md §6](08-kernel.md#6-時間待ち-dly_tsk))
3. **表示**: `task_count[tskid]` を増やし、`show_char()` で自分の行に書く。`tskid` を引数で受け取るのは、このカーネルに自分の ID を知る `get_tid` や `TSK_SELF` がないからである
4. **次へ渡す**: `out` が 0 でなければ `psnd_dtq(out, data)` で次の走者に渡す。
   データキューの ID は 1 から始まるので、0 を「次の走者がいない」の印に使える

最後の走者 Task 1 (`out = 0`) は、次へ渡す代わりにバケツを返す。`chars_shown` を増やして `draw_buckets()` で 1 個暗くし、`sig_sem(1)` でセマフォに 1 を返す。
Task 4 がバケツを待っていれば、`sys_sig_sem()` は `semcnt` を増やさずに Task 4 を `make_ready()` で直接実行可能にする。Task 4 は**もう一方の CPU** のタスクである (§8.3)。

- `psnd_dtq` は待たずに送るサービスコールである (μITRON の `psnd_dtq`。カーネルの中では割り込みハンドラ用の `sys_ipsnd_dtq()` と同じ関数を呼ぶ)。
  次の走者が `rcv_dtq` で待っていれば直接渡し、待っていなければリングバッファに入れ、満杯なら `E_TMOUT` で失敗する。
  流れる文字はバケツの数 (3) を超えず、キューの容量も 3 なので満杯にはならない。だから戻り値を見ていない
- `rcv_dtq`、`dly_tsk`、`sig_sem` の戻り値も見ていない。このカーネルでは待ちは必ず正常に終わり、待ちに入ったときに返した `E_OK` がそのまま見える ([08-kernel.md §6.3](08-kernel.md#63-待ちから戻ったときの戻り値))
- 走者はほとんどの時間を `rcv_dtq` か `dly_tsk` で待っている。その間、CPU はアイドルタスクを動かす

---

## 5. Task 1 と Task 3 (CPU 0)

### 5.1 first_task (Task 1)

```c
void
first_task(VP_INT exinf)
{
	T_CSEM	csem;

	csem.sematr = TA_TFIFO;
	csem.isemcnt = NUM_BUCKETS;	/* all buckets free at first */
	csem.maxsem = NUM_BUCKETS;
	cre_sem(SEM_BUCKET, &csem);

	/* A queue never holds more than the buckets on the way. */
	new_dtq(2, NUM_BUCKETS);
	new_dtq(3, NUM_BUCKETS);
	new_dtq(4, NUM_BUCKETS);

	new_task(3, usr_main, TMAX_TPRI - 1);
	draw_screen();
	draw_buckets();

	relay(1, 4, 0, ROW_TASK1, ATTR_CYAN);
}
```

`main()` が CPU 0 で作る最初のタスク (優先度 `TMAX_TPRI - 1` = 15) である。準備をしてから、リレーの最後の走者になる。

- **セマフォ 1**: `isemcnt = NUM_BUCKETS` (3) で、最初は 3 個とも空いている計数セマフォである。
  `sys_cre_sem()` が見るのは `isemcnt` だけで、`maxsem` と `sematr` は μITRON の形に合わせて書いてある。待つタスクは Task 4 だけなので、待ち行列の順番 (`TA_TFIFO`) も効かない
- **データキュー 2〜4**: 容量は `NUM_BUCKETS` (3)。流れている文字は 3 個以下なので、1 つのキューに 3 個より多くたまることはない
- **Task 3**: Task 1 と同じ優先度 15。`cre_tsk` で実行可能になっても、同じ優先度の Task 1 が先に実行可能になっていたので Task 1 は追い出されない ([08-kernel.md §4.2](08-kernel.md#42-order-による先着順))。
  Task 3 が初めて動くのは、Task 1 が `relay()` の `rcv_dtq(4)` で待ちに入ったときである
- セマフォとデータキューを、それを使うタスクより先に作る。Task 3 の `rcv_dtq(3)` も Task 4 の `wai_sem(1)` も、作られた後にしか呼ばれない。
  Task 2 (CPU 1) との前後関係は §6.1 で扱う

### 5.2 usr_main (Task 3)

```c
void
usr_main(VP_INT exinf)
{
	relay(3, 3, 4, ROW_TASK3, ATTR_CYAN);
}
```

リレーの 3 番目の走者で、dtq 3 から受け取って dtq 4 に渡す。関数名が `usr_main` なのは v0.0.1 の名前を引き継いだためである。

Task 3 と Task 1 は同じ CPU 0、同じ優先度なので、同時には動かない。Task 3 が `psnd_dtq(4)` で Task 1 を実行可能にしても Task 3 は走り続け、
続く `rcv_dtq(3)` で待ちに入ったときに、そのシステムコールの出口で CPU 0 が Task 1 に切り替わる。
Task 1 が次の `dly_tsk` で待つと、CPU 0 は (Task 3 にも文字がなければ) アイドルの Task 5 を動かす。

---

## 6. Task 2 と Task 4 (CPU 1)

### 6.1 second_task (Task 2)

```c
void
second_task(VP_INT exinf)
{
	new_dtq(KEY_DTQ_ID, 16);	/* keys typed while Task 4 waits */
	new_task(4, kbd_task, TMIN_TPRI);	/* highest: reacts at once */

	relay(2, 2, 3, ROW_TASK2, ATTR_MAGENTA);
}
```

`ap_main()` が CPU 1 で作る最初のタスク (優先度 15) である。キーボードの準備をしてから、リレーの 2 番目の走者になる。

- **データキュー 1**: 容量 16 はカーネルが 1 つのキューに用意する領域 (`DTQ_AREA_WORDS`) いっぱいである。
  Task 4 がバケツを待つ間 (§8.3) に打たれたキーをここにためる。あふれたキーは `sys_ipsnd_dtq()` が捨てる
- **Task 4**: 優先度 `TMIN_TPRI` = 1 (最高)。データキュー 1 を Task 4 より先に作るのは、Task 4 が `set_key_dtq(1)` で割り込みハンドラにこの番号を教えた瞬間からキーが送られてくるためである
- `cre_tsk(4)` のシステムコールの出口で、CPU 1 は優先度の高い Task 4 に切り替わる。Task 2 はそのあいだ実行可能のまま待たされ、Task 4 が `rcv_dtq(1)` で待ちに入ると戻ってきて `relay()` に入る

Task 2 が使う dtq 2 と dtq 3 は、別の CPU の Task 1 が作る。2 つの CPU はほぼ同時に動き出すので (§8.1)、どちらが先かは決まっていない。それでも問題にならない理由は 2 つある。

- dtq 2、3 に初めて文字が送られるのは、人がキーを打った後である。そのときには Task 1 が起動直後に作り終えている
- Task 2 の `rcv_dtq(2)` が `cre_dtq(2)` より先に呼ばれても、カーネルの `dtq[]` は .bss にあって `count` = 0 なので、Task 2 はふつうに待ちに入る。
  待っているタスクの記録は `tsk[]` の側 (`tskwait`、`wobjid`) にあり、後から来た `cre_dtq(2)` はそれに触れないので、待ちは消えない

### 6.2 kbd_task (Task 4)

```c
void
kbd_task(VP_INT exinf)
{
	INT	len = 0;		/* characters on the line */
	VP_INT	data;
	char	c;

	set_key_dtq(KEY_DTQ_ID);	/* ask the keyboard handler for keys */

	for (;;) {
		rcv_dtq(KEY_DTQ_ID, &data);	/* wait for a key */
		c = (char)data;
		if (c == '\b' || (c != '\r' && len == LINE_MAX))
			continue;
		task_count[4]++;
		print_at(ROW_TASK4, COL_TEXT + len, " ", ATTR_YELLOW);
		show_char(ROW_TASK4, &len, c, ATTR_YELLOW);
		print_at(ROW_TASK4, COL_TEXT + len, "_", ATTR_YELLOW);

		print_at(ROW_TASK4, COL_STATUS, "sem 1: wait", ATTR_RED);
		wai_sem(SEM_BUCKET);	/* blocks while all buckets are out */
		print_at(ROW_TASK4, COL_STATUS, "           ", ATTR_GREY);
		chars_sent++;
		draw_buckets();
		psnd_dtq(2, data);
	}
}
```

リレーの最初の走者で、押したキーを `Task 4  >` の後ろに表示し (エコー)、バケツを取って dtq 2 に送り出す。
キーは CPU 0 で読まれ (IRQ 1 は CPU 0 にしか来ない)、データキュー 1 を通って CPU 1 のこのタスクに届く。

- `set_key_dtq(1)` は `keyboard.c` の `key_dtq_id` に 1 を書く。それまで `key_dtq_id` は 0 で、`key_intr()` はキーを捨てる
- `rcv_dtq(1, &data)` は、キューが空なら待ちに入る (`TTW_RDTQ`)。CPU 0 のキーボード割り込みが `sys_ipsnd_dtq()` で `data` に文字を書いて起こす ([05-interrupt.md §12](05-interrupt.md#12-キーボード-irq-1)、[12-code-smp.md](12-code-smp.md))。
  CPU 1 が切り替わるのは、CPU 1 で次にカーネルから出るとき (Task 2 のシステムコールか、遅くとも約 8.4 ms 後の APIC タイマー割り込み、[11-smp.md §4.1](11-smp.md#41-なぜ必要か)) である。
  優先度が最高なので、Task 2 が動いていても必ず Task 4 に切り替わる
- **無視するキー**: Backspace (`'\b'`) と、40 文字 (`LINE_MAX`) たまった後の Enter 以外のキーは、何もせずに次のキーを待つ。
  Backspace を無視するのは、送り出した文字はもう下の走者が運んでいて取り消せないからである。無視したキーは `task_count[4]` にも数えない
- **エコーとマーカー**: 今の `_` の位置 (`COL_TEXT + len`) を空白で消し、`show_char()` で文字を書いて (Enter なら行を消して)、新しい位置に `_` を書く。
  ふつうの文字なら空白はすぐ文字で上書きされるが、Enter では `show_char()` が消すのは 1〜`len` 文字目だけで、その後ろの `_` が残るので先に消す。
  Tab (0x09) や Esc (0x1B) もそのまま書くので、VGA のフォントの記号 (○、← など) が出る
- **バケツを取る**: `wai_sem(1)` の直前に赤で `sem 1: wait` と書き、戻った直後に 11 個の空白で消す。
  空きバケツがあれば `sys_wai_sem()` は `semcnt` を 1 減らしてすぐ戻るので、表示は書いた次の瞬間に消え、目には見えない。
  空きがないときだけ Task 4 は待ち (`TTW_SEM`) に入り、`sem 1: wait` が残る。「待つかどうか」を確かめずに毎回書くのは、タスクからはセマフォの値が読めないからで (§3.4)、
  その代わり、**実際に待っているときだけ見える**表示になる
- バケツを取れたら `chars_sent` を増やし、`draw_buckets()` で 1 個黄色にしてから `psnd_dtq(2, data)` で Task 2 に送る。
  Task 4 が待っている間は次の `rcv_dtq(1)` に進まないので、その間のキーはエコーされずに dtq 1 にたまる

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
その CPU の他のタスクがすべて待っていても `schedule()` が必ず選べるタスクがあるように置く ([08-kernel.md §4.3](08-kernel.md#43-cpu-アフィニティとアイドルタスク))。
このデモでは、キーを打っていない間はずっと、打っている間も走者が `dly_tsk` で待つ間は、アイドルタスクが動いている。
本当は `hlt` で CPU を休ませたいが、Ring 3 では特権命令なので空ループにしている。空ループでも、PIT や APIC タイマーの割り込みは受けるので、待ちが解けたタスクにはすぐ切り替わる。

---

## 8. 起動からの動き

### 8.1 起動して、キーを待つまで

`main()` は `kernel_lock()` を取ったまま Task 1 と Task 5 を作り、`smp_start_ap()` で CPU 1 を起こす。
CPU 1 は start.s から `ap_main()` に入るが、`kernel_lock()` で回って待つ。
CPU 0 が `run_first_task(0)` → `intr_resume` でロックを放して Task 1 に入った直後に、CPU 1 がロックを取り、Task 2 と Task 6 を作って Task 2 に入る。
そのため、Task 1 と Task 2 はほぼ同時に動き出す。

その後はどのタスクも、すぐに待ちに入る。CPU 0 では Task 1 が準備 (§5.1) の後に `rcv_dtq(4)` で待ち、代わって動き出した Task 3 が `rcv_dtq(3)` で待つ。
CPU 1 では `cre_tsk(4)` の出口で Task 4 が先に動いて `set_key_dtq(1)`、`rcv_dtq(1)` で待ち、戻ってきた Task 2 が `rcv_dtq(2)` で待つ。
4 つのタスクがすべてデータキューで待ち、両方の CPU でアイドルタスクだけが動いている。画面は `Timer tick` の数字だけが増えていく。

### 8.2 1 文字の旅

この状態で `h` を 1 回押すと、次の順に進む (時刻はキーを押してからの目安)。

| 時刻 | CPU | 起きること | Task 4 | Task 2 | Task 3 | Task 1 |
|---|---|---|---|---|---|---|
| 0 | 0 | キーボード割り込み。`key_intr()` → `sys_ipsnd_dtq(1)` が Task 4 の `data` に `h` を書き、実行可能にする | 実行可能 | 待ち (dtq 2) | 待ち (dtq 3) | 待ち (dtq 4) |
| 8.4 ms 以内 | 1 | 次の APIC タイマー割り込みの出口で Task 4 に切り替わる。`h` をエコー、`wai_sem(1)` (3 → 2、すぐ戻る)、`■` を 1 個点ける、`psnd_dtq(2)` で Task 2 に直接渡す | 実行 → 待ち (dtq 1) | 実行可能 → 実行 → 待ち (`TTW_DLY`) | | |
| 0.2 秒 | 1 | CPU 0 の `sched_tick()` が Task 2 の待ちを解き、CPU 1 は次の APIC タイマー割り込みで切り替わる。Task 2 の行に `h`、`psnd_dtq(3)` | | 表示 → 待ち (dtq 2) | 実行可能 | |
| 0.2 秒 + 8.4 ms 以内 | 0 | CPU 0 が次の割り込み (PIT か APIC タイマー) の出口で Task 3 に切り替わる。ここで文字が **CPU 1 から CPU 0 に渡る** | | | 実行 → 待ち (`TTW_DLY`) | |
| 0.4 秒 | 0 | Task 3 の行に `h`、`psnd_dtq(4)`、`rcv_dtq(3)` で待つ。同じ CPU なので、そのシステムコールの出口ですぐ Task 1 に切り替わる | | | 表示 → 待ち (dtq 3) | 実行 → 待ち (`TTW_DLY`) |
| 0.6 秒 | 0 | Task 1 の行に `h`。`chars_shown` を増やして `■` を消し、`sig_sem(1)` (待つタスクがないので 2 → 3)、`rcv_dtq(4)` で待つ | | | | 表示 → 待ち (dtq 4) |

- 文字は CPU 0 の割り込みで生まれ、CPU 1 で 2 人が運び、CPU 0 で 2 人が運ぶ。CPU をまたぐのは dtq 1 と dtq 3 の 2 か所で、
  どちらも送った側の CPU は相手の CPU に割り込まない。`make_ready()` が両方の CPU の `switch_request[]` を立て、受け取る側の CPU が次にカーネルから出るときにそれに気づく ([11-smp.md §4.1](11-smp.md#41-なぜ必要か))。
  そのため、CPU をまたぐたびに最大約 8.4 ms 遅れるが、1 段 0.2 秒に比べれば目には見えない
- 同じ CPU の中の受け渡し (dtq 2、dtq 4) では、送った側が待ちに入ったシステムコールの出口で、すぐに切り替わる

### 8.3 速く打つと: バケツが足りない

`h`、`e`、`l`、`l` を 0.2 秒より短い間隔で続けて押すと、3 文字目までは 8.2 と同じように流れ出すが、4 文字目でバケツが尽きる。

1. `h`、`e`、`l` で Task 4 が `wai_sem(1)` を 3 回呼び、`semcnt` は 3 → 0 になる。`■` が 3 つとも黄色になる
2. 4 文字目の `l` を、Task 4 はまずエコーし、`sem 1: wait` を書いて `wai_sem(1)` を呼ぶ。`semcnt` が 0 なので `sys_wai_sem()` は `make_wait()` で Task 4 を待ち (`TTW_SEM`) にする。
   `sem 1: wait` が画面に残り、CPU 1 は、Task 2 に運ぶ文字があれば Task 2 を、なければアイドルの Task 6 を動かす
3. この間に押したキーは、Task 4 が `rcv_dtq(1)` で待っていないので、`sys_ipsnd_dtq()` が dtq 1 のリングバッファにためる。エコーもされない
4. 最初の `h` が Task 1 の行に現れると (押してから約 0.6 秒)、Task 1 (**CPU 0**) が `sig_sem(1)` を呼ぶ。`sys_sig_sem()` は待っている Task 4 を見つけ、
   `semcnt` を 0 のまま、`make_ready()` で Task 4 を実行可能にする。バケツは Task 1 から Task 4 に直接渡る
5. CPU 1 は次の APIC タイマー割り込み (約 8.4 ms 以内。Task 2 がその前にシステムコールを呼べばそのとき) の出口で、`switch_task()` が `switch_request[1]` に気づいて Task 4 に切り替わる。
   Task 4 の `wai_sem` は `E_OK` で戻り、`sem 1: wait` を消して `■` を 3 つ点け直し、`l` を dtq 2 に送る
6. Task 4 は `rcv_dtq(1)` に戻り、たまっていたキーを 1 つ受け取ってエコーし、またバケツを待つ。以後、Task 1 がバケツを返すたびに 1 文字ずつ流れ出す

CPU 0 のタスクの `sig_sem` が、CPU 1 で眠っているタスクを起こす。CPU をまたいだ待ちと起床が、このデモでいちばん見てほしいところである。

---

## 関連ドキュメント

- [02-demo.md](02-demo.md) — 画面の見方、タスクの役割、数値の根拠
- [08-kernel.md](08-kernel.md) — タスクの状態、`dly_tsk`、セマフォ・データキュー
- [05-interrupt.md](05-interrupt.md) — Ring 3 への入り方、システムコール、キーボード割り込み
- [11-smp.md](11-smp.md) — 2 つの CPU、APIC タイマー、カーネルロック
- [03-boot.md](03-boot.md) — メモリマップとページング (ユーザーページ)
- [14-debug.md](14-debug.md) — GDB で `task_count` や `tsk[]` を見る
- [00-guide.md](00-guide.md) — 読み方ガイド: 読む順番とファイルの地図

---

[← 12. コードを読む: 2 つ目の CPU とキーボード](12-code-smp.md) ・ [目次](00-guide.md) ・ [14. デバッグ: GDB と QEMU モニタ →](14-debug.md)
