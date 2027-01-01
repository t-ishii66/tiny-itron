# コードを読む 5: 同期・通信とシステムコール

ユーザータスクがサービスコールを呼んでから戻り値を受け取るまでの道筋 (`lib/lib.c` → `int $0x99` → `syscall.c`) と、
セマフォ・データキュー・メッセージバッファの実装 (`sys_sem.c`、`sys_dtq.c`、`sys_mbf.c`) を、関数ごとに引用して読む。
3 つのオブジェクトの考え方は [kernel.md §7](kernel.md#7-セマフォデータキューメッセージバッファ) にある。

| ファイル | 行数 | 役割 |
|---|---:|---|
| `lib/lib.c` | 164 | ユーザー側のスタブ。引数をレジスタに入れて `int $0x99` を実行する |
| `include/exd.h` | 30 | 拡張サービス (画面出力など) の宣言 |
| `kernel/syscall.c` | 115 | 機能コード → サービスの振り分け (`syscall_dispatch()`) と、拡張サービスの本体 |
| `kernel/sys_sem.c` | 62 | セマフォ: `cre_sem`、`sig_sem`、`wai_sem`、`pol_sem` |
| `kernel/sys_dtq.c` | 88 | データキュー: `cre_dtq`、`ipsnd_dtq`、`rcv_dtq` |
| `kernel/sys_mbf.c` | 126 | メッセージバッファ: `cre_mbf`、`psnd_mbf`、`trcv_mbf` |

---

## 1. 1 つの呼び出しを端から端まで追う: wup_tsk(3)

デモの Task 1 は、毎周 `wup_tsk(3)` で Task 3 を起こす (`kernel/user.c`)。この 1 回の呼び出しを、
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
([boot.md §6](boot.md#6-ページング))。そこで全部のサービスがこの 1 つの関数を通り、ソフトウェア割り込み 0x99 でカーネルに入る。
0x99 は自由に選んだベクタで、v0.0.1 と同じ値である (`VECT_SYSCALL`、interrupt.h)。

GCC のインラインアセンブラの制約文字が、どの値をどのレジスタに入れるかを決める。

| 制約 | レジスタ | 入るもの |
|---|---|---|
| `"a"(fncd)` | EAX | 機能コード (`TFN_*`、[code-kernel.md](code-kernel.md)) |
| `"b"(a1)` 〜 `"D"(a5)` | EBX、ECX、EDX、ESI、EDI | 引数 1〜5 |
| `"=a"(ret)` | EAX | `int $0x99` から戻った後の値 = 戻り値 |
| `"memory"` | — | カーネルが引数のポインタの先を読み書きしうる、と GCC に伝える |

`"memory"` がないと、GCC は「`int $0x99` はメモリに触らない」と仮定してよい。たとえば `rcv_dtq(2, &data)` の後で
`data` を読むとき、呼び出し前にレジスタに読んでおいた古い値を使うかもしれない。
レジスタの約束の一覧は [interrupt.md §9.2](interrupt.md#92-レジスタの約束) にある。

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

### 1.2 スタブ wup_tsk

```c
ER
wup_tsk(ID tskid)
{
	return call_kernel(TFN_WUP_TSK, tskid, 0, 0, 0, 0);
}
```

スタブは、機能コードと引数を `call_kernel()` の引数の位置に並べるだけである。使わない引数は 0 にする。
`wup_tsk(3)` では `call_kernel(-0x13, 3, 0, 0, 0, 0)` となり、生成コードでは 0 を 4 回、`tskid` を 1 回、
`$0xffffffed` (= -0x13 の 32 ビット表現) を 1 回 push してから `call call_kernel` する。

`lib.c` はユーザー側のコードなので、ビルドでは `lib/libc.a` になり、`kernel.ld` がそれをユーザーページ
(`__user_start`〜`__user_end`) に置く ([code-boot.md](code-boot.md))。カーネルの関数を呼べないので、
`lib.c` は `kernel.h` を include せず、`itron.h` と `exd.h` だけを使う。

### 1.3 int $0x99 から syscall_dispatch まで

`int $0x99` を実行すると、CPU は TSS の `esp0` が指す Task 1 のカーネルスタックに切り替え、SS・ESP・EFLAGS・CS・EIP を push して
`intr_syscall` (intr.s) に入る。`intr_syscall` は SAVE_ALL で残りのレジスタを push し、カーネルロックを取り、
ESP (= `struct pt_regs *`) を引数にして `c_intr_syscall()` (interrupt.c) を呼ぶ。
この部分は [code-entry.md](code-entry.md) で 1 命令ずつ読む。フレームの形は [interrupt.md §6.2](interrupt.md#62-save_all-が作るフレーム) にある。

```c
	regs->eax = syscall_dispatch(regs->eax, regs->ebx, regs->ecx,
				     regs->edx, regs->esi, regs->edi);
```

SAVE_ALL が push したユーザーの EAX〜EDI が、そのまま `syscall_dispatch()` の 6 つの引数になる。
`wup_tsk(3)` では `syscall_dispatch(-0x13, 3, 0, 0, 0, 0)` である。

### 1.4 syscall_dispatch

```c
ER_UINT
syscall_dispatch(FN fncd, VP_INT a1, VP_INT a2, VP_INT a3, VP_INT a4,
		 VP_INT a5)
{
	switch (fncd) {
	case TFN_CRE_TSK:
		return sys_cre_tsk(a1, (const T_CTSK *)a2);
	case TFN_ACT_TSK:
		return sys_act_tsk(a1);
	case TFN_SLP_TSK:
		return sys_slp_tsk();
	case TFN_WUP_TSK:
		return sys_wup_tsk(a1);
	...
	default:
		return E_NOSPT;
	}
}
```

`switch` 文がこのカーネルの「システムコール表」のすべてである。引数はレジスタの値、つまりただの 32 ビット整数として届くので、
各 `case` が呼ぶ関数の型に合わせてキャストする。ポインタをキャストするだけで使えるのは、
カーネルとユーザータスクが同じアドレス空間にあり、Ring 0 のカーネルはユーザーページも読み書きできるからである。

| `case` | 呼ぶ関数 | 引数の渡し方 |
|---|---|---|
| `TFN_CRE_TSK` / `CRE_SEM` / `CRE_DTQ` / `CRE_MBF` | `sys_cre_*` | `a1` = ID、`a2` をパケットのポインタ (`const T_CTSK *` など) に |
| `TFN_ACT_TSK` / `WUP_TSK` / `SIG_SEM` / `WAI_SEM` / `POL_SEM` | `sys_act_tsk` など | `a1` = ID |
| `TFN_SLP_TSK` | `sys_slp_tsk` | なし |
| `TFN_DLY_TSK` | `sys_dly_tsk` | `a1` = `dlytim` |
| `TFN_RCV_DTQ` | `sys_rcv_dtq` | `a1` = ID、`a2` を `VP_INT *` に |
| `TFN_PSND_MBF` / `TRCV_MBF` | `sys_psnd_mbf` / `sys_trcv_mbf` | `a1` = ID、`a2` を `VP` に、`a3` = `msgsz` / `tmout` |
| `TFN_EXD_VGA_WRITE` | `sys_print_at` | `a1` = row、`a2` = col、`a3` を `const char *` に、`a4` = attr |
| `TFN_EXD_VGA_DEC` | `sys_print_dec_at` | `a1`〜`a5` = row、col、n、width、attr |
| `TFN_EXD_VGA_CLEAR` | `sys_clear_screen` | なし |
| `TFN_EXD_VGA_CURSOR` | `sys_set_cursor` | `a1` = row、`a2` = col |
| `TFN_EXD_VGA_FILL` | `sys_fill_at` | `a1`〜`a5` = row、col、count、c、attr |
| `TFN_EXD_SET_KEY_DTQ` | `sys_set_key_dtq` | `a1` = ID |
| それ以外 | — | `E_NOSPT` を返す |

`attr` (`UB`) や `c` (`char`) は、関数の引数の型への暗黙の変換で下位 8 ビットだけが残る。
スタブ側でも同じ型から `VP_INT` に広げて渡しているので、値は元に戻る。

### 1.5 sys_wup_tsk から戻り値まで

`TFN_WUP_TSK` の `case` は `sys_wup_tsk(3)` を呼ぶ。Task 3 が `slp_tsk` で寝ていれば `make_ready(3)` で起こし、
`E_OK` を返す ([code-kernel.md](code-kernel.md))。その後の戻り道は次のとおりである。

1. `syscall_dispatch()` が `E_OK` (0) を返し、`c_intr_syscall()` がそれを `regs->eax` に書く。
   `regs` は Task 1 のカーネルスタック上のフレームなので、保存されたユーザーの EAX が 0 に置き換わる
2. `intr_syscall` は `intr_return` へ進む。`make_ready()` が `switch_request[0]` を立てたので `switch_task()` が `schedule(0)` を呼ぶが、
   Task 3 は Task 1 と同じ優先度 15 で後から並んだので Task 1 が選ばれ続け、同じフレームが返る
3. `intr_resume` がロックを放し、RESTORE_ALL がフレームから EAX = 0 を含むレジスタを戻し、`iret` で Ring 3 へ戻る
4. `call_kernel()` の `int $0x99` の次の命令で EAX = 0 が `ret` に入り、`wup_tsk()` が `E_OK` を返す

呼んだサービスが待ちに入る場合 (`slp_tsk` など) は、2 で別のタスクのフレームが返る。
Task 1 のフレームに書いた戻り値は、待ちが終わって Task 1 が再び選ばれたときに EAX に入る。
待ちを終わらせる側が `release_wait()` で別の値に書き換えることもある ([interrupt.md §11.4](interrupt.md#114-システムコールの戻り値と待ち))。

---

## 2. lib/lib.c と include/exd.h: ユーザー側のスタブ

### 2.1 ITRON のサービス

```c
ER
psnd_mbf(ID mbfid, VP msg, UINT msgsz)
{
	return call_kernel(TFN_PSND_MBF, mbfid, (VP_INT)msg, msgsz, 0, 0);
}

ER_UINT
trcv_mbf(ID mbfid, VP msg, TMO tmout)
{
	return call_kernel(TFN_TRCV_MBF, mbfid, (VP_INT)msg, tmout, 0, 0);
}
```

14 個のスタブはどれもこの形で、違うのは機能コードと引数の並びだけである。
ポインタの引数は `(VP_INT)` で整数にしてから渡す (EBX〜EDI に入れるため)。

| スタブ | 機能コード | EBX (a1) | ECX (a2) | EDX (a3) |
|---|---|---|---|---|
| `cre_tsk(tskid, pk_ctsk)` | `TFN_CRE_TSK` | `tskid` | `pk_ctsk` | 0 |
| `act_tsk(tskid)` / `wup_tsk(tskid)` | `TFN_ACT_TSK` / `TFN_WUP_TSK` | `tskid` | 0 | 0 |
| `slp_tsk()` | `TFN_SLP_TSK` | 0 | 0 | 0 |
| `dly_tsk(dlytim)` | `TFN_DLY_TSK` | `dlytim` | 0 | 0 |
| `cre_sem(semid, pk_csem)` | `TFN_CRE_SEM` | `semid` | `pk_csem` | 0 |
| `sig_sem` / `wai_sem` / `pol_sem(semid)` | `TFN_SIG_SEM` / `WAI_SEM` / `POL_SEM` | `semid` | 0 | 0 |
| `cre_dtq(dtqid, pk_cdtq)` | `TFN_CRE_DTQ` | `dtqid` | `pk_cdtq` | 0 |
| `rcv_dtq(dtqid, p_data)` | `TFN_RCV_DTQ` | `dtqid` | `p_data` | 0 |
| `cre_mbf(mbfid, pk_cmbf)` | `TFN_CRE_MBF` | `mbfid` | `pk_cmbf` | 0 |
| `psnd_mbf(mbfid, msg, msgsz)` | `TFN_PSND_MBF` | `mbfid` | `msg` | `msgsz` |
| `trcv_mbf(mbfid, msg, tmout)` | `TFN_TRCV_MBF` | `mbfid` | `msg` | `tmout` |

ESI・EDI (a4、a5) は、ITRON のサービスではどれも 0 である。

### 2.2 拡張サービスと exd.h

```c
void print_at(int row, int col, const char *s, UB attr);
void print_dec_at(int row, int col, UW n, int width, UB attr);
void clear_screen(void);
void set_cursor(int row, int col);
void fill_at(int row, int col, int count, char c, UB attr);
void set_key_dtq(ID dtqid);
```

`exd.h` は、ITRON の仕様にない 6 つの拡張サービスの宣言である。`itron.h` と分けてあるのは、
どこまでが仕様のサービスかを読み手が区別できるようにするためである。
Ring 3 のタスクは VGA のメモリやカーソルの I/O ポートに触れないので、画面出力もシステムコールにする
([demo.md §4.2](demo.md#42-拡張サービス))。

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
| `fill_at` | `TFN_EXD_VGA_FILL` | row | col | count | c | attr |
| `set_key_dtq` | `TFN_EXD_SET_KEY_DTQ` | dtqid | 0 | 0 | 0 | 0 |
| `clear_screen` | `TFN_EXD_VGA_CLEAR` | 0 | 0 | 0 | 0 | 0 |
| `set_cursor` | `TFN_EXD_VGA_CURSOR` | row | col | 0 | 0 | 0 |

拡張サービスは `void` を返し、`call_kernel()` の戻り値 (常に `E_OK`) を捨てる。
`print_dec_at` と `fill_at` は、引数を 5 つとも使う唯一のサービスである。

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
static ER
sys_clear_screen(void)
{
	video_init();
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
| `sys_fill_at` | `video_fill_at()` | 同じ文字を `count` 個 |
| `sys_clear_screen` | `video_init()` | 起動時と同じ初期化で画面全体を消す |
| `sys_set_cursor` | `video_set_cursor()` | ハードウェアカーソルを動かす |
| `sys_set_key_dtq` | — | `key_dtq_id` (keyboard.c) に書くだけ |

`video_*` は [code-init.md](code-init.md) で読む。6 つとも `static` で、呼ばれるのは `syscall_dispatch()` からだけである。
どれもカーネルロックを持った状態で実行されるので、2 つの CPU の画面出力が混ざることはない
([smp.md §5.4](smp.md#54-画面出力にもロックは-1-つで足りる))。
`key_dtq_id` は、キーボードの割り込みハンドラ `key_intr()` が文字を送るデータキューの ID で、0 なら送らない。
Task 4 が起動時に `set_key_dtq(2)` を呼ぶまでは 0 のままで、それまでのキーは捨てられる ([code-smp.md](code-smp.md))。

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
`tsk[]` の `tskwait == TTW_SEM`、`wobjid == semid` で表す ([kernel.md §7.2](kernel.md#72-待ち行列))。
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

資源の初期値を書くだけである。デモの Task 1 は `isemcnt = 1`、`maxsem = 1` のセマフォ 1 を作る (バイナリセマフォ)。

### 4.3 sys_sig_sem

```c
ER
sys_sig_sem(ID semid)
{
	ID	waiter = first_waiter(TTW_SEM, semid);

	if (waiter != 0)
		release_wait(waiter, E_OK);
	else
		sem[semid].semcnt++;
	return E_OK;
}
```

資源を 1 つ返す。待っているタスクがいれば、その資源を数えずに先頭のタスクへ直接渡す。
`semcnt` を増やしてから起こした側に減らさせるのではなく「渡した」ことにするので、
起こされたタスクが動き出すまでの間に別のタスクが資源を取ってしまうことがない。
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
	make_wait(running_task(), TTW_SEM, semid, TMO_FEVR);
	return E_OK;
}
```

資源があれば 1 つ取ってすぐ戻り、なければ無期限に待つ。待つ場合の最後の `E_OK` は、呼んだタスクのフレームの EAX に一度書かれるが、
`sys_sig_sem()` の `release_wait(waiter, E_OK)` が同じ値で上書きする。
デモは `wai_sem` を使わないが、`user.c` の `pol_sem` を `wai_sem` に書き換えると動作を確かめられる。

### 4.5 sys_pol_sem

```c
ER
sys_pol_sem(ID semid)
{
	if (sem[semid].semcnt == 0)
		return E_TMOUT;
	sem[semid].semcnt--;
	return E_OK;
}
```

資源があれば取り、なければ待たずに `E_TMOUT` を返す。デモの Task 2 と Task 3 はこれで `shared_count` を取り合い、
取れなかったときに `[BUSY]` を表示する ([demo.md §3.2](demo.md#32-task-2-と-task-3-セマフォ))。
`make_wait()` を呼ばないので、状態も `switch_request` も変わらない。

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

- `data`: リングの先頭アドレス。`dtq_area[dtqid]` か、パケットで渡された領域
- `dtqcnt`: リングの大きさ (ワード数)
- `head`: いちばん古いデータの添字。常に 0 ≤ `head` < `dtqcnt`
- `count`: たまっているデータの数。常に 0 ≤ `count` ≤ `dtqcnt`

`DTQ_AREA_WORDS` = 16 は、デモのキーボード用キュー (`dtqcnt = 16`) がちょうど収まるように選んだ値である。
`dtq_area[]` は 5 × 16 × 4 = 320 バイトで、`.bss` に置かれる。`dtqcnt` がこれを超えても検出しない。

### 5.2 sys_cre_dtq

```c
ER
sys_cre_dtq(ID dtqid, const T_CDTQ *pk_cdtq)
{
	if (pk_cdtq->dtq != NULL)
		dtq[dtqid].data = pk_cdtq->dtq;
	else
		dtq[dtqid].data = dtq_area[dtqid];
	dtq[dtqid].dtqcnt = pk_cdtq->dtqcnt;
	dtq[dtqid].head = 0;
	dtq[dtqid].count = 0;
	return E_OK;
}
```

領域を決め、リングを空にする。デモの Task 2 は `dtq = NULL`、`dtqcnt = 16` でデータキュー 2 を作るので、`dtq_area[2]` が使われる。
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
		release_wait(waiter, E_OK);
		return E_OK;
	}
	if (q->count == q->dtqcnt)
		return E_TMOUT;
	q->data[(q->head + q->count) % q->dtqcnt] = data;
	q->count++;
	return E_OK;
}
```

データを 1 つ、待たずに送る。名前の `i` は「割り込みハンドラから呼ぶ」の意味で、呼び出し元は `key_intr()` (keyboard.c) だけである。
IRQ 1 は CPU 0 に届き、`intr_irq1` が SAVE_ALL の直後にカーネルロックを取っているので、ここもロックの内側で実行される。
機能コードはなく、ユーザータスクからは呼べない。

1. 受信を待っているタスク (`TTW_RDTQ`、`wobjid == dtqid`) がいれば、リングを通さず、そのタスクの `wait_buf` が指す場所に直接書いて起こす。
   デモでは `wait_buf` は Task 4 (`kbd_task`) のユーザースタック上の変数 `data` を指している。
   Task 4 は CPU 1 のタスクだが、`release_wait()` は両 CPU に `switch_request` を立てるので、CPU 1 は次の APIC タイマー割り込みで Task 4 に切り替える
2. 待っているタスクがいなければ、満杯なら捨てて `E_TMOUT`、そうでなければ末尾の次 `(head + count) % dtqcnt` に書く

受信待ちのタスクがいるとき、リングは必ず空である (`sys_rcv_dtq()` は空のときだけ待つ)。
そのため、待っているタスクに直接渡しても、先にリングにたまったデータを追い越すことはなく、先着順が保たれる。
`running_task()` を使わないのは、割り込みハンドラの中ではそれが割り込まれた無関係のタスクを返すからである。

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
	make_wait(me, TTW_RDTQ, dtqid, TMO_FEVR);
	return E_OK;
}
```

いちばん古いデータを受け取る。データがあれば `data[head]` を `*p_data` に書き、`head` を 1 つ進め (`% dtqcnt` で折り返す)、`count` を減らす。
空なら、送る側が書き込めるように `p_data` を `tsk[me].wait_buf` に残してから無期限に待つ。
待った場合のデータは `sys_ipsnd_dtq()` が `wait_buf` 経由で書き、戻り値 `E_OK` は `release_wait()` がフレームの EAX に書く。

---

## 6. kernel/sys_mbf.c: メッセージバッファ

### 6.1 T_MBF と領域

```c
#define MBF_AREA_BYTES	256

typedef struct {
	UB	*area;
	SIZE	mbfsz;
	UINT	head;
	UINT	used;
} T_MBF;

static T_MBF	mbf[MAX_MBFID + 1];
static UB	mbf_area[MAX_MBFID + 1][MBF_AREA_BYTES];
```

メッセージバッファは可変長のバイト列を運び、データキューと違って中身をコピーする。送った側は `psnd_mbf` から戻ればすぐに自分のバッファを使い直せる。
メッセージは `mbfsz` バイトのリングに「長さ (`UINT`、4 バイト) + 本体」の形で順に並ぶ。

- `area`: リングの先頭アドレス。`mbf_area[mbfid]` か、パケットで渡された領域
- `mbfsz`: リングのバイト数
- `head`: いちばん古いメッセージの長さの先頭のオフセット。常に 0 ≤ `head` < `mbfsz`
- `used`: 使用中のバイト数 (長さの 4 バイトも含む)。常に 0 ≤ `used` ≤ `mbfsz`

`MBF_AREA_BYTES` = 256 は、デモの行バッファ (`mbfsz = 256`) に合わせて選んだ値である。
1 行は最大 56 バイト (`LINE_MAX`、user.c) なので、長さを含めて 60 バイト。256 バイトには最大の行が 4 つ (240 バイト) まで入る。

![メッセージバッファの形](../images/jp/mbf-ring.svg)

### 6.2 copy_bytes

```c
static void
copy_bytes(UB *to, const UB *from, UINT n)
{
	UINT	i;

	for (i = 0; i < n; i++)
		to[i] = from[i];
}
```

`memcpy` の代わりである。カーネルは C ライブラリとリンクしない (`-ffreestanding`) ので、自分で書く。
使うのは `sys_psnd_mbf()` が待っている受信者のバッファへ直接コピーするときだけである。

### 6.3 ring_put と ring_get

```c
static void
ring_put(T_MBF *b, const UB *from, UINT n)
{
	UINT	i;

	for (i = 0; i < n; i++)
		b->area[(b->head + b->used + i) % b->mbfsz] = from[i];
	b->used += n;
}

static void
ring_get(T_MBF *b, UB *to, UINT n)
{
	UINT	i;

	for (i = 0; i < n; i++)
		to[i] = b->area[(b->head + i) % b->mbfsz];
	b->head = (b->head + n) % b->mbfsz;
	b->used -= n;
}
```

- `ring_put` は末尾 (`head + used`) に `n` バイトを足す。`i` バイト目は `(head + used + i) % mbfsz` に入る。`head` は変えない
- `ring_get` は先頭 (`head`) から `n` バイトを取る。`i` バイト目は `(head + i) % mbfsz` から読み、`head` を `n` 進めて折り返す

1 バイトごとに `% mbfsz` を計算するので、メッセージの本体も長さの 4 バイトも、リングの端のどこで切れていても正しく折り返す。
「端で 2 回に分けてコピーする」処理を書かずに済むのはこのためである。どちらも空きや残量を確かめない。確かめるのは呼び出し側である。

`mbfsz` = 256 で、端をまたぐ例を追う (長さ 3 のメッセージ `"abc"`。それまでのメッセージはすべて受信済み)。

```
 最初:   head = 250, used = 0
 送信:   ring_put(長さ 3 の 4 バイト) → area[250..253]          used = 4
         ring_put("abc")             → area[254], area[255], area[0]   used = 7
 受信:   ring_get(4 バイト) → area[250..253] から msgsz = 3
                              head = (250 + 4) % 256 = 254,  used = 3
         ring_get(3 バイト) → area[254], area[255], area[0] から "abc"
                              head = (254 + 3) % 256 = 1,    used = 0
```

長さは `UINT` の変数 `msgsz` のメモリをそのまま 4 バイトとしてコピーするので、i386 のリトルエンディアンで
`03 00 00 00` の順に並ぶ。書くのも読むのも同じ CPU のカーネルなので、順番を意識する必要はない。

### 6.4 sys_cre_mbf

```c
ER
sys_cre_mbf(ID mbfid, const T_CMBF *pk_cmbf)
{
	if (pk_cmbf->mbf != NULL)
		mbf[mbfid].area = pk_cmbf->mbf;
	else
		mbf[mbfid].area = mbf_area[mbfid];
	mbf[mbfid].mbfsz = pk_cmbf->mbfsz;
	mbf[mbfid].head = 0;
	mbf[mbfid].used = 0;
	return E_OK;
}
```

`sys_cre_dtq()` と同じ形で、領域を決めてリングを空にする。デモの Task 1 は `mbf = NULL`、`mbfsz = 256` でメッセージバッファ 1 を作る。
`maxmsz` (56) は保存しない。

### 6.5 sys_psnd_mbf

```c
ER
sys_psnd_mbf(ID mbfid, VP msg, UINT msgsz)
{
	T_MBF	*b = &mbf[mbfid];
	ID	waiter = first_waiter(TTW_RMBF, mbfid);

	if (waiter != 0) {
		copy_bytes(tsk[waiter].wait_buf, msg, msgsz);
		release_wait(waiter, msgsz);
		return E_OK;
	}
	if (b->used + sizeof(UINT) + msgsz > b->mbfsz)
		return E_TMOUT;
	ring_put(b, (UB *)&msgsz, sizeof(UINT));
	ring_put(b, msg, msgsz);
	return E_OK;
}
```

メッセージを待たずに送る。呼び出し元はデモの Task 4 で、Enter か 56 文字で 1 行を送る。

1. 受信を待っているタスク (`TTW_RMBF`) がいれば、その `wait_buf` (Task 1 の `line`) に本体を直接コピーし、
   `release_wait(waiter, msgsz)` で受信側の `trcv_mbf` の戻り値をバイト数にする。長さの 4 バイトはリングにだけ必要なものなので、ここでは書かない
2. いなければ、長さと本体の合計 `sizeof(UINT) + msgsz` が空き `mbfsz - used` に入るか調べる。入らなければ捨てて `E_TMOUT` (Task 4 は戻り値を見ない)
3. 入るなら、`ring_put` で長さ、続けて本体を末尾に足す

受信待ちのタスクがいるとき、リングは必ず空である (`sys_trcv_mbf()` は `used == 0` のときだけ待つ) ので、直接渡しても順番は崩れない。
`msgsz = 0` (何も打たずに Enter) も送れる。リングには長さの 4 バイトだけが入り、受信側は 0 を受け取る。

### 6.6 sys_trcv_mbf

```c
ER_UINT
sys_trcv_mbf(ID mbfid, VP msg, TMO tmout)
{
	T_MBF	*b = &mbf[mbfid];
	ID	me = running_task();
	UINT	msgsz;

	if (b->used > 0) {
		ring_get(b, (UB *)&msgsz, sizeof(UINT));
		ring_get(b, msg, msgsz);
		return msgsz;
	}
	if (tmout == TMO_POL)
		return E_TMOUT;
	tsk[me].wait_buf = msg;
	make_wait(me, TTW_RMBF, mbfid, tmout);
	return E_OK;
}
```

いちばん古いメッセージを `msg` に受け取り、そのバイト数を返す。道は 3 つある。

| 状況 | 動作 | 戻り値 |
|---|---|---|
| `used > 0` | `ring_get` で長さを読み、その長さだけ本体を読む | `msgsz` (0 以上) |
| 空で `tmout == TMO_POL` | 待たない | `E_TMOUT` (-50) |
| 空でそれ以外 | `wait_buf = msg` を残し、`tmout` ティック (`TMO_FEVR` なら無期限) 待つ | 後で `sys_psnd_mbf()` が `msgsz` に、`sched_tick()` が `E_TMOUT` に書き換える |

戻り値の型 `ER_UINT` は、負ならエラー、0 以上ならバイト数である。0 バイトのメッセージの戻り値 0 は `E_OK` と同じ値になるが、
「0 バイト受け取った」と読めば意味は通る。デモの Task 1 は `len > 0` なら行を表示し、`len == 0` なら `-` を表示し、
負 (`E_TMOUT`) なら何もしない。`tmout` = 20 ティックの待ちの時間切れは [code-kernel.md](code-kernel.md) で、
待ちと受け渡しの全体は [kernel.md §7.3](kernel.md#73-データの受け渡し) で説明している。
`msg` の大きさは確かめないので、受信側のバッファは `maxmsz` 以上でなければならない (Task 1 の `line` は 57 バイト)。

---

## 関連ドキュメント

- [kernel.md](kernel.md) — 待ち行列、データの受け渡し、バッファの形
- [interrupt.md](interrupt.md) — システムコールのレジスタの約束、戻り値と待ち
- [demo.md](demo.md) — デモがセマフォ・データキュー・メッセージバッファをどう使うか
- [smp.md](smp.md) — カーネルロック、CPU 1 への起床の伝わり方
- 前の章: [コードを読む 4: タスクとスケジューラ](code-kernel.md)
- 次の章: [コードを読む 6: 2 つ目の CPU とキーボード](code-smp.md)
