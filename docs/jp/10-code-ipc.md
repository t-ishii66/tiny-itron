# 10. コードを読む: 同期・通信とシステムコール

ユーザータスクがサービスコールを呼んでから戻り値を受け取るまでの道筋 (`lib/lib.c` → `int $0x99` → `syscall.c`) と、
セマフォ・データキューの実装 (`sys_sem.c`、`sys_dtq.c`) を、関数ごとに引用して読む。
2 つのオブジェクトの考え方は [08-kernel.md](08-kernel.md) にある。

| ファイル | 行数 | 役割 |
|---|---:|---|
| `lib/lib.c` | 122 | ユーザー側のスタブ。引数をレジスタに入れて `int $0x99` を実行する |
| `include/exd.h` | 21 | 拡張サービス (画面出力とキーボードの設定) の宣言 |
| `kernel/syscall.c` | 78 | 機能コード → サービスの振り分け (`syscall_dispatch()`) と、拡張サービスの本体 |
| `kernel/sys_sem.c` | 53 | セマフォ: `cre_sem`、`sig_sem`、`wai_sem` |
| `kernel/sys_dtq.c` | 87 | データキュー: `cre_dtq`、`psnd_dtq` / `ipsnd_dtq`、`rcv_dtq` |

---

## 1. 1 つの呼び出しを端から端まで追う: sig_sem(1)

デモの Task 1 (CPU 0) は、文字を 1 つ表示するたびに `sig_sem(1)` でバケツを 1 つ返す (`relay()`、`kernel/user.c`)。この 1 回の呼び出しを、
Ring 3 のスタブから Ring 0 のサービス本体を通って、戻り値がユーザーの EAX に届くまで追う。

![システムコールの流れ](../images/jp/syscall-flow.svg)

### 1.1 call_kernel: レジスタに入れて int $0x99

```c
static ER_UINT
call_kernel(FN fncd, VP_INT a1, VP_INT a2, VP_INT a3, VP_INT a4, VP_INT a5)
{
	ER_UINT	ret;

	__asm__ volatile ("int $0x99"
		: "=a"(ret)
		: "a"(fncd), "b"(a1), "c"(a2), "d"(a3), "S"(a4), "D"(a5)
		: "memory");
	return ret;
}
```

ユーザータスクは Ring 3 で動き、カーネルのコードは Ring 0 のページにあるので、カーネルの関数を直接 `call` できない
([03-boot.md](03-boot.md) のページング)。そこで全部のサービスがこの 1 つの関数を通り、ソフトウェア割り込み 0x99 でカーネルに入る。
0x99 は自由に選んだベクタで、v0.0.1 と同じ値である (`VECT_SYSCALL`、interrupt.h)。

GCC のインラインアセンブラの制約文字が、どの値をどのレジスタに入れるかを決める。

| 制約 | レジスタ | 入るもの |
|---|---|---|
| `"a"(fncd)` | EAX | 機能コード (`TFN_*`、[09-code-kernel.md](09-code-kernel.md)) |
| `"b"(a1)` 〜 `"D"(a5)` | EBX、ECX、EDX、ESI、EDI | 引数 1〜5 |
| `"=a"(ret)` | EAX | `int $0x99` から戻った後の値 = 戻り値 |
| `"memory"` | — | カーネルが引数のポインタの先を読み書きしうる、と GCC に伝える |

`"memory"` がないと、GCC は「`int $0x99` はメモリに触らない」と仮定してよい。たとえば `rcv_dtq(1, &data)` の後で
`data` を読むとき、呼び出し前にレジスタに読んでおいた古い値を使うかもしれない。
レジスタの約束の一覧は [05-interrupt.md §9.2](05-interrupt.md#92-レジスタの約束) にある。

`make` で生成されたコード (`objdump -d i386/_kernel`、最適化なし、アドレスは省略) は次のとおりである。
EBX・ESI・EDI は呼ばれた側が保存すべきレジスタ (callee-saved) なので、GCC が前後で push / pop している。

```
call_kernel:
	push   %ebp
	mov    %esp,%ebp
	push   %edi
	push   %esi
	push   %ebx
	sub    $0x10,%esp
	mov    0x8(%ebp),%eax      ; fncd
	mov    0xc(%ebp),%ebx      ; a1
	mov    0x10(%ebp),%ecx     ; a2
	mov    0x14(%ebp),%edx     ; a3
	mov    0x18(%ebp),%esi     ; a4
	mov    0x1c(%ebp),%edi     ; a5
	int    $0x99
	mov    %eax,-0x10(%ebp)    ; ret = EAX
	...
```

### 1.2 スタブ sig_sem

```c
ER
sig_sem(ID semid)
{
	return call_kernel(TFN_SIG_SEM, semid, 0, 0, 0, 0);
}
```

スタブは、機能コードと引数を `call_kernel()` の引数の位置に並べるだけである。使わない引数は 0 にする。
`sig_sem(1)` では `call_kernel(-0x23, 1, 0, 0, 0, 0)` となり、生成コードでは 0 を 4 回、`semid` を 1 回、
`$0xffffffdd` (= -0x23 の 32 ビット表現) を 1 回 push してから `call call_kernel` する。

`lib.c` はユーザー側のコードなので、ビルドでは `lib/libc.a` になり、`kernel.ld` がそれをユーザーページ
(`__user_start`〜`__user_end`) に置く ([04-code-boot.md](04-code-boot.md))。カーネルの関数を呼べないので、
`lib.c` は `kernel.h` を include せず、`itron.h` と `exd.h` だけを使う。

### 1.3 int $0x99 から syscall_dispatch まで

`int $0x99` を実行すると、CPU は TSS の `esp0` が指す Task 1 のカーネルスタックに切り替え、SS・ESP・EFLAGS・CS・EIP を push して
`intr_syscall` (intr.s) に入る。`intr_syscall` は SAVE_ALL で残りのレジスタを push し、カーネルロックを取り、
ESP (= `struct pt_regs *`) を引数にして `c_intr_syscall()` (interrupt.c) を呼ぶ。
この部分は [07-code-entry.md §2.6](07-code-entry.md#26-intr_syscall) で 1 命令ずつ読んだ。フレームの形は [05-interrupt.md §6.2](05-interrupt.md#62-save_all-が作るフレーム) にある。

```c
	regs->eax = syscall_dispatch(regs->eax, regs->ebx, regs->ecx,
				     regs->edx, regs->esi, regs->edi);
```

SAVE_ALL が push したユーザーの EAX〜EDI が、そのまま `syscall_dispatch()` の 6 つの引数になる。
`sig_sem(1)` では `syscall_dispatch(-0x23, 1, 0, 0, 0, 0)` である。

### 1.4 syscall_dispatch

```c
ER_UINT
syscall_dispatch(FN fncd, VP_INT a1, VP_INT a2, VP_INT a3, VP_INT a4,
		 VP_INT a5)
{
	switch (fncd) {
	case TFN_CRE_TSK:
		return sys_cre_tsk(a1, (const T_CTSK *)a2);
	case TFN_SLP_TSK:
		return sys_slp_tsk();
	case TFN_WUP_TSK:
		return sys_wup_tsk(a1);
	...
	case TFN_SIG_SEM:
		return sys_sig_sem(a1);
	...
	case TFN_PSND_DTQ:		/* same as ipsnd_dtq, from a task */
		return sys_ipsnd_dtq(a1, a2);
	...
	default:
		return E_NOSPT;
	}
}
```

`switch` 文がこのカーネルの「システムコール表」のすべてである。引数はレジスタの値、つまりただの 32 ビット整数として届くので、
各 `case` が呼ぶ関数の型に合わせてキャストする。ポインタをキャストするだけで使えるのは、
カーネルとユーザータスクが同じアドレス空間にあり、Ring 0 のカーネルはユーザーページも読み書きできるからである。
`TFN_PSND_DTQ` だけは、別名のサービスの本体 `sys_ipsnd_dtq()` を呼ぶ。`psnd_dtq` (タスクから) と
`ipsnd_dtq` (割り込みハンドラから) は、待たずに送るという中身が同じで、呼び出し元が違うだけだからである (§5.4)。

| `case` | 呼ぶ関数 | 引数の渡し方 |
|---|---|---|
| `TFN_CRE_TSK` / `CRE_SEM` / `CRE_DTQ` | `sys_cre_*` | `a1` = ID、`a2` をパケットのポインタ (`const T_CTSK *` など) に |
| `TFN_WUP_TSK` / `SIG_SEM` / `WAI_SEM` | `sys_wup_tsk` など | `a1` = ID |
| `TFN_SLP_TSK` | `sys_slp_tsk` | なし |
| `TFN_DLY_TSK` | `sys_dly_tsk` | `a1` = `dlytim` |
| `TFN_PSND_DTQ` | `sys_ipsnd_dtq` | `a1` = ID、`a2` = 送るデータ |
| `TFN_RCV_DTQ` | `sys_rcv_dtq` | `a1` = ID、`a2` を `VP_INT *` に |
| `TFN_EXD_VGA_WRITE` | `sys_print_at` | `a1` = row、`a2` = col、`a3` を `const char *` に、`a4` = attr |
| `TFN_EXD_VGA_DEC` | `sys_print_dec_at` | `a1`〜`a5` = row、col、n、width、attr |
| `TFN_EXD_SET_KEY_DTQ` | `sys_set_key_dtq` | `a1` = ID |
| それ以外 | — | `E_NOSPT` を返す |

`attr` (`UB`) は、関数の引数の型への暗黙の変換で下位 8 ビットだけが残る。
スタブ側でも同じ型から `VP_INT` に広げて渡しているので、値は元に戻る。

### 1.5 sys_sig_sem から戻り値まで

`TFN_SIG_SEM` の `case` は `sys_sig_sem(1)` を呼ぶ。バケツがすべて出払って CPU 1 の Task 4 が `wai_sem(1)` で待っていれば
`make_ready(4)` で起こし、待っていなければ `semcnt` を 1 増やして、`E_OK` を返す (§4.3)。
Task 4 が待っていた場合の戻り道は次のとおりである。

1. `syscall_dispatch()` が `E_OK` (0) を返し、`c_intr_syscall()` がそれを `regs->eax` に書く。
   `regs` は Task 1 のカーネルスタック上のフレームなので、保存されたユーザーの EAX が 0 に置き換わる
2. `intr_syscall` は `intr_return` へ進む。`make_ready()` が両 CPU の `switch_request` を立てたので `switch_task()` が `schedule(0)` を呼ぶが、
   Task 4 は CPU 1 のタスクなので CPU 0 では Task 1 が選ばれ続け、同じフレームが返る。
   Task 4 は、CPU 1 の次の割り込みの出口で `schedule(1)` に選ばれる
3. `intr_resume` がロックを放し、RESTORE_ALL がフレームから EAX = 0 を含むレジスタを戻し、`iret` で Ring 3 へ戻る
4. `call_kernel()` の `int $0x99` の次の命令で EAX = 0 が `ret` に入り、`sig_sem()` が `E_OK` を返す

呼んだサービスが待ちに入る場合 (Task 1 の次の `rcv_dtq(4, &data)` でデータキュー 4 が空のときなど) は、2 で別のタスクのフレームが返る。
Task 1 のフレームに書いた `E_OK` は、待ちが終わって Task 1 が再び選ばれたときに EAX に入る。
このカーネルの待ちはどれも正常に終わるので、待ちを終わらせる側がこの値を書き換えることはない ([09-code-kernel.md](09-code-kernel.md) の `make_wait`)。

---

## 2. lib/lib.c と include/exd.h: ユーザー側のスタブ

### 2.1 ITRON のサービス

```c
ER
rcv_dtq(ID dtqid, VP_INT *p_data)
{
	return call_kernel(TFN_RCV_DTQ, dtqid, (VP_INT)p_data, 0, 0, 0);
}
```

10 個のスタブはどれもこの形で、違うのは機能コードと引数の並びだけである。
ポインタの引数は `(VP_INT)` で整数にしてから渡す (EBX〜EDI に入れるため)。

| スタブ | 機能コード | EBX (a1) | ECX (a2) |
|---|---|---|---|
| `cre_tsk(tskid, pk_ctsk)` | `TFN_CRE_TSK` | `tskid` | `pk_ctsk` |
| `slp_tsk()` | `TFN_SLP_TSK` | 0 | 0 |
| `wup_tsk(tskid)` | `TFN_WUP_TSK` | `tskid` | 0 |
| `dly_tsk(dlytim)` | `TFN_DLY_TSK` | `dlytim` | 0 |
| `cre_sem(semid, pk_csem)` | `TFN_CRE_SEM` | `semid` | `pk_csem` |
| `sig_sem(semid)` / `wai_sem(semid)` | `TFN_SIG_SEM` / `TFN_WAI_SEM` | `semid` | 0 |
| `cre_dtq(dtqid, pk_cdtq)` | `TFN_CRE_DTQ` | `dtqid` | `pk_cdtq` |
| `psnd_dtq(dtqid, data)` | `TFN_PSND_DTQ` | `dtqid` | `data` |
| `rcv_dtq(dtqid, p_data)` | `TFN_RCV_DTQ` | `dtqid` | `p_data` |

ITRON のサービスは引数が 2 つ以下なので、EDX・ESI・EDI (a3〜a5) はどれも 0 である。

### 2.2 拡張サービスと exd.h

```c
void print_at(int row, int col, const char *s, UB attr);
void print_dec_at(int row, int col, UW n, int width, UB attr);
void set_key_dtq(ID dtqid);
```

`exd.h` は、ITRON の仕様にない 3 つの拡張サービスの宣言である。`itron.h` と分けてあるのは、
どこまでが仕様のサービスかを読み手が区別できるようにするためである。
Ring 3 のタスクは VGA のメモリに触れないので、画面出力もシステムコールにする ([02-demo.md](02-demo.md))。

```c
void
print_at(int row, int col, const char *s, UB attr)
{
	call_kernel(TFN_EXD_VGA_WRITE, row, col, (VP_INT)s, attr, 0);
}
```

| スタブ | 機能コード | EBX | ECX | EDX | ESI | EDI |
|---|---|---|---|---|---|---|
| `print_at` | `TFN_EXD_VGA_WRITE` | row | col | s | attr | 0 |
| `print_dec_at` | `TFN_EXD_VGA_DEC` | row | col | n | width | attr |
| `set_key_dtq` | `TFN_EXD_SET_KEY_DTQ` | dtqid | 0 | 0 | 0 | 0 |

拡張サービスは `void` を返し、`call_kernel()` の戻り値 (常に `E_OK`) を捨てる。
`print_dec_at` は、引数を 5 つとも使う唯一のサービスである。

---

## 3. kernel/syscall.c: 拡張サービスの本体

```c
static ER
sys_print_at(int row, int col, const char *s, UB attr)
{
	video_write_at(row, col, s, attr);
	return E_OK;
}
	...
extern ID	key_dtq_id;

static ER
sys_set_key_dtq(ID dtqid)
{
	key_dtq_id = dtqid;
	return E_OK;
}
```

| 関数 | 呼ぶもの | 補足 |
|---|---|---|
| `sys_print_at` | `video_write_at()` | `s` はユーザーページの文字列。カーネルがそのまま読む |
| `sys_print_dec_at` | `video_write_dec_at()` | 10 進数で右詰め |
| `sys_set_key_dtq` | — | `key_dtq_id` (keyboard.c) に書くだけ |

`video_*` は [06-code-init.md §3.5](06-code-init.md#35-位置を指定して書く関数) で読んだ。3 つとも `static` で、呼ばれるのは `syscall_dispatch()` からだけである。
どれもカーネルロックを持った状態で実行されるので、2 つの CPU の画面出力が混ざることはない ([11-smp.md](11-smp.md))。
画面を消す拡張サービスはない。画面は起動時に `video_init()` が一度消し、デモはその上に書くだけである。
`key_dtq_id` は、キーボードの割り込みハンドラ `key_intr()` が文字を送るデータキューの ID で、0 なら送らない。
Task 4 が起動時に `set_key_dtq(1)` を呼ぶまでは 0 のままで、それまでのキーは捨てられる ([12-code-smp.md](12-code-smp.md))。

---

## 4. kernel/sys_sem.c: セマフォ

### 4.1 T_SEM と sem[]

```c
typedef struct {
	UINT	semcnt;
} T_SEM;

static T_SEM	sem[MAX_SEMID + 1];
```

セマフォの状態は、残っている資源の数 `semcnt` だけである。待っているタスクの列は `T_SEM` には持たず、
`tsk[]` の `tskwait == TTW_SEM`、`wobjid == semid` で表す ([08-kernel.md](08-kernel.md))。
`maxsem` を保存しないので、上限を超えた `sig_sem` は検出しない。

### 4.2 sys_cre_sem

```c
ER
sys_cre_sem(ID semid, const T_CSEM *pk_csem)
{
	sem[semid].semcnt = pk_csem->isemcnt;
	return E_OK;
}
```

資源の初期値を書くだけである。デモの Task 1 は `isemcnt = 3`、`maxsem = 3` (`NUM_BUCKETS`) のセマフォ 1 を作る (計数セマフォ)。
資源の数はバケツの数で、文字を持って走るタスク (Task 2、3、1) の数と同じ 3 にしてある ([02-demo.md](02-demo.md))。

### 4.3 sys_sig_sem

```c
ER
sys_sig_sem(ID semid)
{
	ID	waiter = first_waiter(TTW_SEM, semid);

	if (waiter != 0)
		make_ready(waiter);
	else
		sem[semid].semcnt++;
	return E_OK;
}
```

資源を 1 つ返す。待っているタスクがいれば、その資源を数えずに先頭のタスクへ直接渡す。
起こされたタスクの `wai_sem` は、待ちに入ったときにフレームの EAX に書かれた `E_OK` をそのまま返す。

`semcnt` を増やしてから起こした側に減らさせるのではなく「渡した」ことにするのは、2 つの CPU があるからである。
`make_ready()` から起こされたタスクが実際に動き出すまでには、別の CPU なら最大で APIC タイマーの 1 周期 (約 8.4 ms) かかる。
`semcnt` を 1 にしておくと、その間に `sig_sem` を呼んだ側のタスクが再び `wai_sem` を呼んで資源を取ってしまうことがある。
待っているタスクがいるなら `semcnt` は必ず 0 である (`sys_wai_sem()` は `semcnt` が 0 のときだけ待つ) ので、この扱いで数が合う。

### 4.4 sys_wai_sem

```c
ER
sys_wai_sem(ID semid)
{
	if (sem[semid].semcnt > 0) {
		sem[semid].semcnt--;
		return E_OK;
	}
	make_wait(running_task(), TTW_SEM, semid);
	return E_OK;
}
```

資源があれば 1 つ取ってすぐ戻り、なければ `sig_sem` が資源を渡すまで待つ。待つ場合の最後の `E_OK` は、
呼んだタスクのフレームの EAX に書かれ、`sys_sig_sem()` に起こされて再び選ばれたときの戻り値になる。

デモでは、CPU 1 の Task 4 (`kbd_task`) が文字をリレーに流す前に `wai_sem(1)` でバケツを 1 つ取り、
CPU 0 の Task 1 が最後にその文字を表示してから `sig_sem(1)` で返す (user.c)。バケツは 3 つなので、
1 文字目がリレーを通り抜ける (3 区間 × 0.2 秒 = 約 0.6 秒) より速く 4 文字を打つと、4 文字目で Task 4 が待つ。その場面を追う。

```
 (1) CPU 1: Task 4 が "sem 1: wait" を表示して wai_sem(1)。semcnt = 0 (3 つとも出払っている)
     make_wait(4, TTW_SEM, 1)。出口で schedule(1) が Task 2 (動ける状態なら) か Task 6 (アイドル) を選ぶ

 (2) CPU 0: Task 1 が 1 文字目を表示して sig_sem(1)
     first_waiter(TTW_SEM, 1) = 4 → make_ready(4)。semcnt は 0 のまま (Task 4 に渡した)

 (3) CPU 1: 次の APIC タイマー割り込みの出口で schedule(1) が Task 4 (優先度 1) を選ぶ
     Task 4 の wai_sem が E_OK を返し、"sem 1: wait" を消して 4 文字目を dtq 2 へ送る
```

待つ側 (CPU 1) と返す側 (CPU 0) が別の CPU なので、(2) の `make_ready()` は CPU 0 で動き、
その結果を CPU 1 が (3) で拾う。待っている間に打ったキーは、データキュー 1 にたまって順番を待つ ([02-demo.md](02-demo.md))。

---

## 5. kernel/sys_dtq.c: データキュー

### 5.1 T_DTQ と領域

```c
#define DTQ_AREA_WORDS	16

typedef struct {
	VP_INT	*data;
	UINT	dtqcnt;
	UINT	head;
	UINT	count;
} T_DTQ;

static T_DTQ	dtq[MAX_DTQID + 1];
static VP_INT	dtq_area[MAX_DTQID + 1][DTQ_AREA_WORDS];
```

データキューは 1 ワード (`VP_INT`) のデータを先着順に運ぶ。送る相手がまだ受け取らないデータは、`dtqcnt` ワードのリングバッファにためる。

- `data`: リングの先頭アドレス。常に `dtq_area[dtqid]`
- `dtqcnt`: リングの大きさ (ワード数)
- `head`: いちばん古いデータの添字。常に 0 ≤ `head` < `dtqcnt`
- `count`: たまっているデータの数。常に 0 ≤ `count` ≤ `dtqcnt`

`DTQ_AREA_WORDS` = 16 は、デモでいちばん大きいキーボード用キュー (`dtqcnt = 16`) がちょうど収まるように選んだ値である。
リレー用のキュー 2〜4 は `dtqcnt = 3` (`NUM_BUCKETS`) で、16 ワードのうち 3 ワードだけを使う。
`dtq_area[]` は 5 × 16 × 4 = 320 バイトで、`.bss` に置かれる。`dtqcnt` がこれを超えても検出しない。

### 5.2 sys_cre_dtq

```c
ER
sys_cre_dtq(ID dtqid, const T_CDTQ *pk_cdtq)
{
	dtq[dtqid].data = dtq_area[dtqid];
	dtq[dtqid].dtqcnt = pk_cdtq->dtqcnt;
	dtq[dtqid].head = 0;
	dtq[dtqid].count = 0;
	return E_OK;
}
```

カーネルの `dtq_area[dtqid]` を領域にし、リングを空にする。パケットの `dtq` (利用者が用意する領域) は読まない。
μITRON 4.0 では `dtq` に領域を渡せるが、このカーネルは `NULL` (カーネルが用意する) だけを受け付ける。
デモの Task 2 は `dtq = NULL`、`dtqcnt = 16` でデータキュー 1 を作るので、`dtq_area[1]` が使われる。
Task 1 が作るデータキュー 2〜4 も同じで、それぞれ `dtq_area[2]`〜`dtq_area[4]` を使う。
`dtqcnt = 0` は扱わない。後の `% q->dtqcnt` が 0 除算になるからである。

### 5.3 リングの添字の計算

データが入っている位置は、`head` から数えて `count` 個である。

```
 添字:  head, (head + 1) % dtqcnt, ..., (head + count - 1) % dtqcnt
 次に書く位置 (末尾の次):  (head + count) % dtqcnt
 空:    count == 0
 満杯:  count == dtqcnt
```

末尾の添字 (`tail`) を持たずに `count` を持つのは、空と満杯を区別するためである。`head` と `tail` だけだと、
どちらの場合も `head == tail` になってしまう。`count` なら、リングの全部 (`dtqcnt` 個) を使い切れる。

`dtqcnt` = 16 で、端をまたぐ例を追う。

```
 最初:   head = 14, count = 2   データは data[14], data[15]
 送信:   (14 + 2) % 16 = 0 に書く            → count = 3   (data[14], data[15], data[0])
 受信:   data[14] を返し、head = (14 + 1) % 16 = 15, count = 2
 受信:   data[15] を返し、head = (15 + 1) % 16 = 0,  count = 1
 受信:   data[0]  を返し、head = 1,  count = 0   (空)
```

`head` は受信のたびに `% dtqcnt` で折り返すので、`dtqcnt` 未満に保たれる。`head + count` は最大でも 2 × `dtqcnt` − 1 で、`UINT` があふれることはない。

### 5.4 sys_ipsnd_dtq

```c
ER
sys_ipsnd_dtq(ID dtqid, VP_INT data)
{
	T_DTQ	*q = &dtq[dtqid];
	ID	waiter = first_waiter(TTW_RDTQ, dtqid);

	if (waiter != 0) {
		*(VP_INT *)tsk[waiter].wait_buf = data;
		make_ready(waiter);
		return E_OK;
	}
	if (q->count == q->dtqcnt)
		return E_TMOUT;
	q->data[(q->head + q->count) % q->dtqcnt] = data;
	q->count++;
	return E_OK;
}
```

データを 1 つ、待たずに送る。この関数は 2 つのサービスの本体を兼ねる。

| サービス | 呼び出し元 | 入り方 |
|---|---|---|
| `ipsnd_dtq` | 割り込みハンドラ `key_intr()` (keyboard.c) | カーネルの中から直接呼ぶ。機能コードはない |
| `psnd_dtq` | タスク (デモでは Task 4、2、3) | `int $0x99` → `syscall_dispatch()` の `TFN_PSND_DTQ` (§1.4) |

名前の `i` は「割り込みハンドラから呼ぶ」の意味である。μITRON では両者を別のサービスとして定義するが、
このカーネルでは中身が同じなので、1 つの関数で済ませている。どちらの入り方でもカーネルロックの内側で実行される
(IRQ 1 は `intr_irq1`、システムコールは `intr_syscall` が、SAVE_ALL の直後にロックを取る)。

1. 受信を待っているタスク (`TTW_RDTQ`、`wobjid == dtqid`) がいれば、リングを通さず、そのタスクの `wait_buf` が指す場所に直接書いて起こす。
   たとえばキーボードの割り込みでは、`wait_buf` は Task 4 (`kbd_task`) のユーザースタック上の変数 `data` を指している。
   Task 4 は CPU 1 のタスクだが、`make_ready()` は両 CPU に `switch_request` を立てるので、CPU 1 は次の APIC タイマー割り込みで Task 4 に切り替える。
   CPU 1 の Task 2 が `psnd_dtq(3, data)` で CPU 0 の Task 3 を起こすときも、同じ仕組みで CPU をまたぐ
2. 待っているタスクがいなければ、満杯なら捨てて `E_TMOUT`、そうでなければ末尾の次 `(head + count) % dtqcnt` に書く。
   デモのリレー用キュー (2〜4) は、途中の文字が最大でもバケツの数 (3) なので満杯にならない

受信待ちのタスクがいるとき、リングは必ず空である (`sys_rcv_dtq()` は空のときだけ待つ)。
そのため、待っているタスクに直接渡しても、先にリングにたまったデータを追い越すことはなく、先着順が保たれる。
`running_task()` を使わないのは、`ipsnd_dtq` として割り込みハンドラの中で呼ばれたとき、それが割り込まれた無関係のタスクを返すからである。

### 5.5 sys_rcv_dtq

```c
ER
sys_rcv_dtq(ID dtqid, VP_INT *p_data)
{
	T_DTQ	*q = &dtq[dtqid];
	ID	me = running_task();

	if (q->count > 0) {
		*p_data = q->data[q->head];
		q->head = (q->head + 1) % q->dtqcnt;
		q->count--;
		return E_OK;
	}
	tsk[me].wait_buf = p_data;
	make_wait(me, TTW_RDTQ, dtqid);
	return E_OK;
}
```

いちばん古いデータを受け取る。データがあれば `data[head]` を `*p_data` に書き、`head` を 1 つ進め (`% dtqcnt` で折り返す)、`count` を減らす。
空なら、送る側が書き込めるように `p_data` を `tsk[me].wait_buf` に残してから待つ。
待った場合のデータは `sys_ipsnd_dtq()` が `wait_buf` 経由で書き、戻り値は待ちに入ったときにフレームの EAX に書かれた `E_OK` である。

---

## 関連ドキュメント

- [08-kernel.md](08-kernel.md) — 待ち行列、セマフォ、データの受け渡し
- [05-interrupt.md](05-interrupt.md) — システムコールのレジスタの約束、戻り値と待ち
- [02-demo.md](02-demo.md) — デモがセマフォとデータキューをどう使うか
- [11-smp.md](11-smp.md) — カーネルロック、CPU 1 への起床の伝わり方

---

[← 9. コードを読む: タスクとスケジューラ](09-code-kernel.md) ・ [目次](00-guide.md) ・ [11. SMP: 2 つの CPU で動かす →](11-smp.md)
