# コードを読む 7: デモのタスク

画面に見えている 6 つのタスク (`kernel/user.c`) を、関数・マクロ・変数の 1 つずつについて読む。
画面の見方とタスクの役割は [demo.md](demo.md) にまとめてあり、この章はそのコードの中身と、起動後にどのタスクがいつ動くかを説明する。

| ファイル | 行数 | 役割 |
|---|---:|---|
| `kernel/user.c` | 249 | デモのタスク 6 つ (Task 1〜6) と、その補助関数。Ring 3 で動く |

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

- `user.o` のコード (`.text`) は `.user_text` に、文字列 (`.rodata`) は `.user_data` に、`shared_count` と `task_count` (`.bss`/`COMMON`) は `.user_bss` に入る
- タスクのローカル変数 (`kbd_task` の `s[]` など) は、タスクのユーザースタック `user_stack[]` (i386/proc.c) の上にある。これも `.user_bss` に入る
- `page.c` の `paging_init()` は、`__user_start`〜`__user_end` のページにだけ U/S ビットを立てる。この範囲だけが Ring 3 から読み書きできる ([boot.md §6.1](boot.md#61-何のために使うか))

仕組み全体は [boot.md §2.4](boot.md#24-リンカスクリプト-kernelld)、`kernel.ld` の 1 行ずつの説明は [code-boot.md](code-boot.md) にある。

### 1.2 触れるもの・触れないもの

タスクは `proc_setup()` (i386/proc.c) が作る最初のフレーム (CS = 0x1B、EFLAGS = 0x202) から `iret` で Ring 3 に入る ([interrupt.md §10](interrupt.md#10-ring-3-への入り方))。
そのため、`user.c` のコードにできること・できないことは次のように決まる。

| 操作 | 結果 | 理由 |
|---|---|---|
| `shared_count`、`task_count[]`、自分のスタックを読み書きする | できる | ユーザーページにある |
| VGA 画面 (0xB8000) に直接書く | #PF | カーネルページ。だから画面出力は拡張サービス `print_at` / `print_dec_at` (システムコール) で行う ([demo.md](demo.md)) |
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

- `shared_count` は Task 2 と Task 3 が共有するカウンタである。増やすのは `semaphore_step()` (§4.2) だけで、そのタスクがセマフォ 1 を持っているときだけである。
  2 つのタスクは別々の CPU で同時に動くので、`shared_count++` (読んで、足して、書く) をセマフォなしで行うと増え方が失われうる。それを防ぐのがセマフォ 1 である
- `task_count[id]` は Task `id` のループの回数 (Task 4 は受け取ったキーの数) である。添字をタスク ID にしたので、大きさは最大の ID 6 に 1 を足した 7 である。Task 1〜4 だけが使い、0 とアイドルタスクの 5、6 は 0 のままである
- どちらも初期値のない変数なので `.user_bss` に入り、start.s が 0 にクリアする。GDB では `print shared_count`、`print task_count` で見る ([debug.md](debug.md))

### 2.2 オブジェクトの ID

```c
#define SEM_ID		1
#define KEY_DTQ_ID	1
```

ID は 1〜`MAX_SEMID` / `MAX_DTQID` (4) の範囲ならどれでもよい、決め打ちの値である。
データキューの番号は `kbd_task` が `set_key_dtq(KEY_DTQ_ID)` でキーボードの割り込みハンドラに伝えるので、カーネル側には番号が埋め込まれていない。

### 2.3 色と位置

`ATTR_GREY` (0x07) 〜 `ATTR_WHITE` (0x0F) の 6 つは VGA のセルの属性バイト (背景が黒なので上位 4 ビットは 0、下位 4 ビットが文字の色) である。
CPU 0 のタスクは水色 (`ATTR_CYAN`)、CPU 1 のタスクは赤紫 (`ATTR_MAGENTA`) で描き、どちらの CPU の表示かを色でも分ける。
値と色の対応は [demo.md](demo.md) にある。

`ROW_*` と `COL_*` は画面の行 (0〜24) と列 (0〜79) である。値そのものは読みやすい配置から選んだ決め打ちで、互いの関係だけは決まっている。

| マクロ | 値 | 関係 |
|---|---:|---|
| `ROW_TASK1` / `ROW_TASK3` | 4 / 5 | CPU 0 の 2 行 |
| `ROW_TASK2` / `ROW_TASK4` | 7 / 8 | CPU 1 の 2 行。6 行目を空けて CPU 0 と分ける |
| `ROW_SHARED` | 10 | `shared_count` の行 |
| `COL_COUNT` | 19 | 9 列から書く `Task 1  #` (9 文字) の `#` が 17 列、1 つ空けて 8 桁 (19〜26 列)。`shared_count` の数字も同じ列に揃える |
| `COL_SEM` | 30 | `sem 1: LOCK` / `sem 1: wait` (11 文字、30〜40 列) |
| `COL_INPUT` / `INPUT_MAX` | 19 / 59 | 入力欄は 19〜77 列の 59 文字。59 文字目の後ろのマーカー `_` は 78 列、その右の空白が 79 列 (右端) に来る |

2 行目の `Timer tick =` の後ろの数字 (16 列から 10 桁) は、`user.c` ではなく PIT の割り込みハンドラ `c_intr_irq0()` (i386/interrupt.c) が毎ティック直接書く。

### 2.4 速さを決める定数

```c
#define STEP_PAUSE	6
```

Task 2 と Task 3 が 1 回数えるごとに `dly_tsk()` で休む時間である。単位はティック (PIT の割り込み 1 回、HZ = 60 なので 1/60 秒) で、6 ティック = 0.1 秒、
1 秒に約 10 回になる。「数字の変わり方が目で追える速さ」から選んだ値で、計算で決まる値ではない。
空ループではなく時間待ちで速さを決めるので、ホストの CPU の速さに関係なく同じ速さで数える。
Task 1 は自分では待たず、Task 3 と交互に動くので Task 3 と同じ速さになる (§5)。
セマフォ用の `SEM_REST` と `SEM_HOLD` は §4.1 で扱う。

---

## 3. 画面の部品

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
- 新しいタスクは `cre_tsk` を呼んだ CPU に固定される (`tsk[].cpu = cpu_id()`)。Task 3 が CPU 0、Task 4 が CPU 1 で動くのはこのためである ([kernel.md](kernel.md))

### 3.2 show_count: 1 回数える

```c
static void
show_count(ID tskid, int row, UB attr)
{
	task_count[tskid]++;
	print_dec_at(row, COL_COUNT, task_count[tskid], 8, attr);
}
```

- `task_count[tskid]` を 1 増やし、8 桁の右寄せで `COL_COUNT` 列に書く。8 桁は、1 秒に約 10 回数えても 10^8 / 10 秒 = 約 115 日あふれない幅である
- Task 1、2、3 が呼ぶ。Task 4 は数えるだけで表示しない
- `print_dec_at` は 1 回ずつシステムコールになる。カーネルの中で画面に書くので、2 つの CPU の書き込みはカーネルロックで順番に並ぶ ([smp.md §5.4](smp.md#54-画面出力にもロックは-1-つで足りる))

### 3.3 draw_screen: 変わらない部分を描く

```c
static void
draw_screen(void)
{
	print_at(0, 2, "TinyITRON/386 SMP (2 CPU)", ATTR_WHITE);
	print_at(0, 56, "[Ctrl+C to quit]", ATTR_GREY);
	print_at(2, 4, "Timer tick =", ATTR_GREY);

	print_at(ROW_TASK1, 2, "CPU 0", ATTR_CYAN);
	print_at(ROW_TASK1, 9, "Task 1  #", ATTR_CYAN);
	print_at(ROW_TASK3, 9, "Task 3  #", ATTR_CYAN);
	print_at(ROW_TASK2, 2, "CPU 1", ATTR_MAGENTA);
	print_at(ROW_TASK2, 9, "Task 2  #", ATTR_MAGENTA);
	print_at(ROW_TASK4, 9, "Task 4  >", ATTR_MAGENTA);
	print_at(ROW_TASK4, COL_INPUT, "_", ATTR_YELLOW);
	print_at(ROW_SHARED, 2, "shared_count", ATTR_GREY);

	print_at(24, 2, "Copyright (c) 2000-2026 t-ishii66. All rights reserved.",
		 ATTR_GREY);
}
```

Task 1 が起動時に 1 回だけ呼び、ラベルなど以後変わらない部分を描く。描き終えた画面は [demo.md](demo.md) にある。

- 画面を消す処理はない。カーネルの `video_init()` (i386/video.c) が起動時に画面を消し、ハードウェアのカーソルも隠している。起動時のメッセージも出さないので、消すものがない
- `Task 4  >` の後ろの黄色の `_` は、次の文字が入る位置の目印である。ハードウェアのカーソルの代わりに `kbd_task` が動かす (§6.2)

---

## 4. セマフォのデモ (Task 2 と Task 3 が共有)

### 4.1 SEM_REST / SEM_HOLD と SEM_USER

```c
#define SEM_REST	10
#define SEM_HOLD	20

typedef struct {
	int	row;
	UB	attr;
	BOOL	have_sem;
	INT	loops;
} SEM_USER;
```

Task 2 (CPU 1) と Task 3 (CPU 0) は同じ関数 `semaphore_step()` でセマフォ 1 を取り合う。タスクごとに違う部分を 1 つの構造体にまとめたのが `SEM_USER` である。

| フィールド | Task 3 | Task 2 | 意味 |
|---|---|---|---|
| `row` | `ROW_TASK3` (5) | `ROW_TASK2` (7) | `sem 1: wait` / `sem 1: LOCK` を書く行 |
| `attr` | `ATTR_CYAN` | `ATTR_MAGENTA` | 持っている間に書く `shared_count` の色 |
| `have_sem` | `FALSE` | `FALSE` | いまセマフォを持っているか |
| `loops` | 0 | 0 | 休み始めてから / 持ってからのループの回数 |

構造体はタスク関数のローカル変数 (ユーザースタックの上) なので、2 つのタスクの状態は混ざらない。
各タスクは `SEM_REST` = 10 ループ休んでから `wai_sem` で取り、`SEM_HOLD` = 20 ループ持ってから `sig_sem` で返す。

値そのものは決め打ちだが、**持つ時間を休む時間より長くする** (`SEM_HOLD` > `SEM_REST`) ことには意味がある。
相手が返してから次に欲しくなるまでが 10 ループ、相手が持っているのが 20 ループなので、欲しくなったときには相手がまだ持っていて、毎回 `wai_sem` で待つことになる。
待つ時間は 20 − 10 = 10 ループ、1 ループ 6 ティックで 60 ティック (約 1 秒) で、画面で `sem 1: wait` が読める長さである。

### 4.2 semaphore_step

```c
static void
semaphore_step(SEM_USER *u)
{
	u->loops++;
	if (!u->have_sem) {
		if (u->loops < SEM_REST)
			return;
		print_at(u->row, COL_SEM, "sem 1: wait", ATTR_RED);
		wai_sem(SEM_ID);
		print_at(u->row, COL_SEM, "sem 1: LOCK", ATTR_YELLOW);
		u->have_sem = TRUE;
		u->loops = 0;
	} else {
		shared_count++;
		print_dec_at(ROW_SHARED, COL_COUNT, shared_count, 8, u->attr);
		if (u->loops < SEM_HOLD)
			return;
		sig_sem(SEM_ID);
		print_at(u->row, COL_SEM, "           ", ATTR_GREY);
		u->have_sem = FALSE;
		u->loops = 0;
	}
}
```

タスクのループ 1 回につき 1 回呼ばれ、`loops` を 1 増やしてから、持っているかどうかで 2 つに分かれる。

1. **持っていない**: 1〜9 回目は休むだけで戻る。10 回目に赤で `sem 1: wait` と書いてから `wai_sem(1)` を呼ぶ。
   空いていれば (`semcnt` が 1) `sys_wai_sem()` は `semcnt` を 0 にしてすぐ戻る。相手が持っていれば (`semcnt` が 0)、`make_wait()` でタスクを待ち (`TTW_SEM`) にし、
   このタスクはここで止まる。戻ってきたら黄色で `sem 1: LOCK` と書き、`loops` を 0 から数え直す
2. **持っている**: `shared_count` を 1 増やし、持っているタスクの色で表示する。20 回目に `sig_sem(1)` で返し、`sem 1: LOCK` を 11 個の空白で消す

- 1 回持つあいだに `shared_count` は 20 増える (取った回には増やさず、続く 20 回で 1 ずつ)。`shared_count` の色で、最後に増やしたのがどちらの CPU のタスクかがわかる
- `sig_sem` を呼んだとき相手が `wai_sem` で待っていれば、`sys_sig_sem()` は `semcnt` を増やさずに、待っているタスクを `make_ready()` で直接実行可能にする。
  セマフォは相手に直接渡り、相手の `wai_sem` は `E_OK` で戻る。相手は**もう一方の CPU** のタスクである
- 待ちが解けた相手の CPU が動き出すのは、その CPU で次にカーネルから出るときである。相手の CPU は待ちの間アイドルタスクを動かしているので、
  遅くとも約 8.4 ms 後の APIC タイマー割り込み (CPU 0 ならそれより早く来る PIT 割り込みのこともある) の出口で、`switch_task()` が `switch_request[]` に気づいて切り替える ([smp.md §4.1](smp.md#41-なぜ必要か))
- `wai_sem` の戻り値は見ていない。待ちに入ったときに `sys_wai_sem()` が返した `E_OK` がタスクの保存フレームの EAX に入っており、このカーネルでは待ちが必ず正常に終わるので、
  待ちから戻ったタスクにもそのまま `E_OK` が見える ([kernel.md](kernel.md))
- セマフォ 1 は CPU 0 の Task 1 が作る (§5)。Task 2 が初めて `wai_sem` を呼ぶのは 10 回目のループ (約 1 秒後) なので、そのときにはとうに作られている

---

## 5. Task 1 と Task 3 (CPU 0): 交互に動く

### 5.1 first_task (Task 1)

```c
void
first_task(VP_INT exinf)
{
	T_CSEM	csem;

	csem.sematr = TA_TFIFO;
	csem.isemcnt = 1;
	csem.maxsem = 1;
	cre_sem(SEM_ID, &csem);

	new_task(3, usr_main, TMAX_TPRI - 1);
	draw_screen();

	for (;;) {
		show_count(1, ROW_TASK1, ATTR_CYAN);
		wup_tsk(3);
		slp_tsk();
	}
}
```

`main()` が CPU 0 で作る最初のタスク (優先度 `TMAX_TPRI - 1` = 15) である。

- **セマフォ 1**: `isemcnt = 1` (最初は空いている)、`maxsem = 1` でバイナリセマフォ。`sys_cre_sem()` が見るのは `isemcnt` だけで、`maxsem` と `sematr` は μITRON の形に合わせて書いてある。
  待つタスクは 1 つしかないので、待ち行列の順番 (`TA_TFIFO`) も効かない
- **Task 3**: Task 1 と同じ優先度 15。`cre_tsk` で実行可能になっても、同じ優先度の Task 1 が先に実行可能になっていたので Task 1 は追い出されない ([kernel.md](kernel.md))
- ループ 1 回は「数える → Task 3 を起こす → 眠る」で、自分では時間を待たない。Task 1 が止まっている間は、必ず Task 3 が動いている (か、Task 3 が待っている)

### 5.2 usr_main (Task 3)

```c
void
usr_main(VP_INT exinf)
{
	SEM_USER	u = { ROW_TASK3, ATTR_CYAN, FALSE, 0 };

	slp_tsk();
	for (;;) {
		show_count(3, ROW_TASK3, ATTR_CYAN);
		semaphore_step(&u);
		dly_tsk(STEP_PAUSE);
		wup_tsk(1);
		slp_tsk();
	}
}
```

ループ 1 回は「数える → セマフォの 1 ステップ → 6 ティック休む → Task 1 を起こして眠る」である。関数名が `usr_main` なのは v0.0.1 の名前を引き継いだためである。

`wup_tsk` と `slp_tsk` で番を渡し合う流れは次のとおりである ([kernel.md](kernel.md))。

| 順 | Task 1 | Task 3 | 説明 |
|---:|---|---|---|
| 1 | 数える、`wup_tsk(3)` | (実行可能、まだ一度も動いていない) | Task 3 は眠っていないので、起床要求が `tsk[3].wupcnt` に 1 たまる |
| 2 | `slp_tsk()` で待つ | 動き出す。最初の `slp_tsk()` | `wupcnt` が 1 なので、それを 0 にして待たずに戻る |
| 3 | (待ち) | 数える、セマフォ、`dly_tsk(6)` で待つ | CPU 0 は 6 ティックのあいだアイドルの Task 5 を動かす |
| 4 | (待ち) | `wup_tsk(1)`、`slp_tsk()` で待つ | Task 1 は `TTW_SLP` で眠っているので、`make_ready()` で起きる |
| 5 | 数える、`wup_tsk(3)`、`slp_tsk()` | (起きる) | 以後 3〜5 の繰り返し |

- 最初の `slp_tsk()` は、Task 3 が動き出す前に Task 1 が送った 1 回目の `wup_tsk(3)` を受け取るためにある。これがないと、その起床要求が `wupcnt` に残ったままになり、
  Task 3 のループの `slp_tsk()` が 1 回だけ待たずに戻って、交互の順番がずれる
- `wup_tsk` の直後は、起こした側がまだ走り続ける。同じ優先度なので追い出されず、続く `slp_tsk()` で待ちに入ったときに CPU 0 が相手に切り替わる
- 1 回の往復で `dly_tsk(6)` を 1 回通るので、Task 1 と Task 3 はどちらも 6 ティックに 1 回 (1 秒に約 10 回) 数える。Task 1 が先に数えるので一瞬だけ 1 つ先に進むが、2 つの数字はほぼいつも揃っている
- Task 3 が `wai_sem` で待つと (§4.2)、Task 1 も Task 3 の `wup_tsk(1)` を待ったまま止まる。その約 1 秒、CPU 0 ではアイドルの Task 5 だけが動き、
  画面では Task 1 と Task 3 の数字がそろって止まる

---

## 6. Task 2 と Task 4 (CPU 1)

### 6.1 second_task (Task 2)

```c
void
second_task(VP_INT exinf)
{
	T_CDTQ		cdtq;
	SEM_USER	u = { ROW_TASK2, ATTR_MAGENTA, FALSE, 0 };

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

- **データキュー 1**: `dtq = NULL` は必須で、`sys_cre_dtq()` は常にカーネルの `dtq_area[]` (1 つのキューに 16 語) を使う。`dtqcnt` = 16 はその上限いっぱいである。
  Task 4 が動く前に打たれたキーをためておく数で、普通に打つ分には足りる。あふれたキーは `sys_ipsnd_dtq()` が捨てる
- **Task 4**: 優先度 `TMIN_TPRI` = 1 (最高)。データキューを Task 4 より先に作るのは、Task 4 が `set_key_dtq(1)` で割り込みハンドラにこの番号を教えた瞬間からキーが送られてくるためである
- `cre_tsk(4)` のシステムコールの出口で、CPU 1 は優先度の高い Task 4 に切り替わる。Task 2 はそのあいだ実行可能のまま待たされ、Task 4 が `rcv_dtq` で待ちに入ると戻ってくる
- ループは「数える → セマフォの 1 ステップ → 6 ティック休む」で、Task 3 から `wup_tsk` / `slp_tsk` を除いた形である。`dly_tsk(6)` のあいだ CPU 1 はアイドルの Task 6 を動かす。
  `dly_tsk` の待ちを解くのは CPU 0 の `sched_tick()` で、CPU 1 は次の APIC タイマー割り込み (約 8.4 ms 以内) の出口で Task 2 に切り替わる

### 6.2 kbd_task (Task 4)

```c
void
kbd_task(VP_INT exinf)
{
	INT	len = 0;
	VP_INT	data;
	char	s[2];

	set_key_dtq(KEY_DTQ_ID);

	for (;;) {
		rcv_dtq(KEY_DTQ_ID, &data);
		task_count[4]++;

		if ((char)data == '\r' || len == INPUT_MAX) {
			for (; len > 0; len--)
				print_at(ROW_TASK4, COL_INPUT + len, " ", ATTR_YELLOW);
		} else if ((char)data == '\b') {
			if (len > 0)
				len--;
		} else {
			s[0] = (char)data;
			s[1] = '\0';
			print_at(ROW_TASK4, COL_INPUT + len, s, ATTR_YELLOW);
			len++;
		}
		print_at(ROW_TASK4, COL_INPUT + len, "_ ", ATTR_YELLOW);
	}
}
```

押したキーを `Task 4  >` の後ろに表示する (エコー)。キーは CPU 0 で読まれ (IRQ 1 は CPU 0 にしか来ない)、データキューを通って CPU 1 のこのタスクに届く。

- `set_key_dtq(1)` は `keyboard.c` の `key_dtq_id` に 1 を書く。それまで `key_dtq_id` は 0 で、`key_intr()` はキーを捨てる
- `rcv_dtq(1, &data)` は、キューが空なら待ちに入る (`TTW_RDTQ`)。CPU 0 のキーボード割り込みが `sys_ipsnd_dtq()` で `data` に文字を書いて起こす ([interrupt.md §12](interrupt.md#12-キーボード-irq-1)、[code-smp.md](code-smp.md))。
  CPU 1 が切り替わるのは、CPU 1 で次にカーネルから出るとき (Task 2 のシステムコールか、遅くとも約 8.4 ms 後の APIC タイマー割り込み、[smp.md §4.1](smp.md#41-なぜ必要か)) である
- データキューは 1 語 (`VP_INT`) を運ぶので、`(char)` で 1 文字に戻す。`task_count[4]` は受け取ったキーの数で、画面には出さない
- `len` は行に並んでいる文字の数で、次の文字を書く列は `COL_INPUT + len` である。文字の扱いは 3 通りある
  - Enter (`'\r'`)、または 59 文字たまった後の次のキー: 1〜`len` 文字目の位置を空白で消して `len` を 0 に戻す。0 文字目の位置は直後のマーカーが上書きする。
    59 文字の後のキーは、Enter 以外でも表示されずに捨てられる
  - Backspace (`'\b'`): `len` を 1 減らすだけ。文字を消すのは最後の `"_ "` である
  - それ以外: その文字を書いて `len` を 1 増やす。Tab (0x09) や Esc (0x1B) もそのまま書くので、VGA のフォント (コードページ 437) の記号 (○、← など) が出る
- 最後に `"_ "` (マーカーと空白の 2 文字) を次の位置に書く。マーカーを 1 つ右へ進めるときは前のマーカーを文字が上書きし、Backspace で 1 つ戻るときは消した文字をマーカーが、
  古いマーカーを空白が上書きするので、どの場合もこの 1 回で済む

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
その CPU の他のタスクがすべて待っていても `schedule()` が必ず選べるタスクがあるように置く ([kernel.md](kernel.md))。
このデモでは、`dly_tsk(6)` の間と、`wai_sem` で待っている約 1 秒の間に動く。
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

## 9. 起動からの動き

### 9.1 最初の 1 秒

`main()` は `kernel_lock()` を取ったまま Task 1 と Task 5 を作り、`smp_start_ap()` で CPU 1 を起こす。
CPU 1 は start.s から `ap_main()` に入るが、`kernel_lock()` で回って待つ。
CPU 0 が `run_first_task(0)` → `intr_resume` でロックを放して Task 1 に入った直後に、CPU 1 がロックを取り、Task 2 と Task 6 を作って Task 2 に入る。
そのため、Task 1 と Task 2 はほぼ同時に動き出す。

CPU 0 では Task 1 と Task 3 が §5.2 の表の順で交互に、CPU 1 では Task 2 が (Task 4 を作って待ちに入らせた後) 単独で、どちらも 6 ティックごとに数える。
最初の 9 ループ (約 0.9 秒) はセマフォの休みの途中で、3 つのカウンタが 1 秒に約 10 ずつ増えるだけである。

### 9.2 セマフォの取り合い

10 ループ目 (約 1 秒後) に、Task 2 と Task 3 がほぼ同時に `wai_sem(1)` を呼ぶ。先にカーネルロックを取って `sys_wai_sem()` に入った方が取り、もう一方は待つ。
どちらが先かは起動のタイミングで決まり、QEMU で何度か動かすと、実行ごとに Task 2 のことも Task 3 のこともある。
最初に負けた方は、相手が 20 ループ持ち終えるまで約 2 秒待つ。以後は §4.1 のとおりの繰り返しになる。

| 区間 (1 区間 = 20 ループ = 約 2 秒) | Task 3 (CPU 0) | Task 2 (CPU 1) |
|---|---|---|
| A | `LOCK`: 持って 20 回 `shared_count` を増やす | 10 ループ休み → `wait` で約 1 秒止まる |
| B | 10 ループ休み → `wait` で約 1 秒止まる | `LOCK`: 持って 20 回 `shared_count` を増やす |

- 1 周は 2 区間、約 4 秒である。どちらのタスクも、1 周のうち約 1 秒は止まっているので、数える速さは平均すると 1 秒に約 7.5 回になる。
  止まる間は Task 3 側なら Task 1 も止まる (§5.2)
- `shared_count` は、いつもどちらかが持って 1 ループに 1 ずつ増やしているので、1 秒に約 10 ずつ途切れずに増える。色は 2 秒ごとに水色 (Task 3) と赤紫 (Task 2) で入れ替わる
- 返した側の `sig_sem` が、もう一方の CPU で待っているタスクを起こす。CPU をまたいだ待ちと起床が、このデモでいちばん見てほしいところである

QEMU の画面を 0.5 秒ごとに読むと、たとえば次のように変わる (`timer_ticks` の値と各行の数字)。

```
tick  Task 1  Task 3  sem (Task 3)   Task 2  sem (Task 2)   shared_count
 220      37      37                     17  sem 1: LOCK              27
 251      40      40  sem 1: wait        22  sem 1: LOCK              32
 282      40      40  sem 1: wait        27  sem 1: LOCK              37
 313      42      42  sem 1: LOCK        32                           42
 344      48      48  sem 1: LOCK        38                           48
 375      53      53  sem 1: LOCK        40  sem 1: wait              53
 406      58      58  sem 1: LOCK        40  sem 1: wait              58
 437      63      63                     43  sem 1: LOCK              63
```

この実行では Task 3 が最初に取ったので、Task 2 が最初の約 2 秒を待った分、Task 2 の数字が小さい。`sem 1: wait` の間は、その行の数字 (CPU 0 なら Task 1 も) が止まり、
`shared_count` は止まらずに増え続けている。

---

## 関連ドキュメント

- [demo.md](demo.md) — 画面の見方、タスクの役割、数値の根拠
- [kernel.md](kernel.md) — タスクの状態、`slp_tsk` / `wup_tsk`、`dly_tsk`、セマフォ・データキュー
- [interrupt.md](interrupt.md) — Ring 3 への入り方、システムコール、キーボード割り込み
- [smp.md](smp.md) — 2 つの CPU、APIC タイマー、カーネルロック
- [boot.md](boot.md) — メモリマップとページング (ユーザーページ)
- [debug.md](debug.md) — GDB で `shared_count` や `tsk[]` を見る
- 前の章: [code-smp.md](code-smp.md) (コードを読む 6: 2 つ目の CPU とキーボード)
- 読む順番と地図: [code.md](code.md)
