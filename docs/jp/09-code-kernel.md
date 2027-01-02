# 9. コードを読む: タスクとスケジューラ

ITRON の型と定数 (`itron.h`)、TCB (`kernel.h`)、タスクの状態を変える関数とスケジューラ (`sched.c`)、
タスク管理のサービスコール (`sys_tsk.c`) を、関数ごとに引用して読む。
仕組みの全体像は [08-kernel.md](08-kernel.md) にある。この章は、その仕組みがコードのどの行で起きているかを追う。

| ファイル | 行数 | 役割 |
|---|---:|---|
| `include/itron.h` | 131 | ITRON の型・エラーコード・状態・パケット・機能コード。カーネルとユーザータスクが共有する |
| `kernel/kernel.h` | 68 | TCB `T_TSK`、ID の上限、カーネル内部の関数の宣言 |
| `kernel/sched.c` | 157 | タスクの状態遷移、待ち行列の先頭探し、`dly_tsk` の時間を数える `sched_tick()`、スケジューラ |
| `kernel/sys_tsk.c` | 72 | `cre_tsk`、`slp_tsk`、`wup_tsk`、`dly_tsk` のカーネル側 |

---

## 1. include/itron.h: 型と定数

`itron.h` はカーネル (`kernel/`、`i386/`) とユーザー側 (`kernel/user.c`、`lib/lib.c`) の両方が include する。
名前と値は μITRON 4.0 仕様に合わせ、このカーネルが実装する分だけを定義している。

### 1.1 データ型

```c
typedef unsigned char	UB;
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

- `UB`・`UW` (符号なし 8・32 ビット) はビット幅を名前に持つ型で、このカーネルが使うのはこの 2 つだけである。
  `UB` は VGA の属性 (`print_at` の `attr`)、`UW` はデモのカウンタ (`task_count[]`、`chars_sent` など) に使う。
  `-m32` の GCC では `long` も 32 ビットなので、`UW` は 32 ビットになる
- `INT` / `UINT` は「その CPU で自然な大きさ」の整数で、i386 では 32 ビットである。
  `ER`・`ID`・`PRI`・`ATR`・`STAT`・`SIZE`・`RELTIM` など意味ごとの型は、すべてこのどちらかの別名にすぎない。
  型を分けるのは、宣言を読んだだけで「この引数はタスク ID」「これはティック数」とわかるようにするためである
- `VP_INT` は「ポインタまたは整数」を入れる型である。i386 ではポインタも `int` も 4 バイトなので `INT` にしてある。
  システムコールの引数はレジスタ (4 バイト) で運ぶので、`syscall_dispatch()` の引数はすべて `VP_INT` で受ける ([10-code-ipc.md](10-code-ipc.md))
- `ER_UINT` は「負ならエラーコード、0 以上なら符号なしの値」を返す型で、`call_kernel()` と `syscall_dispatch()` の戻り値の型に使う。
  いま実装しているサービスはどれも `ER` を返すので、0 以上の値が返ることはない
- `RELTIM` (`dly_tsk` の引数、単位はティック) は負にならないので `UINT` である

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
`E_NOSPT` は `syscall_dispatch()` が知らない機能コードに返し、`E_TMOUT` は `sys_ipsnd_dtq()` (`ipsnd_dtq` と `psnd_dtq` の本体) がデータキューが一杯のときに返す
(呼び出し元の `key_intr()` もデモのタスクも戻り値を見ない)。`E_ID` などを定義していないのは、ID や引数の誤りを検出しないからである
([08-kernel.md](08-kernel.md))。

3 つの属性は、パケットに書く側 (`main.c`、`user.c`) が意図を示すためだけにあり、カーネルはどのビットも調べない。
`TA_HLNG` (C で書いたタスク) と `TA_TFIFO` (先着順) は値が 0 で、このカーネルにはそれしか選択肢がない。
`TA_ACT` (生成したらすぐ起動する) は、`sys_cre_tsk()` が属性にかかわらず常にそうするので (§4.1)、付けても付けなくても同じである。
呼び出し元はどれも `TA_HLNG | TA_ACT` を渡し、μITRON の書き方に合わせている。

```c
#define TTS_NON		0x00
#define TTS_RUN		0x01
	...
#define TTW_RDTQ	0x0020

#define TMIN_TPRI	1
#define TMAX_TPRI	16
```

| 定数 | 値の根拠 |
|---|---|
| `TTS_*` | 仕様の値 (`ref_tsk` が返す `tskstat` のビット)。`TTS_NON` = 0 だけはこのカーネルが足したもので、`.bss` に置いた `tsk[]` がゼロクリアされた状態がそのまま「未生成」になるように 0 を選んである |
| `TTW_*` | 仕様の値 (`tskwait` のビット)。0x0008 (`TTW_FLG`)、0x0010 (`TTW_SDTQ`) が飛んでいるのは、実装していない待ちの値だからである |
| `TMIN_TPRI` / `TMAX_TPRI` | 優先度の範囲。1 が最高。16 は自由に選んだ値で、デモは 1 (Task 4)、15 (Task 1〜3)、16 (アイドル) の 3 つを使う |

`TTW_*` は `TTW_SLP` (`slp_tsk`)、`TTW_DLY` (`dly_tsk`)、`TTW_SEM` (`wai_sem`)、`TTW_RDTQ` (`rcv_dtq`) の 4 つで、
待ちに入るサービスと 1 対 1 に対応する。時間の単位は、μITRON が推奨するミリ秒ではなく PIT のティック (HZ = 60、約 16.7 ms) である。
`TTS_*` と `TTW_*` の意味は [08-kernel.md](08-kernel.md) のタスクの状態の表にある。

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

`T_CSEM`・`T_CDTQ` も同じ形で、フィールドは次のとおりである。
「カーネルが読む場所」の列が空欄のフィールドは、仕様に合わせて置いてあるがコードはどこでも読まない。

| パケット | フィールド | 意味 | カーネルが読む場所 |
|---|---|---|---|
| `T_CTSK` | `tskatr` | `TA_HLNG \| TA_ACT` | |
| | `exinf` | タスクの関数に渡す引数 | `proc_setup()` (ユーザースタックに積む) |
| | `task` | タスクの関数 (入口) | `proc_setup()` (フレームの EIP) |
| | `itskpri` | 最初の優先度 | `sys_cre_tsk()` |
| | `stksz` / `stk` | ユーザースタックの大きさと場所。`stk` = `NULL` ならカーネルの `user_stack[]` を使う | `proc_setup()` |
| `T_CSEM` | `sematr` | `TA_TFIFO` | |
| | `isemcnt` | 最初の資源の数 | `sys_cre_sem()` |
| | `maxsem` | 資源の最大数 (超えても検出しない) | |
| `T_CDTQ` | `dtqatr` | `TA_TFIFO` | |
| | `dtqcnt` | 入るデータの個数 (ワード) | `sys_cre_dtq()` |
| | `dtq` | 領域。`NULL` でなければならない (カーネルは常に自分の `dtq_area[]` を使う) | |

`proc_setup()` は [07-code-entry.md §4.2](07-code-entry.md#42-proc_setup-最初のフレーム) で読んだ。`sys_cre_sem()` などは [10-code-ipc.md](10-code-ipc.md) で読む。

### 1.4 機能コード

ユーザータスクは、どのサービスを呼ぶかを「機能コード」で EAX に入れて `int $0x99` を実行する。

```c
#define TFN_CRE_TSK		(-0x05)
	...
#define TFN_CRE_DTQ		(-0x31)
#define TFN_PSND_DTQ		(-0x36)
#define TFN_RCV_DTQ		(-0x39)
	...
#define TFN_EXD_SET_KEY_DTQ	(-0xe8)
```

| 機能コード | 値 | ユーザー側 (`lib/lib.c`) | カーネル側 |
|---|---:|---|---|
| `TFN_CRE_TSK` | -0x05 | `cre_tsk` | `sys_cre_tsk` |
| `TFN_SLP_TSK` | -0x11 | `slp_tsk` | `sys_slp_tsk` |
| `TFN_WUP_TSK` | -0x13 | `wup_tsk` | `sys_wup_tsk` |
| `TFN_DLY_TSK` | -0x19 | `dly_tsk` | `sys_dly_tsk` |
| `TFN_CRE_SEM` | -0x21 | `cre_sem` | `sys_cre_sem` |
| `TFN_SIG_SEM` | -0x23 | `sig_sem` | `sys_sig_sem` |
| `TFN_WAI_SEM` | -0x25 | `wai_sem` | `sys_wai_sem` |
| `TFN_CRE_DTQ` | -0x31 | `cre_dtq` | `sys_cre_dtq` |
| `TFN_PSND_DTQ` | -0x36 | `psnd_dtq` | `sys_ipsnd_dtq` |
| `TFN_RCV_DTQ` | -0x39 | `rcv_dtq` | `sys_rcv_dtq` |
| `TFN_EXD_VGA_WRITE` | -0xe3 | `print_at` | `sys_print_at` |
| `TFN_EXD_VGA_DEC` | -0xe4 | `print_dec_at` | `sys_print_dec_at` |
| `TFN_EXD_SET_KEY_DTQ` | -0xe8 | `set_key_dtq` | `sys_set_key_dtq` |

- -0x05〜-0x39 は μITRON 4.0 仕様が各サービスに割り当てた値である。飛び飛びなのは、間のサービス (`del_tsk` = -0x06 など) を実装していないからである
- -0xe3 以降は実装に任された範囲で、このカーネル独自の拡張サービスに使う。値は v0.0.1 と同じにしてある (値そのものに意味はない)
- `ipsnd_dtq` には機能コードがない。割り込みハンドラ (`key_intr()`、keyboard.c) がカーネルの中から `sys_ipsnd_dtq()` を直接呼ぶからである。
  タスクが待たずに送る `psnd_dtq` は機能コード -0x36 を持ち、同じ `sys_ipsnd_dtq()` に振り分けられる (中身が同じで、呼び出し元が違うだけである)

### 1.5 サービスコールの宣言

```c
ER	cre_tsk(ID tskid, const T_CTSK *pk_ctsk);
	...
ER	rcv_dtq(ID dtqid, VP_INT *p_data);
```

ファイルの最後は、ユーザータスクが呼ぶ 10 個のサービスコールのプロトタイプである。
本体はカーネルではなく `lib/lib.c` にあり、どれも `int $0x99` を実行するだけのスタブである ([10-code-ipc.md](10-code-ipc.md))。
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
```

- `MAX_TSKID` = 16 は自由に選んだ値である。デモが使うタスクは 6 個 (1〜6) で、残りは実験用に空けてある。
  16 個なら毎回 `tsk[]` 全体を調べても十分速い
- `NUM_CPUS` = 2 は QEMU の `-smp 2` (`run.sh`) に合わせた値である
- `MAX_SEMID`・`MAX_DTQID` の 4 も自由に選んだ値で、デモはセマフォ 1 と、データキュー 1〜4 のすべてを使う

配列はどれも「上限 + 1」の大きさで宣言する (`tsk[MAX_TSKID + 1]` など)。ID をそのまま添字にするためで、
添字 0 は使わない。ID 0 は「該当なし」を表す値として、`first_waiter()` の戻り値 (§3.5) や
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
	RELTIM		lefttmo;
	unsigned long	kern_esp;
} T_TSK;
```

各フィールドの意味は [08-kernel.md](08-kernel.md) の TCB の表にある。
コードを読むときに必要なのは、「誰が書いて誰が読むか」と「いつ意味を持つか」である。

| フィールド | 書く関数 | 読む関数 | 意味を持つとき |
|---|---|---|---|
| `tskstat` | `make_ready`、`make_wait`、`schedule` | ほぼ全部 | 常に |
| `tskwait` | `make_wait` (`make_ready` が 0 に戻す) | `first_waiter`、`sched_tick`、`sys_wup_tsk` | `TTS_WAI` の間 |
| `wobjid` | `make_wait` | `first_waiter` | `TTS_WAI` の間 |
| `wait_buf` | `sys_rcv_dtq` | `sys_ipsnd_dtq` | `TTW_RDTQ` で待つ間 |
| `tskpri` | `sys_cre_tsk` | `runs_before` | 常に |
| `cpu` | `sys_cre_tsk` | `schedule` | 常に |
| `order` | `make_ready`、`make_wait` | `first_waiter`、`runs_before` | `TTS_RDY` / `TTS_RUN` / `TTS_WAI` |
| `wupcnt` | `sys_cre_tsk` (0)、`sys_slp_tsk`、`sys_wup_tsk` | `sys_slp_tsk` | 常に |
| `lefttmo` | `sys_dly_tsk`、`sched_tick` | `sched_tick` | `TTW_DLY` で待つ間 |
| `kern_esp` | `proc_setup`、`switch_task` (proc.c) | `switch_task`、`run_first_task` | 実行していない間 |

- `make_ready()` は `tskwait` だけを 0 に戻し、`wobjid`・`lefttmo`・`wait_buf` には前の待ちの値を残す。
  これらを読む関数はどれも先に `tskstat == TTS_WAI` (と `tskwait`) を確かめるので、残った値が使われることはない。
  GDB で `print tsk[2]` を見たときに、待っていないのに `wobjid` が 1 のままでも異常ではない
- フィールドはすべて 4 バイトなので、`T_TSK` は 10 × 4 = 40 バイト、`tsk[]` は 17 × 40 = 680 バイト (0x2a8) になる
  (`nm -S i386/_kernel` で確かめられる)
- `kern_esp` だけが i386 に依存するフィールドで、書くのも読むのも `i386/proc.c` である ([07-code-entry.md](07-code-entry.md))

### 2.3 グローバル変数と関数の宣言

```c
extern T_TSK	tsk[MAX_TSKID + 1];
extern ID	run_tskid[NUM_CPUS];
extern int	switch_request[NUM_CPUS];
```

3 つの変数の実体は `sched.c` にある (§3.1)。残りは関数の宣言で、ファイルごとにまとめてある。

| 宣言の区切り | 関数 | 読む章 |
|---|---|---|
| `sched.c` | `make_ready`、`make_wait`、`first_waiter`、`running_task`、`schedule`、`sched_tick` | この章 §3 |
| `sys_tsk.c` | `sys_cre_tsk`、`sys_slp_tsk`、`sys_wup_tsk`、`sys_dly_tsk` | この章 §4 |
| `sys_sem.c`、`sys_dtq.c` | `sys_cre_sem` 〜 `sys_rcv_dtq` (`sys_ipsnd_dtq` を含む) | [10-code-ipc.md](10-code-ipc.md) |
| i386/ が提供 | `cpu_id` (smp.c)、`proc_setup` (proc.c) | [12-code-smp.md](12-code-smp.md)、[07-code-entry.md](07-code-entry.md) |

`kernel.h` が宣言する i386 側の関数は、この 2 つだけである。`kernel/` のほかのコードで i386 に触れるのは、画面出力 (`video.h`) と `key_dtq_id` (keyboard.c) を使う `syscall.c` だけである ([10-code-ipc.md](10-code-ipc.md))。
`syscall_dispatch()` はここで宣言されていない。呼び出し元の `i386/interrupt.c` が自分で宣言している。

---

## 3. kernel/sched.c: 状態遷移とスケジューラ

`sched.c` には連結リストがない。レディキューも待ち行列も、`tsk[]` の `tskstat` / `tskwait` / `wobjid` の値と、
並んだ順番を表す `order` だけで表す ([08-kernel.md](08-kernel.md))。
`sched.c` の関数はすべてカーネルロック `kernel_lk` を持った状態で呼ばれる。
入口で取ったロックを出口まで持ち続けるからで ([11-smp.md](11-smp.md))、関数の中でロックを扱う必要はない。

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
  `tsk[0].tskstat` は `TTS_NON` のままなので、`schedule()` の最初の `if` (§3.10) は何もしない
- `switch_request[cpu]`: 1 なら「タスクの状態が変わったので、次にカーネルを出るとき `schedule()` を呼べ」という印。
  `switch_task()` (proc.c) が出口で見て 0 に戻す ([07-code-entry.md §4.3](07-code-entry.md#43-switch_task))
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
一方の CPU の上で、もう一方の CPU のタスクが起きることがあるからである。デモでは次の 4 つが起きる。

- CPU 0 のキーボード割り込みが、CPU 1 の Task 4 を起こす (`ipsnd_dtq`、データキュー 1)
- CPU 0 の PIT 割り込みの `sched_tick()` が、CPU 1 の Task 2 の `dly_tsk` を終わらせる
- CPU 1 の Task 2 の `psnd_dtq(3, data)` が、データキュー 3 を待つ CPU 0 の Task 3 を起こす
- CPU 0 の Task 1 の `sig_sem(1)` が、バケツ (セマフォ 1) を待つ CPU 1 の Task 4 を起こす

どちらの CPU のタスクが変わったかを区別しないので、関係のない CPU も `schedule()` を 1 回余分に実行する。
結果は同じタスクが選ばれるだけで、害はない。CPU 1 は次の APIC タイマー割り込み (約 8.4 ms 以内) の出口でこの要求に気づく
([11-smp.md](11-smp.md))。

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
いままでに配ったどの番号よりも大きいという意味である。呼び出し元は次の 5 つで、生成を除けばどれも「待ちを終わらせる」側である。

| 呼び出し元 | 前の状態 |
|---|---|
| `sys_cre_tsk()` | `TTS_NON` |
| `sys_wup_tsk()` | `TTS_WAI` (`TTW_SLP`) |
| `sched_tick()` | `TTS_WAI` (`TTW_DLY`) |
| `sys_sig_sem()` | `TTS_WAI` (`TTW_SEM`) |
| `sys_ipsnd_dtq()` | `TTS_WAI` (`TTW_RDTQ`) |

実行中 (`TTS_RUN`) のタスクに対して呼ばれることはない。どの呼び出し元も、相手の状態を確かめてから呼ぶからである。

### 3.4 make_wait

```c
void
make_wait(ID tskid, UINT tskwait, ID wobjid)
{
	order_counter++;
	tsk[tskid].tskstat = TTS_WAI;
	tsk[tskid].tskwait = tskwait;
	tsk[tskid].wobjid = wobjid;
	tsk[tskid].order = order_counter;
	request_switch();
}
```

タスクを待ち状態にする。`(tskwait, wobjid)` の組が「どの待ち行列に並ぶか」を表し、
`order` がその列の中での順番になる。`make_ready()` と同じ `order_counter` を使うので、
待ち行列でもレディキューでも「番号が小さい = 先に並んだ」が成り立つ。

| 呼び出し元 | `tskwait` | `wobjid` | 待ちを終わらせる関数 |
|---|---|---|---|
| `sys_slp_tsk()` | `TTW_SLP` | 0 | `sys_wup_tsk()` |
| `sys_dly_tsk()` | `TTW_DLY` | 0 | `sched_tick()` |
| `sys_wai_sem()` | `TTW_SEM` | `semid` | `sys_sig_sem()` |
| `sys_rcv_dtq()` | `TTW_RDTQ` | `dtqid` | `sys_ipsnd_dtq()` |

`tskid` は常に `running_task()`、つまりサービスコールを呼んだタスク自身である。
`tskstat` は `TTS_RUN` から直接 `TTS_WAI` になり、CPU はまだそのタスクのコードの続き (サービスコールの残り) を実行している。
実際に別のタスクへ移るのは、この後カーネルの出口で `switch_task()` が `schedule()` を呼んだときである。

待ちに入ったサービスも C の関数としてはすぐに `E_OK` を返し、`c_intr_syscall()` がそれをタスクのフレームの EAX に書く。
このカーネルの待ちは表の右の列の関数が起こすことでしか終わらない (時間切れも強制解除もない) ので、その `E_OK` がそのまま正しい戻り値であり、
起こす側は `make_ready()` を呼ぶだけで戻り値を書き換えない ([08-kernel.md §6.3](08-kernel.md#63-待ちから戻ったときの戻り値))。

### 3.5 first_waiter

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
呼び出し元は「待っている相手がいれば直接渡す」側の `sys_sig_sem()` と `sys_ipsnd_dtq()` である。
優先度順 (`TA_TPRI`) にするなら、`runs_before()` (§3.9) と同じように先に `tskpri` を比べればよい。

### 3.6 sched_tick

```c
void
sched_tick(void)
{
	ID	id;

	for (id = 1; id <= MAX_TSKID; id++) {
		if (tsk[id].tskstat != TTS_WAI || tsk[id].tskwait != TTW_DLY)
			continue;
		tsk[id].lefttmo--;
		if (tsk[id].lefttmo == 0)
			make_ready(id);
	}
}
```

PIT の割り込み (IRQ 0、CPU 0 だけに届く) ごとに `c_intr_irq0()` (interrupt.c) から呼ばれる。
このカーネルで `sched_tick()` を呼ぶのはここだけなので、両 CPU のタスクの時間を CPU 0 が数える。

- 時間を数えるのは `dly_tsk` で待っているタスク (`TTS_WAI` かつ `TTW_DLY`) だけである。ほかの待ちには時間の制限がない
- `lefttmo` を 1 減らし、0 になったら `make_ready()` で待ちを終える。戻り値の `E_OK` はフレームの EAX にすでに入っている (§3.4)
- `lefttmo` に n を入れて待ち始めると、n 回目の PIT 割り込みで終わる。待ち始めは 2 つのティックの間のどこかなので、
  実際に待つ時間は (n − 1) ティックより長く n ティック以下になる。`dly_tsk(12)` なら 183〜200 ms である
- `lefttmo` は `RELTIM` (`UINT`) なので、0 で待ち始めると 1 回目の減算で 0xFFFFFFFF になり、ほぼ永久に待つ。
  `sys_dly_tsk()` が 0 を先に返すのはこのためである (§4.4)

### 3.7 例: dly_tsk(12) で CPU 0 が CPU 1 のタスクを起こす

デモの Task 2 (CPU 1) は、文字を受け取るたびに `dly_tsk(12)` で 12 ティック (0.2 秒) 持ってから次へ渡す (`kernel/user.c` の `STEP_PAUSE`)。
待ちに入るのは CPU 1、時間を数えて待ちを終えるのは CPU 0 である。そのときの `tsk[2]` の変化を追う (`order` の値は例である)。

```
 (1) CPU 1: Task 2 が dly_tsk(12) を呼ぶ
     sys_dly_tsk → make_wait(2, TTW_DLY, 0); tsk[2].lefttmo = 12
     c_intr_syscall が E_OK (0) を Task 2 のフレームの EAX に書く
     出口: switch_task → tsk[2].kern_esp = フレーム; schedule(1) が Task 6 (アイドル) を選ぶ
           (Task 4 はこのとき rcv_dtq でキーを、または wai_sem でバケツを待っている)

 (2) CPU 0: PIT 割り込みのたびに sched_tick が tsk[2].lefttmo を 12 → 11 → … → 1 と減らす

 (3) CPU 0: 12 回目の sched_tick: lefttmo 1 → 0。make_ready(2) で tsk[2] を TTS_RDY に。
     request_switch が switch_request[0] と switch_request[1] を 1 にする

 (4) CPU 1: 次の APIC タイマー割り込みの出口で switch_task → schedule(1) が Task 2 を選ぶ (15 < 16)
     → RESTORE_ALL で EAX = 0。Task 2 の dly_tsk が E_OK を返す
```

| `tsk[2]` | (1) の前 (実行中) | (1) の後 | (3) の後 |
|---|---|---|---|
| `tskstat` | `TTS_RUN` | `TTS_WAI` | `TTS_RDY` |
| `tskwait` | 0 | `TTW_DLY` (0x2) | 0 |
| `wobjid` | (前の待ちの値) | 0 | 0 (残ったまま) |
| `lefttmo` | (前の待ちの値) | 12 | 0 (残ったまま) |
| `order` | 40 | 41 | 例えば 47 (間に他のタスクも並ぶ) |
| フレームの EAX | — | 0 (`E_OK`) | 0 (そのまま) |

(3) の CPU 0 の出口でも `schedule(0)` が実行されるが、Task 2 は `cpu` が 1 なので CPU 0 の候補にはならない (§3.10)。
(3) から (4) までの遅れは最大で APIC タイマーの 1 周期 (約 8.4 ms) である。

### 3.8 running_task

```c
ID
running_task(void)
{
	return run_tskid[cpu_id()];
}
```

サービスコールを呼んだタスクの ID を返す。`cpu_id()` (smp.c) は Local APIC の ID を読んで、いま動いている CPU の番号を返す
([12-code-smp.md](12-code-smp.md))。システムコールは呼んだタスクの CPU の上で実行されるので、
その CPU の `run_tskid[]` が呼んだタスクである。

割り込みハンドラの中で呼ぶと、割り込まれたタスク (呼び出しとは無関係なタスク) が返る。
そのため、割り込みハンドラから呼ばれる `sys_ipsnd_dtq()` は `running_task()` を使わない。

### 3.9 runs_before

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

### 3.10 schedule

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
   `make_wait()` で `TTS_WAI` になっていれば、何もしない。`order` は変えないので、§3.9 のとおり同じ優先度には追い越されない
2. この CPU に属する (`tsk[id].cpu == cpu`) `TTS_RDY` のタスクから、`runs_before()` で最も先に動かすべきものを探す
3. 選んだタスクを `TTS_RUN` にする。`old` と同じタスクのこともある

`best` が 0 のまま終わることはない。各 CPU には決して待たない最低優先度のアイドルタスク (CPU 0 は Task 5、CPU 1 は Task 6) が
必ず `TTS_RDY` か `TTS_RUN` でいるからである ([08-kernel.md](08-kernel.md))。

例として、CPU 0 で Task 3 が文字を Task 1 へ渡し (`psnd_dtq(4, data)`)、続けて次の文字を待つ (`rcv_dtq(3, &data)`) 場面を追う。
Task 1 はデータキュー 4 で文字を待っていて、データキュー 3 には次の文字がまだ来ていないとする (`order` の値は例である)。

| 時点 | Task 3 | Task 1 | Task 5 | 選ばれるタスク |
|---|---|---|---|---|
| 最初 | RUN, pri 15, order 8 | WAI (`TTW_RDTQ`), order 7 | RDY, pri 16, order 2 | — |
| `psnd_dtq(4, data)` → `make_ready(1)` | RUN, order 8 | RDY, pri 15, order 9 | RDY, order 2 | — |
| 出口の `schedule(0)` | RDY → RUN | RDY | RDY | Task 3 (15 どうしで 8 < 9) |
| `rcv_dtq(3, &data)` → `make_wait(3, TTW_RDTQ, 3)` | WAI, order 10 | RDY, order 9 | RDY, order 2 | — |
| 出口の `schedule(0)` | WAI (対象外) | RDY → RUN | RDY | Task 1 (15 < 16) |

どちらの出口でも `switch_request[1]` も立っているので、CPU 1 も次の出口で `schedule(1)` を実行する。
CPU 1 のタスクは何も変わっていないので、同じタスクが選ばれる。

---

## 4. kernel/sys_tsk.c: タスク管理のサービスコール

4 つの関数は、ユーザーの `int $0x99` から `syscall_dispatch()` 経由で呼ばれる ([10-code-ipc.md](10-code-ipc.md))。
戻り値は `c_intr_syscall()` が呼んだタスクのフレームの EAX に書く。どれも常に `E_OK` を返し、ID の誤りなどは調べない
([08-kernel.md](08-kernel.md))。

### 4.1 sys_cre_tsk

```c
ER
sys_cre_tsk(ID tskid, const T_CTSK *pk_ctsk)
{
	tsk[tskid].tskpri = pk_ctsk->itskpri;
	tsk[tskid].cpu = cpu_id();
	tsk[tskid].wupcnt = 0;
	proc_setup(tskid, pk_ctsk);
	make_ready(tskid);
	return E_OK;
}
```

タスク `tskid` を生成し、すぐに `TTS_RDY` にする。呼ばれ方は 2 通りある。

- `main()` / `ap_main()` の `create_task()` (main.c) が、システムコールを通さずに直接呼ぶ (Task 1・2・5・6)
- ユーザータスクの `new_task()` (user.c) が `cre_tsk` → `int $0x99` で呼ぶ (Task 3・4)

各行の意味は次のとおりである。

- `cpu = cpu_id()`: 生成を実行した CPU にタスクを固定する。Task 1 が生成する Task 3 は CPU 0 に、
  Task 2 が生成する Task 4 は CPU 1 に属する。このカーネルでタスクの CPU が変わることはない
- `wupcnt = 0`: `tsk[]` は起動時に 0 なので、デモでは 0 を 0 で上書きするだけである。同じ ID で `cre_tsk` を呼び直したときに前の起床要求を残さないための初期化である
- `proc_setup()`: カーネルスタックに最初の `pt_regs` フレームを組み、`tsk[tskid].kern_esp` に書く。
  タスクが初めて選ばれたとき、`switch_task()` はこのフレームから RESTORE_ALL + iret してタスクの関数の先頭に入る
  ([07-code-entry.md](07-code-entry.md)、[05-interrupt.md](05-interrupt.md))
- `make_ready()`: `tskatr` を見ずに、常に実行可能にする。デモのタスクはどれも生成してすぐ動かすので、
  「生成」と「起動」を分ける必要がない (`TA_ACT` を付けた μITRON の `cre_tsk` と同じ動作になる)

`order`・`lefttmo` などは初期化しない。`order` は `make_ready()` が、`lefttmo` は `sys_dly_tsk()` が、使う前に必ず書く。

### 4.2 sys_slp_tsk

```c
ER
sys_slp_tsk(void)
{
	ID	me = running_task();

	if (tsk[me].wupcnt > 0) {
		tsk[me].wupcnt--;
		return E_OK;
	}
	make_wait(me, TTW_SLP, 0);
	return E_OK;
}
```

`wup_tsk` で起こされるまで待つ。先に届いていた起床要求があれば (`wupcnt > 0`)、1 つ使って待たずに戻る
([08-kernel.md](08-kernel.md))。

待つ場合も C の関数としてはすぐに `E_OK` を返し、出口の `switch_task()` が別のタスクに切り替える。
その `E_OK` はフレームの EAX に残り、起こされて再び選ばれたときの `slp_tsk()` の戻り値になる (§3.4)。

現在のデモは `slp_tsk` / `wup_tsk` を使わないが、`wupcnt` が必要になる典型的な場面は次のとおりである。
同じ CPU・同じ優先度で、Task A が Task B を生成した直後に `wup_tsk(B)` を呼ぶと、その要求は Task B がまだ一度も動かないうちに届く
(Task B は `TTS_RDY` で、同じ優先度の Task A を追い越せない)。
この要求は `wupcnt` = 1 として残り、Task B の最初の `slp_tsk()` が待たずに戻るので、起床は失われない。

### 4.3 sys_wup_tsk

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
この確認がないと、たとえばセマフォを待つタスクが、資源を受け取らないまま `wai_sem` から `E_OK` で戻ってしまう。

### 4.4 sys_dly_tsk

```c
ER
sys_dly_tsk(RELTIM dlytim)
{
	ID	me = running_task();

	if (dlytim == 0)
		return E_OK;
	make_wait(me, TTW_DLY, 0);
	tsk[me].lefttmo = dlytim;
	return E_OK;
}
```

`dlytim` ティック待つ。待ちを終えるのは `sched_tick()` である (§3.6)。

- `lefttmo` に値を入れるのは、このカーネルでここだけである (`sched_tick()` は減らすだけ)。`make_wait()` は時間を扱わないので、待ちに入れてから残りのティック数を書く。
  順番が逆でも結果は同じで、ロックを持っているので、間に `sched_tick()` が割り込むこともない
- `dlytim == 0` を先に返すのは、`lefttmo` = 0 から数え始めると `sched_tick()` の最初の減算で 0xFFFFFFFF になり、
  ほぼ永久に待ってしまうからである (§3.6)。v0.0.1 と同じく、待たずに戻る
- デモの Task 2 / 3 / 1 は `dly_tsk(12)` (`STEP_PAUSE`) で、文字がリレーを進む速さを決めている。CPU 1 の Task 2 の待ちも CPU 0 の `sched_tick()` が終わらせる (§3.7)

---

## 関連ドキュメント

- [08-kernel.md](08-kernel.md) — タスクの状態、スケジューラ、`dly_tsk` の時間の数え方
- [05-interrupt.md](05-interrupt.md) — システムコールの入口、コンテキストスイッチ、戻り値の渡し方
- [11-smp.md](11-smp.md) — 2 つの CPU、APIC タイマー、カーネルロック

---

[← 8. カーネル: タスクとスケジューラ](08-kernel.md) ・ [目次](00-guide.md) ・ [10. コードを読む: 同期・通信とシステムコール →](10-code-ipc.md)
