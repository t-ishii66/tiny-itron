# コードを読む 4: タスクとスケジューラ

ITRON の型と定数 (`itron.h`)、TCB (`kernel.h`)、タスクの状態を変える関数とスケジューラ (`sched.c`)、
タスク管理のサービスコール (`sys_tsk.c`) を、関数ごとに引用して読む。
仕組みの全体像は [kernel.md](kernel.md) にある。この章は、その仕組みがコードのどの行で起きているかを追う。

| ファイル | 行数 | 役割 |
|---|---:|---|
| `include/itron.h` | 159 | ITRON の型・エラーコード・状態・パケット・機能コード。カーネルとユーザータスクが共有する |
| `kernel/kernel.h` | 78 | TCB `T_TSK`、ID の上限、カーネル内部の関数の宣言 |
| `kernel/sched.c` | 170 | タスクの状態遷移、待ち行列の先頭探し、タイムアウト、スケジューラ |
| `kernel/sys_tsk.c` | 81 | `cre_tsk`、`act_tsk`、`slp_tsk`、`wup_tsk`、`dly_tsk` のカーネル側 |

---

## 1. include/itron.h: 型と定数

`itron.h` はカーネル (`kernel/`、`i386/`) とユーザー側 (`kernel/user.c`、`lib/lib.c`) の両方が include する。
名前と値は μITRON 4.0 仕様に合わせ、このカーネルが実装する分だけを定義している。

### 1.1 データ型

```c
typedef signed char	B;
	...
typedef unsigned long	UW;

typedef void		*VP;
typedef void		(*FP)();
typedef int		INT;
typedef unsigned int	UINT;
typedef INT		BOOL;
typedef INT		FN;
typedef INT		ER;
	...
typedef INT		VP_INT;
typedef INT		ER_UINT;
```

- `B`・`H`・`W` (符号付き 8・16・32 ビット) と `UB`・`UH`・`UW` (符号なし) はビット幅を名前に持つ型である。`-m32` の GCC では `long` も 32 ビットなので、`W` / `UW` は 32 ビットになる
- `INT` / `UINT` は「その CPU で自然な大きさ」の整数で、i386 では 32 ビットである。
  `ER`・`ID`・`PRI`・`TMO`・`ATR`・`STAT`・`SIZE`・`RELTIM` など意味ごとの型は、すべてこのどちらかの別名にすぎない。
  型を分けるのは、宣言を読んだだけで「この引数はタスク ID」「これはティック数」とわかるようにするためである
- `VP_INT` は「ポインタまたは整数」を入れる型である。i386 ではポインタも `int` も 4 バイトなので `INT` にしてある。
  システムコールの引数はレジスタ (4 バイト) で運ぶので、`syscall_dispatch()` の引数はすべて `VP_INT` で受ける ([code-ipc.md](code-ipc.md))
- `ER_UINT` は「負ならエラーコード、0 以上なら符号なしの値」を返す型で、`trcv_mbf` (受け取ったバイト数) が使う
- `TMO` が符号付き (`INT`) なのは、`TMO_FEVR` = -1 を入れるためである。`RELTIM` (`dly_tsk` の引数) は負にならないので `UINT`

### 1.2 エラーコード・属性・状態

```c
#define E_OK		0
#define E_NOSPT		(-9)
#define E_TMOUT		(-50)

#define TA_HLNG		0x00
#define TA_ACT		0x02
#define TA_TFIFO	0x00
```

エラーコードの値は μITRON 4.0 の仕様値である。このカーネルが返すのは 3 つだけで、
`E_NOSPT` は `syscall_dispatch()` が知らない機能コードに返し、`E_TMOUT` は「ポーリングで取れなかった」
「時間切れ」「バッファが一杯」に使う。`E_ID` などを定義していないのは、ID や引数の誤りを検出しないからである
([kernel.md §8](kernel.md#8-μitron-40-仕様との違い))。

`TA_HLNG` と `TA_TFIFO` は値が 0 で、コードはこの 2 つを調べない。「C で書いたタスク」「先着順」が
唯一の選択肢なので、パケットに書く側 (`main.c`、`user.c`) が意図を示すためだけにある。
カーネルが実際にビットを見る属性は `TA_ACT` (`sys_cre_tsk()`、§4.1) だけである。

```c
#define TTS_NON		0x00
#define TTS_RUN		0x01
	...
#define TTW_RMBF	0x0200

#define TMO_POL		0
#define TMO_FEVR	(-1)

#define TMIN_TPRI	1
#define TMAX_TPRI	16
```

| 定数 | 値の根拠 |
|---|---|
| `TTS_*` | 仕様の値 (`ref_tsk` が返す `tskstat` のビット)。`TTS_NON` = 0 だけはこのカーネルが足したもので、`.bss` に置いた `tsk[]` がゼロクリアされた状態がそのまま「未生成」になるように 0 を選んである |
| `TTW_*` | 仕様の値 (`tskwait` のビット)。0x0008 (`TTW_FLG`)、0x0010 (`TTW_SDTQ`) などが飛んでいるのは、実装していない待ちの値だからである |
| `TMO_POL` / `TMO_FEVR` | 仕様の値。0 は「待たない」、-1 は「永久に待つ」。単位はティック ([kernel.md §6.1](kernel.md#61-ティック)) |
| `TMIN_TPRI` / `TMAX_TPRI` | 優先度の範囲。1 が最高。16 は自由に選んだ値で、デモは 1 (Task 4)、15 (Task 1〜3)、16 (アイドル) の 3 つを使う |

`TTS_*` と `TTW_*` の意味は [kernel.md §2](kernel.md#2-タスクの状態) の表にある。

### 1.3 パケット

オブジェクトを生成するサービス (`cre_*`) は、属性や大きさを 1 つの構造体 (パケット) にまとめて受け取る。

```c
typedef struct t_ctsk {
	ATR	tskatr;
	VP_INT	exinf;
	FP	task;
	PRI	itskpri;
	SIZE	stksz;
	VP	stk;
} T_CTSK;
```

`T_CSEM`・`T_CDTQ`・`T_CMBF` も同じ形で、フィールドは次のとおりである。
「カーネルが読むか」の列が空欄のフィールドは、仕様に合わせて置いてあるがコードはどこでも読まない。

| パケット | フィールド | 意味 | カーネルが読む場所 |
|---|---|---|---|
| `T_CTSK` | `tskatr` | `TA_HLNG`、必要なら `\| TA_ACT` | `sys_cre_tsk()` |
| | `exinf` | タスクの関数に渡す引数 | `proc_setup()` (ユーザースタックに積む) |
| | `task` | タスクの関数 (入口) | `proc_setup()` (フレームの EIP) |
| | `itskpri` | 最初の優先度 | `sys_cre_tsk()` |
| | `stksz` / `stk` | ユーザースタックの大きさと場所。`stk` = `NULL` ならカーネルの `user_stack[]` を使う | `proc_setup()` |
| `T_CSEM` | `sematr` | `TA_TFIFO` | |
| | `isemcnt` | 最初の資源の数 | `sys_cre_sem()` |
| | `maxsem` | 資源の最大数 (超えても検出しない) | |
| `T_CDTQ` | `dtqatr` | `TA_TFIFO` | |
| | `dtqcnt` | 入るデータの個数 (ワード) | `sys_cre_dtq()` |
| | `dtq` | 領域。`NULL` ならカーネルの `dtq_area[]` | `sys_cre_dtq()` |
| `T_CMBF` | `mbfatr` | `TA_TFIFO` | |
| | `maxmsz` | 最大メッセージ長 (超えても検出しない) | |
| | `mbfsz` / `mbf` | 領域の大きさと場所。`NULL` ならカーネルの `mbf_area[]` | `sys_cre_mbf()` |

`proc_setup()` は [code-entry.md](code-entry.md)、`sys_cre_sem()` などは [code-ipc.md](code-ipc.md) で読む。

### 1.4 機能コード

ユーザータスクは、どのサービスを呼ぶかを「機能コード」で EAX に入れて `int $0x99` を実行する。

```c
#define TFN_CRE_TSK		(-0x05)
	...
#define TFN_EXD_VGA_CURSOR	(-0xea)
```

| 機能コード | 値 | ユーザー側 (`lib/lib.c`) | カーネル側 |
|---|---:|---|---|
| `TFN_CRE_TSK` | -0x05 | `cre_tsk` | `sys_cre_tsk` |
| `TFN_ACT_TSK` | -0x07 | `act_tsk` | `sys_act_tsk` |
| `TFN_SLP_TSK` | -0x11 | `slp_tsk` | `sys_slp_tsk` |
| `TFN_WUP_TSK` | -0x13 | `wup_tsk` | `sys_wup_tsk` |
| `TFN_DLY_TSK` | -0x19 | `dly_tsk` | `sys_dly_tsk` |
| `TFN_CRE_SEM` | -0x21 | `cre_sem` | `sys_cre_sem` |
| `TFN_SIG_SEM` | -0x23 | `sig_sem` | `sys_sig_sem` |
| `TFN_WAI_SEM` | -0x25 | `wai_sem` | `sys_wai_sem` |
| `TFN_POL_SEM` | -0x26 | `pol_sem` | `sys_pol_sem` |
| `TFN_CRE_DTQ` | -0x31 | `cre_dtq` | `sys_cre_dtq` |
| `TFN_RCV_DTQ` | -0x39 | `rcv_dtq` | `sys_rcv_dtq` |
| `TFN_CRE_MBF` | -0x89 | `cre_mbf` | `sys_cre_mbf` |
| `TFN_PSND_MBF` | -0x8e | `psnd_mbf` | `sys_psnd_mbf` |
| `TFN_TRCV_MBF` | -0x93 | `trcv_mbf` | `sys_trcv_mbf` |
| `TFN_EXD_VGA_WRITE` | -0xe3 | `print_at` | `sys_print_at` |
| `TFN_EXD_VGA_DEC` | -0xe4 | `print_dec_at` | `sys_print_dec_at` |
| `TFN_EXD_VGA_CLEAR` | -0xe5 | `clear_screen` | `sys_clear_screen` |
| `TFN_EXD_VGA_FILL` | -0xe6 | `fill_at` | `sys_fill_at` |
| `TFN_EXD_SET_KEY_DTQ` | -0xe8 | `set_key_dtq` | `sys_set_key_dtq` |
| `TFN_EXD_VGA_CURSOR` | -0xea | `set_cursor` | `sys_set_cursor` |

- -0x05〜-0x93 は μITRON 4.0 仕様が各サービスに割り当てた値である。飛び飛びなのは、間のサービス (`del_tsk` = -0x06 など) を実装していないからである
- -0xe3 以降は実装に任された範囲で、このカーネル独自の拡張サービスに使う。値は v0.0.1 と同じにしてある (値そのものに意味はない)
- `ipsnd_dtq` には機能コードがない。割り込みハンドラ (`key_intr()`、keyboard.c) がカーネルの中から `sys_ipsnd_dtq()` を直接呼ぶからである

### 1.5 サービスコールの宣言

```c
ER	cre_tsk(ID tskid, const T_CTSK *pk_ctsk);
	...
ER_UINT	trcv_mbf(ID mbfid, VP msg, TMO tmout);
```

ファイルの最後は、ユーザータスクが呼ぶ 14 個のサービスコールのプロトタイプである。
本体はカーネルではなく `lib/lib.c` にあり、どれも `int $0x99` を実行するだけのスタブである ([code-ipc.md](code-ipc.md))。
カーネルの中の実体は `sys_` を付けた名前 (`sys_cre_tsk` など) で、`kernel.h` が宣言する。
名前を分けてあるので、カーネルのコードが誤ってユーザー側のスタブを呼ぶことはない。

---

## 2. kernel/kernel.h: TCB とカーネル内部の宣言

### 2.1 ID の上限

```c
#define MAX_TSKID	16
#define NUM_CPUS	2

#define MAX_SEMID	4
#define MAX_DTQID	4
#define MAX_MBFID	4
```

- `MAX_TSKID` = 16 は自由に選んだ値である。デモが使うタスクは 6 個 (1〜6) で、残りは実験用に空けてある。
  16 個なら毎回 `tsk[]` 全体を調べても十分速い ([kernel.md §4.2](kernel.md#42-order-による先着順))
- `NUM_CPUS` = 2 は QEMU の `-smp 2` (`run.sh`) に合わせた値である
- `MAX_SEMID` などの 4 も自由に選んだ値で、デモはセマフォ 1、データキュー 2、メッセージバッファ 1 を使う

配列はどれも「上限 + 1」の大きさで宣言する (`tsk[MAX_TSKID + 1]` など)。ID をそのまま添字にするためで、
添字 0 は使わない。ID 0 は「該当なし」を表す値として、`first_waiter()` の戻り値 (§3.6) や
起動直後の `run_tskid[]` (§3.1) に使われる。

### 2.2 T_TSK

```c
typedef struct {
	STAT		tskstat;
	UINT		tskwait;
	ID		wobjid;
	VP		wait_buf;
	PRI		tskpri;
	int		cpu;
	UINT		order;
	UINT		wupcnt;
	TMO		lefttmo;
	unsigned long	kern_esp;
} T_TSK;
```

各フィールドの意味は [kernel.md §3](kernel.md#3-tcb-タスク管理ブロック) の表にある。
コードを読むときに必要なのは、「誰が書いて誰が読むか」と「いつ意味を持つか」である。

| フィールド | 書く関数 | 読む関数 | 意味を持つとき |
|---|---|---|---|
| `tskstat` | `make_ready`、`make_wait`、`schedule`、`sys_cre_tsk` (`TTS_DMT`) | ほぼ全部 | 常に |
| `tskwait` | `make_wait` (`make_ready` が 0 に戻す) | `first_waiter`、`sched_tick`、`sys_wup_tsk` | `TTS_WAI` の間 |
| `wobjid` | `make_wait` | `first_waiter` | `TTS_WAI` の間 |
| `wait_buf` | `sys_rcv_dtq`、`sys_trcv_mbf` | `sys_ipsnd_dtq`、`sys_psnd_mbf` | `TTW_RDTQ` / `TTW_RMBF` で待つ間 |
| `tskpri` | `sys_cre_tsk` | `runs_before` | 常に |
| `cpu` | `sys_cre_tsk` | `schedule` | 常に |
| `order` | `make_ready`、`make_wait` | `first_waiter`、`runs_before` | `TTS_RDY` / `TTS_RUN` / `TTS_WAI` |
| `wupcnt` | `sys_cre_tsk` (0)、`sys_slp_tsk`、`sys_wup_tsk` | `sys_slp_tsk` | 常に |
| `lefttmo` | `make_wait`、`sched_tick` | `sched_tick` | `TTS_WAI` の間 |
| `kern_esp` | `proc_setup`、`switch_task` (proc.c) | `switch_task`、`proc_set_return`、`run_first_task` | 実行していない間 |

- `make_ready()` は `tskwait` だけを 0 に戻し、`wobjid`・`lefttmo`・`wait_buf` には前の待ちの値を残す。
  これらを読む関数はどれも先に `tskstat == TTS_WAI` を確かめるので、残った値が使われることはない。
  GDB で `print tsk[1]` を見たときに、待っていないのに `wobjid` が 1 のままでも異常ではない
- フィールドはすべて 4 バイトなので、`T_TSK` は 10 × 4 = 40 バイト、`tsk[]` は 17 × 40 = 680 バイト (0x2a8) になる
  (`nm -S i386/_kernel` で確かめられる)
- `kern_esp` だけが i386 に依存するフィールドで、書くのも読むのも `i386/proc.c` である ([code-entry.md](code-entry.md))

### 2.3 グローバル変数と関数の宣言

```c
extern T_TSK	tsk[MAX_TSKID + 1];
extern ID	run_tskid[NUM_CPUS];
extern int	switch_request[NUM_CPUS];
```

3 つの変数の実体は `sched.c` にある (§3.1)。残りは関数の宣言で、ファイルごとにまとめてある。

| 宣言の区切り | 関数 | 読む章 |
|---|---|---|
| `sched.c` | `make_ready`、`make_wait`、`release_wait`、`first_waiter`、`running_task`、`schedule`、`sched_tick` | この章 §3 |
| `sys_tsk.c` | `sys_cre_tsk` 〜 `sys_dly_tsk` | この章 §4 |
| `sys_sem.c` ほか | `sys_cre_sem` 〜 `sys_trcv_mbf` (`sys_ipsnd_dtq` を含む) | [code-ipc.md](code-ipc.md) |
| i386/ が提供 | `cpu_id` (smp.c)、`proc_setup`、`proc_set_return` (proc.c) | [code-smp.md](code-smp.md)、[code-entry.md](code-entry.md) |

`kernel.h` が宣言する i386 側の関数は、この 3 つだけである。`kernel/` のほかのコードで i386 に触れるのは、画面出力 (`video.h`) と `key_dtq_id` (keyboard.c) を使う `syscall.c` だけである ([code-ipc.md](code-ipc.md))。
`syscall_dispatch()` はここで宣言されていない。呼び出し元の `i386/interrupt.c` が自分で宣言している。

---

## 3. kernel/sched.c: 状態遷移とスケジューラ

`sched.c` には連結リストがない。レディキューも待ち行列も、`tsk[]` の `tskstat` / `tskwait` / `wobjid` の値と、
並んだ順番を表す `order` だけで表す ([kernel.md §4.2](kernel.md#42-order-による先着順))。
`sched.c` の関数はすべてカーネルロック `kernel_lk` を持った状態で呼ばれる。
入口で取ったロックを出口まで持ち続けるからで ([smp.md §5](smp.md#5-カーネルロック))、関数の中でロックを扱う必要はない。

### 3.1 グローバル変数

```c
T_TSK	tsk[MAX_TSKID + 1];
ID	run_tskid[NUM_CPUS];

int	switch_request[NUM_CPUS];

static UINT	order_counter;
```

4 つとも初期値を持たないので `.bss` に入り、start.s が起動時に 0 で埋める。

- `tsk[]`: すべて 0、つまり全タスクが `TTS_NON` (未生成) から始まる
- `run_tskid[cpu]`: その CPU で実行中のタスク ID。最初の `schedule()` までは 0 で、未使用の `tsk[0]` を指す。
  `tsk[0].tskstat` は `TTS_NON` のままなので、`schedule()` の最初の `if` (§3.11) は何もしない
- `switch_request[cpu]`: 1 なら「タスクの状態が変わったので、次にカーネルを出るとき `schedule()` を呼べ」という印。
  `switch_task()` (proc.c) が出口で見て 0 に戻す ([interrupt.md §11.2](interrupt.md#112-いつ切り替えるか))
- `order_counter`: `order` に書く通し番号の元。`static` なので `sched.c` の外からは見えない。
  2^32 回並ぶと一周するが、このカーネルは考慮しない (1 ティックに 10 回並んでも、一周まで 80 日以上かかる)

### 3.2 request_switch

```c
static void
request_switch(void)
{
	int	cpu;

	for (cpu = 0; cpu < NUM_CPUS; cpu++)
		switch_request[cpu] = 1;
}
```

状態が変わったら、変えた CPU だけでなく両方の CPU に切り替えの要求を立てる。
CPU 0 で動く割り込みハンドラが CPU 1 のタスクを起こすこと (キー入力で Task 4 が起きる、
PIT の `sched_tick()` が CPU 1 の `dly_tsk` を終わらせる) があるからである。
どちらの CPU のタスクが変わったかを区別しないので、関係のない CPU も `schedule()` を 1 回余分に実行する。
結果は同じタスクが選ばれるだけで、害はない。CPU 1 は次の APIC タイマー割り込み (約 8.4 ms 以内) の出口でこの要求に気づく
([smp.md §4](smp.md#4-apic-タイマー))。

### 3.3 make_ready

```c
void
make_ready(ID tskid)
{
	order_counter++;
	tsk[tskid].tskstat = TTS_RDY;
	tsk[tskid].tskwait = 0;
	tsk[tskid].order = order_counter;
	request_switch();
}
```

タスクを `TTS_RDY` にして、同じ優先度の列の最後尾に並べる。「最後尾」とは、新しい `order` が
いままでに配ったどの番号よりも大きいという意味である。呼び出し元は次の 4 つ。

| 呼び出し元 | 前の状態 |
|---|---|
| `sys_cre_tsk()` (`TA_ACT` 付き) | `TTS_NON` |
| `sys_act_tsk()` | `TTS_DMT` |
| `sys_wup_tsk()` | `TTS_WAI` (`TTW_SLP`) |
| `release_wait()` | `TTS_WAI` (それ以外の待ち) |

実行中 (`TTS_RUN`) のタスクに対して呼ばれることはない。どの呼び出し元も、相手の状態を確かめてから呼ぶからである。

### 3.4 make_wait

```c
void
make_wait(ID tskid, UINT tskwait, ID wobjid, TMO tmout)
{
	order_counter++;
	tsk[tskid].tskstat = TTS_WAI;
	tsk[tskid].tskwait = tskwait;
	tsk[tskid].wobjid = wobjid;
	tsk[tskid].lefttmo = tmout;
	tsk[tskid].order = order_counter;
	request_switch();
}
```

タスクを待ち状態にする。`(tskwait, wobjid)` の組が「どの待ち行列に並ぶか」を表し、
`order` がその列の中での順番になる。`make_ready()` と同じ `order_counter` を使うので、
待ち行列でもレディキューでも「番号が小さい = 先に並んだ」が成り立つ。

| 呼び出し元 | `tskwait` | `wobjid` | `tmout` |
|---|---|---|---|
| `sys_slp_tsk()` | `TTW_SLP` | 0 | `TMO_FEVR` |
| `sys_dly_tsk()` | `TTW_DLY` | 0 | `dlytim` |
| `sys_wai_sem()` | `TTW_SEM` | `semid` | `TMO_FEVR` |
| `sys_rcv_dtq()` | `TTW_RDTQ` | `dtqid` | `TMO_FEVR` |
| `sys_trcv_mbf()` | `TTW_RMBF` | `mbfid` | `tmout` |

`tskid` は常に `running_task()`、つまりサービスコールを呼んだタスク自身である。
`tskstat` は `TTS_RUN` から直接 `TTS_WAI` になり、CPU はまだそのタスクのコードの続き (サービスコールの残り) を実行している。
実際に別のタスクへ移るのは、この後カーネルの出口で `switch_task()` が `schedule()` を呼んだときである。
`tmout` に `TMO_POL` (0) を渡しても「待たない」にはならない。次の `sched_tick()` が 0 を -1 に減らし、0 以下なので時間切れにする (§3.7)。つまり次のティックまで待ってしまう。
`TMO_POL` を受け付ける `sys_trcv_mbf()` は、`make_wait()` を呼ぶ前に自分で処理している ([code-ipc.md](code-ipc.md))。

### 3.5 release_wait

```c
void
release_wait(ID tskid, ER ercd)
{
	proc_set_return(tskid, ercd);
	make_ready(tskid);
}
```

待っているタスクの待ちを終わらせ、`ercd` をそのタスクのサービスコールの戻り値にする。
`proc_set_return()` (proc.c) は、`tsk[tskid].kern_esp` が指す保存フレームの EAX の位置に `ercd` を書く。
タスクが次に選ばれると RESTORE_ALL がそれを EAX に戻し、ユーザー側の `int $0x99` の直後で戻り値として見える
([kernel.md §6.3](kernel.md#63-戻り値の書き換え))。

この時点で `kern_esp` が正しいフレームを指していることは、ロックによって保証される。
待ちに入ったタスクは、同じカーネル滞在の出口で `switch_task()` が `kern_esp` を書いてから CPU を離れ、
ロックはその後で放される。別の CPU や後の割り込みが `release_wait()` を呼べるのは、その後である。

呼び出し元は `sched_tick()`、`sys_sig_sem()`、`sys_ipsnd_dtq()`、`sys_psnd_mbf()` の 4 つである。
`sys_wup_tsk()` は `release_wait()` を使わずに `make_ready()` を直接呼ぶ (§4.4)。

### 3.6 first_waiter

```c
ID
first_waiter(UINT tskwait, ID wobjid)
{
	ID	best = 0;
	ID	id;

	for (id = 1; id <= MAX_TSKID; id++) {
		if (tsk[id].tskstat != TTS_WAI || tsk[id].tskwait != tskwait
		    || tsk[id].wobjid != wobjid)
			continue;
		if (best == 0 || tsk[id].order < tsk[best].order)
			best = id;
	}
	return best;
}
```

待ち行列 `(tskwait, wobjid)` の先頭、つまりその条件で待っているタスクのうち `order` が最も小さいものを返す。
誰も待っていなければ 0 を返す。ID 1〜16 をすべて見るので、ID の大小ではなく待ち始めた順で決まる。
呼び出し元は「待っている相手がいれば直接渡す」側の `sys_sig_sem()`、`sys_ipsnd_dtq()`、`sys_psnd_mbf()` である。
優先度順 (`TA_TPRI`) にするなら、`runs_before()` (§3.10) と同じように先に `tskpri` を比べればよい。

### 3.7 sched_tick

```c
void
sched_tick(void)
{
	ID	id;

	for (id = 1; id <= MAX_TSKID; id++) {
		if (tsk[id].tskstat != TTS_WAI || tsk[id].lefttmo == TMO_FEVR)
			continue;
		tsk[id].lefttmo--;
		if (tsk[id].lefttmo > 0)
			continue;
		if (tsk[id].tskwait == TTW_DLY)
			release_wait(id, E_OK);
		else
			release_wait(id, E_TMOUT);
	}
}
```

PIT の割り込み (IRQ 0、CPU 0 だけに届く) ごとに `c_intr_irq0()` (interrupt.c) から呼ばれる。
このカーネルで `sched_tick()` を呼ぶのはここだけなので、両 CPU のタスクの時間を CPU 0 が数える。

- 時間付きで待っているタスク (`TTS_WAI` かつ `lefttmo != TMO_FEVR`) の `lefttmo` を 1 減らす
- 0 になったら待ちを終える。`dly_tsk` の待ち (`TTW_DLY`) にとっては予定どおりの終わりなので `E_OK`、
  それ以外 (いまは `trcv_mbf` の `TTW_RMBF` だけ) は待っていた相手が来なかったので `E_TMOUT`
- `lefttmo` に n を入れて待ち始めると、n 回目の PIT 割り込みで終わる。待ち始めは 2 つのティックの間のどこかなので、
  実際に待つ時間は (n − 1) ティックより長く n ティック以下になる。`dly_tsk(6)` なら 83〜100 ms である

### 3.8 例: make_wait から release_wait まで

デモの Task 1 は、毎周 `trcv_mbf(1, line, 20)` で入力行を最大 20 ティック待つ (`kernel/user.c`)。
キーを打たなければ時間切れで戻る。そのときの `tsk[1]` の変化を追う (`order` の値は例である)。

```
 (1) Task 1 が trcv_mbf(1, line, 20) を呼ぶ。メッセージバッファ 1 は空
     sys_trcv_mbf → tsk[1].wait_buf = line; make_wait(1, TTW_RMBF, 1, 20)
     c_intr_syscall が E_OK (0) を Task 1 のフレームの EAX に書く
     出口: switch_task → tsk[1].kern_esp = フレーム; schedule(0) が Task 5 (アイドル) を選ぶ
           (Task 3 はこのとき slp_tsk で寝ている)

 (2) PIT 割り込みのたびに sched_tick が tsk[1].lefttmo を 20 → 19 → … → 1 と減らす

 (3) 20 回目の sched_tick: lefttmo 1 → 0。tskwait が TTW_RMBF なので release_wait(1, E_TMOUT)
     proc_set_return: Task 1 のフレームの EAX = -50
     make_ready: tsk[1] を TTS_RDY に

 (4) 出口: switch_task → schedule(0) が Task 1 を選ぶ → RESTORE_ALL で EAX = -50
     Task 1 の trcv_mbf が E_TMOUT を返す
```

| `tsk[1]` | (1) の前 (実行中) | (1) の後 | (3) の後 |
|---|---|---|---|
| `tskstat` | `TTS_RUN` | `TTS_WAI` | `TTS_RDY` |
| `tskwait` | 0 | `TTW_RMBF` (0x200) | 0 |
| `wobjid` | (前の待ちの値) | 1 | 1 (残ったまま) |
| `wait_buf` | (前の待ちの値) | `line` | `line` (残ったまま) |
| `lefttmo` | (前の待ちの値) | 20 | 0 (残ったまま) |
| `order` | 40 | 41 | 例えば 47 (間に他のタスクも並ぶ) |
| フレームの EAX | — | 0 (`E_OK`) | -50 (`E_TMOUT`) |

途中で Task 4 が `psnd_mbf(1, "hi", 2)` を呼んだ場合は、(2) の途中で `sys_psnd_mbf()` が
`first_waiter(TTW_RMBF, 1)` で Task 1 を見つけ、`line` に 2 バイトをコピーして `release_wait(1, 2)` を呼ぶ。
`tskstat` が `TTS_RDY` になるので、`sched_tick()` は残った `lefttmo` をもう数えない
([kernel.md §7.3](kernel.md#73-データの受け渡し))。

### 3.9 running_task

```c
ID
running_task(void)
{
	return run_tskid[cpu_id()];
}
```

サービスコールを呼んだタスクの ID を返す。`cpu_id()` (smp.c) は Local APIC の ID を読んで、いま動いている CPU の番号を返す
([code-smp.md](code-smp.md))。システムコールは呼んだタスクの CPU の上で実行されるので、
その CPU の `run_tskid[]` が呼んだタスクである。

割り込みハンドラの中で呼ぶと、割り込まれたタスク (呼び出しとは無関係なタスク) が返る。
そのため、割り込みハンドラから呼ばれる `sys_ipsnd_dtq()` は `running_task()` を使わない。

### 3.10 runs_before

```c
static int
runs_before(T_TSK *a, T_TSK *b)
{
	if (a->tskpri != b->tskpri)
		return a->tskpri < b->tskpri;
	return a->order < b->order;
}
```

タスク `a` を `b` より先に動かすべきなら 1 を返す。優先度の数値が小さいほうが先、同じなら `order` が小さいほうが先である。
実行中のタスクは、実行可能になったときの `order` を持ったまま `schedule()` の比較に加わる。
後から実行可能になった同じ優先度のタスクはそれより大きい `order` を持つので、実行中のタスクを追い越せない。
「同じ優先度どうしでは横取りしない」という μITRON の規則は、この 1 行の比較で実現されている。

### 3.11 schedule

```c
ID
schedule(int cpu)
{
	ID	old = run_tskid[cpu];
	ID	best = 0;
	ID	id;

	if (tsk[old].tskstat == TTS_RUN)
		tsk[old].tskstat = TTS_RDY;

	for (id = 1; id <= MAX_TSKID; id++) {
		if (tsk[id].cpu != cpu || tsk[id].tskstat != TTS_RDY)
			continue;
		if (best == 0 || runs_before(&tsk[id], &tsk[best]))
			best = id;
	}

	tsk[best].tskstat = TTS_RUN;
	run_tskid[cpu] = best;
	return best;
}
```

CPU `cpu` で次に動かすタスクを選び、`TTS_RUN` にして `run_tskid[cpu]` に書く。呼び出し元は 2 つだけである。

- `switch_task()` (proc.c): カーネルの出口で、`switch_request[cpu]` が 1 のとき
- `run_first_task()` (proc.c): `main()` / `ap_main()` の最後に 1 回。このとき `old` は 0 (§3.1)

処理は 3 段である。

1. いま実行中のタスク `old` がまだ `TTS_RUN` なら (待ちに入っていなければ)、いったん `TTS_RDY` に戻して候補に加える。
   `make_wait()` で `TTS_WAI` になっていれば、何もしない。`order` は変えないので、§3.10 のとおり同じ優先度には追い越されない
2. この CPU に属する (`tsk[id].cpu == cpu`) `TTS_RDY` のタスクから、`runs_before()` で最も先に動かすべきものを探す
3. 選んだタスクを `TTS_RUN` にする。`old` と同じタスクのこともある

`best` が 0 のまま終わることはない。各 CPU には決して待たない最低優先度のアイドルタスク (CPU 0 は Task 5、CPU 1 は Task 6) が
必ず `TTS_RDY` か `TTS_RUN` でいるからである ([kernel.md §4.3](kernel.md#43-cpu-アフィニティとアイドルタスク))。

例として、CPU 0 で Task 1 が `wup_tsk(3)` と `slp_tsk()` を続けて呼ぶ場面を追う (`order` の値は例である)。

| 時点 | Task 1 | Task 3 | Task 5 | 選ばれるタスク |
|---|---|---|---|---|
| 最初 | RUN, pri 15, order 8 | WAI (`TTW_SLP`), order 7 | RDY, pri 16, order 2 | — |
| `wup_tsk(3)` → `make_ready(3)` | RUN, order 8 | RDY, pri 15, order 9 | RDY, order 2 | — |
| 出口の `schedule(0)` | RDY → RUN | RDY | RDY | Task 1 (15 どうしで 8 < 9) |
| `slp_tsk()` → `make_wait(1, TTW_SLP, 0, TMO_FEVR)` | WAI, order 10 | RDY, order 9 | RDY, order 2 | — |
| 出口の `schedule(0)` | WAI (対象外) | RDY → RUN | RDY | Task 3 (15 < 16) |

どちらの出口でも `switch_request[1]` も立っているので、CPU 1 も次の出口で `schedule(1)` を実行する。
CPU 1 のタスクは何も変わっていないので、同じタスクが選ばれる。

---

## 4. kernel/sys_tsk.c: タスク管理のサービスコール

5 つの関数は、ユーザーの `int $0x99` から `syscall_dispatch()` 経由で呼ばれる ([code-ipc.md](code-ipc.md))。
戻り値は `c_intr_syscall()` が呼んだタスクのフレームの EAX に書く。どれも常に `E_OK` を返し、ID の誤りなどは調べない
([kernel.md §8](kernel.md#8-μitron-40-仕様との違い))。

### 4.1 sys_cre_tsk

```c
ER
sys_cre_tsk(ID tskid, const T_CTSK *pk_ctsk)
{
	tsk[tskid].tskpri = pk_ctsk->itskpri;
	tsk[tskid].cpu = cpu_id();
	tsk[tskid].wupcnt = 0;
	proc_setup(tskid, pk_ctsk);

	if (pk_ctsk->tskatr & TA_ACT)
		make_ready(tskid);
	else
		tsk[tskid].tskstat = TTS_DMT;
	return E_OK;
}
```

タスク `tskid` を生成する。呼ばれ方は 2 通りある。

- `main()` / `ap_main()` の `create_task()` (main.c) が、システムコールを通さずに直接呼ぶ (Task 1・2・5・6)。
  パケットは `TA_HLNG | TA_ACT` なので、すぐに `TTS_RDY` になる
- ユーザータスクの `new_task()` (user.c) が `cre_tsk` → `int $0x99` で呼ぶ (Task 3・4)。
  パケットは `TA_HLNG` だけなので `TTS_DMT` になり、続く `act_tsk` で `TTS_RDY` になる

各行の意味は次のとおりである。

- `cpu = cpu_id()`: 生成を実行した CPU にタスクを固定する。Task 1 が生成する Task 3 は CPU 0 に、
  Task 2 が生成する Task 4 は CPU 1 に属する。このカーネルでタスクの CPU が変わることはない
- `wupcnt = 0`: `tsk[]` は起動時に 0 なので、デモでは 0 を 0 で上書きするだけである。同じ ID で `cre_tsk` を呼び直したときに前の起床要求を残さないための初期化である
- `proc_setup()`: カーネルスタックに最初の `pt_regs` フレームを組み、`tsk[tskid].kern_esp` に書く。
  タスクが初めて選ばれたとき、`switch_task()` はこのフレームから RESTORE_ALL + iret してタスクの関数の先頭に入る
  ([code-entry.md](code-entry.md)、[interrupt.md §10](interrupt.md#10-ring-3-への入り方))
- `TTS_DMT` だけは `sched.c` を通さずに直接書く。休止状態は列に並ばないので `order` も要らず、
  誰も待っていないので `switch_request` を立てる必要もないからである

`order`・`lefttmo` などは初期化しない。`order` は `make_ready()` が、`lefttmo` は `make_wait()` が、使う前に必ず書く。

### 4.2 sys_act_tsk

```c
ER
sys_act_tsk(ID tskid)
{
	if (tsk[tskid].tskstat == TTS_DMT)
		make_ready(tskid);
	return E_OK;
}
```

休止中のタスクを実行可能にする。休止中でなければ何もしない。μITRON 4.0 では起動要求を数えておく (`actcnt`) が、
このカーネルはそれを省いている。

### 4.3 sys_slp_tsk

```c
ER
sys_slp_tsk(void)
{
	ID	me = running_task();

	if (tsk[me].wupcnt > 0) {
		tsk[me].wupcnt--;
		return E_OK;
	}
	make_wait(me, TTW_SLP, 0, TMO_FEVR);
	return E_OK;
}
```

`wup_tsk` で起こされるまで待つ。先に届いていた起床要求があれば (`wupcnt > 0`)、1 つ使って待たずに戻る
([kernel.md §5.1](kernel.md#51-slp_tsk-と-wup_tsk))。

待つ場合も、C の関数としてはすぐに `E_OK` を返す。`c_intr_syscall()` がその `E_OK` を自分 (`me`) のフレームの EAX に書き、
出口の `switch_task()` が別のタスクに切り替える。起こされて再び選ばれたとき、そのタスクはフレームの EAX に残っていた `E_OK` を受け取って
`slp_tsk()` から戻る ([interrupt.md §11.4](interrupt.md#114-システムコールの戻り値と待ち))。

### 4.4 sys_wup_tsk

```c
ER
sys_wup_tsk(ID tskid)
{
	if (tsk[tskid].tskstat == TTS_WAI && tsk[tskid].tskwait == TTW_SLP)
		make_ready(tskid);
	else
		tsk[tskid].wupcnt++;
	return E_OK;
}
```

`tskid` が `slp_tsk` で寝ていれば起こし、そうでなければ起床要求を `wupcnt` にためる。
`tskwait == TTW_SLP` まで確かめるのは、`dly_tsk` やセマフォで待っているタスクを `wup_tsk` で起こさないためである。

起こすときに `release_wait()` ではなく `make_ready()` を呼ぶのは、戻り値を書き換える必要がないからである。
寝ているタスクのフレームの EAX には、`sys_slp_tsk()` のときに `c_intr_syscall()` が書いた `E_OK` がすでに入っている。

### 4.5 sys_dly_tsk

```c
ER
sys_dly_tsk(RELTIM dlytim)
{
	if (dlytim == 0)
		return E_OK;
	make_wait(running_task(), TTW_DLY, 0, dlytim);
	return E_OK;
}
```

`dlytim` ティック待つ。待ちを終えるのは `sched_tick()` で、`TTW_DLY` なので `E_OK` で起こす (§3.7)。

- `dlytim == 0` を先に返すのは、`make_wait()` に 0 を渡すと次のティックまで待ってしまうからである (§3.4)。v0.0.1 と同じく、待たずに戻る
- `dlytim` (`RELTIM` = `UINT`) は `make_wait()` の `tmout` (`TMO` = `INT`) にそのまま渡る。
  2^31 以上を渡すと負の値になるが、このカーネルは考慮しない
- デモの Task 2 / Task 3 は `dly_tsk(6)` (`STEP_PAUSE`) で速さを決めている。CPU 1 の Task 2 の待ちも CPU 0 の `sched_tick()` が終わらせ、
  CPU 1 は次の APIC タイマー割り込みの出口で Task 2 に切り替える (§3.2)

---

## 関連ドキュメント

- [kernel.md](kernel.md) — タスクの状態、スケジューラ、タイムアウトの仕組み
- [interrupt.md](interrupt.md) — システムコールの入口、コンテキストスイッチ、戻り値の渡し方
- [smp.md](smp.md) — 2 つの CPU、APIC タイマー、カーネルロック
- 前の章: [コードを読む 3: 割り込みの入口とタスク切り替え](code-entry.md)
- 次の章: [コードを読む 5: 同期・通信とシステムコール](code-ipc.md)
