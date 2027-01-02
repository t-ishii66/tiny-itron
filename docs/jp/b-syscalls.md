# 付録 B. システムコール対応表

タスクが呼ぶサービスコールが、どの機能コードで、どのスタブ・カーネル関数を通って実行されるかを 1 つの表にまとめる。
1 回の呼び出しを端から端まで追った説明は [10 §1](10-code-ipc.md#1-1-つの呼び出しを端から端まで追う-sig_sem1) にある。

---

## 1. 呼び出しの経路

どのサービスコールも、同じ経路を通る。

```
 タスク (Ring 3)                          カーネル (Ring 0)
 wai_sem(1)                               intr_syscall (intr.s)       入口: SAVE_ALL、kernel_lock()
  └ call_kernel(TFN_WAI_SEM, 1, ...)  ──▶   c_intr_syscall (interrupt.c)
     EAX = 機能コード、EBX〜EDI = 引数        └ syscall_dispatch (syscall.c)   機能コードで switch
     int $0x99                                   └ sys_wai_sem (sys_sem.c)      サービスの本体
                                          intr_return (intr.s)        出口: switch_task()、iret
```

- ユーザー側のスタブは `lib/lib.c`、機能コードは `include/itron.h` にある ([10 §2](10-code-ipc.md#2-liblibc-と-includeexdh-ユーザー側のスタブ))
- 戻り値は `c_intr_syscall()` がタスクの保存フレームの EAX に書き、`iret` の後にタスクの EAX に戻る
  ([7](07-code-entry.md)、[8 §6.3](08-kernel.md#63-待ちから戻ったときの戻り値))
- 機能コードは μITRON 4.0 仕様の値である。拡張サービス (-0xE3 以下) はこのカーネル独自で、値は v0.0.1 と同じ

---

## 2. ITRON のサービス

| サービス | 機能コード | カーネル関数 | ファイル | 待つもの (`tskwait`) | 起こす側 | 説明 |
|---|---:|---|---|---|---|---|
| `cre_tsk(tskid, pk_ctsk)` | -0x05 | `sys_cre_tsk` | sys_tsk.c | — | — | [8 §5](08-kernel.md#5-タスク管理のサービスコール)、[9 §4.1](09-code-kernel.md#41-sys_cre_tsk) |
| `slp_tsk()` | -0x11 | `sys_slp_tsk` | sys_tsk.c | `TTW_SLP` (0x01) | `wup_tsk` | [8 §5.1](08-kernel.md#51-slp_tsk-と-wup_tsk)、[9 §4.2](09-code-kernel.md#42-sys_slp_tsk) |
| `wup_tsk(tskid)` | -0x13 | `sys_wup_tsk` | sys_tsk.c | — | — | [8 §5.1](08-kernel.md#51-slp_tsk-と-wup_tsk)、[9 §4.3](09-code-kernel.md#43-sys_wup_tsk) |
| `dly_tsk(dlytim)` | -0x19 | `sys_dly_tsk` | sys_tsk.c | `TTW_DLY` (0x02) | `sched_tick` (PIT) | [8 §6](08-kernel.md#6-時間待ち-dly_tsk)、[9 §4.4](09-code-kernel.md#44-sys_dly_tsk) |
| `cre_sem(semid, pk_csem)` | -0x21 | `sys_cre_sem` | sys_sem.c | — | — | [10 §4.2](10-code-ipc.md#42-sys_cre_sem) |
| `sig_sem(semid)` | -0x23 | `sys_sig_sem` | sys_sem.c | — | — | [8 §7.2](08-kernel.md#72-待ち行列)、[10 §4.3](10-code-ipc.md#43-sys_sig_sem) |
| `wai_sem(semid)` | -0x25 | `sys_wai_sem` | sys_sem.c | `TTW_SEM` (0x04) | `sig_sem` | [8 §7.2](08-kernel.md#72-待ち行列)、[10 §4.4](10-code-ipc.md#44-sys_wai_sem) |
| `cre_dtq(dtqid, pk_cdtq)` | -0x31 | `sys_cre_dtq` | sys_dtq.c | — | — | [10 §5.2](10-code-ipc.md#52-sys_cre_dtq) |
| `psnd_dtq(dtqid, data)` | -0x36 | `sys_ipsnd_dtq` | sys_dtq.c | — | — | [8 §7.3](08-kernel.md#73-データの受け渡し)、[10 §5.4](10-code-ipc.md#54-sys_ipsnd_dtq) |
| `rcv_dtq(dtqid, p_data)` | -0x39 | `sys_rcv_dtq` | sys_dtq.c | `TTW_RDTQ` (0x20) | `psnd_dtq`、`ipsnd_dtq` | [8 §7.3](08-kernel.md#73-データの受け渡し)、[10 §5.5](10-code-ipc.md#55-sys_rcv_dtq) |
| `ipsnd_dtq(dtqid, data)` | なし | `sys_ipsnd_dtq` | sys_dtq.c | — | — | [12](12-code-smp.md)、[10 §5.4](10-code-ipc.md#54-sys_ipsnd_dtq) |

- `ipsnd_dtq` は割り込みハンドラ (`key_intr()`、keyboard.c) 用である。割り込みハンドラはすでにカーネルの中にいるので、
  システムコールを使わずに `sys_ipsnd_dtq()` を直接呼ぶ。そのため機能コードもスタブもない
- `psnd_dtq` はタスクから呼ぶ版で、カーネルの中では `ipsnd_dtq` と同じ関数で処理する。仕様でも、2 つの違いは呼び出せる場所だけである
- 待つサービスも、すぐに `E_OK` を返す。タスクは待ちに入ったまま、その戻り値を保存フレームに持っていて、
  起こされて再開したときに受け取る ([8 §6.3](08-kernel.md#63-待ちから戻ったときの戻り値))
- 起こす側が呼ぶのは、どれも `make_ready()` (sched.c) である。相手が別の CPU のタスクでもよい ([9](09-code-kernel.md))

デモ (user.c) は `slp_tsk` / `wup_tsk` 以外のすべてを使う ([2 §3](02-demo.md#3-使っているカーネルの機能))。

---

## 3. 拡張サービス

μITRON の仕様にない、このカーネル独自のサービスである。宣言は `include/exd.h`。

| サービス | 機能コード | カーネル関数 | 動作 | 説明 |
|---|---:|---|---|---|
| `print_at(row, col, s, attr)` | -0xE3 | `sys_print_at` → `video_write_at` | 画面の (row, col) に文字列を書く | [2 §4.2](02-demo.md#42-拡張サービス)、[10 §3](10-code-ipc.md#3-kernelsyscallc-拡張サービスの本体) |
| `print_dec_at(row, col, n, width, attr)` | -0xE4 | `sys_print_dec_at` → `video_write_dec_at` | 10 進数を右寄せで書く | 同上 |
| `set_key_dtq(dtqid)` | -0xE8 | `sys_set_key_dtq` | キーの送り先のデータキューを決める (`key_dtq_id`) | 同上 |

画面 (0xB8000) はカーネルのページにあり、Ring 3 のタスクは直接書けない。そのため画面への出力もシステムコールにしている
([3 §6](03-boot.md#6-ページング))。

---

## 4. 未実装のサービス

機能コードが `syscall_dispatch()` の `switch` にないと、`E_NOSPT` (-9) が返る。
実装していないサービスの一覧は [8 §8](08-kernel.md#8-μitron-40-仕様との違い) にある。

---

[← 付録 A. 用語集](a-glossary.md) ・ [目次](00-guide.md) ・ [付録 C. 数値と定数 →](c-constants.md)
