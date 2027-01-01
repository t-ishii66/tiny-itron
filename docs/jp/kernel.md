# カーネル: タスクとスケジューラ

μITRON 4.0 のタスクがどう表現され、どの順番で実行され、どう待ち・どう起こされるかを説明する。
対象ファイルは `kernel/kernel.h`、`kernel/sched.c`、`kernel/sys_tsk.c` である。
CPU が実際にタスクを切り替える仕組み (スタックの差し替え) は
[interrupt.md §11](interrupt.md#11-コンテキストスイッチ) で説明する。

---

## 1. μITRON とタスク

μITRON は、組み込み機器向けのリアルタイム OS の仕様である。
このカーネルは μITRON 4.0 のサービスコール (`cre_tsk`、`slp_tsk` など) の名前・引数・
機能コード・エラーコードに合わせている。ただし、デモに必要な範囲だけを、
エラー検出を省いて実装している (§8)。

タスクは、μITRON での実行の単位である。各タスクは次のものを持つ。

- タスク ID (1〜16)
- 優先度 (1 が最も高く、16 が最も低い)
- 状態 (実行中・実行可能・待ちなど)
- 自分専用のスタック 2 本 (ユーザー用とカーネル用。[interrupt.md §10](interrupt.md#10-ring-3-への入り方))

---

## 2. タスクの状態

![タスクの状態遷移](../images/jp/task-states.svg)

| 状態 | 意味 |
|------|------|
| `TTS_NON` | 未生成。起動時は `tsk[]` 全体が 0 = `TTS_NON` になっている (.bss) |
| `TTS_DMT` | 生成済みだが、まだ起動していない |
| `TTS_RDY` | いつでも実行できるが、CPU を割り当てられていない |
| `TTS_RUN` | CPU で実行中。CPU ごとに 1 つだけ |
| `TTS_WAI` | 何かを待っている。何を待っているかは `tskwait` (`TTW_SLP` など) |

状態を変える関数は `sched.c` の 4 つだけである。

- `make_ready(id)`: `TTS_RDY` にする (休止・待ちからの移行)
- `make_wait(id, tskwait, tmout)`: `TTS_WAI` にする。`tmout` は待つ上限のティック数か、`TMO_FEVR` (無期限)
- `release_wait(id, ercd)`: 待ちを終わらせる。`ercd` が、そのタスクが待っていたサービスコールの戻り値になる (§6)
- `schedule(cpu)`: その CPU で次に動かすタスクを選び、`TTS_RUN` にする

`make_ready()` と `make_wait()` は `switch_request[]` を立てる。
実際の切り替えは、次にカーネルから出るとき (`intr_return`) に起きる。

---

## 3. TCB (タスク管理ブロック)

タスクの情報は `tsk[]` 配列 (`kernel/kernel.h` の `T_TSK`) に置く。添字がタスク ID である。

| フィールド | 内容 |
|-----------|------|
| `tskstat` | 状態 (§2) |
| `tskwait` | 待ち状態のとき、何を待っているか (`TTW_SLP`、`TTW_SEM` など) |
| `wobjid` | 待ち状態のとき、どのオブジェクトを待っているか (セマフォ ID など。§7) |
| `wait_buf` | `rcv_dtq` / `trcv_mbf` で待っているとき、届いたデータを書き込む先 (§7) |
| `tskpri` | 優先度 |
| `cpu` | このタスクを実行する CPU (0 または 1) |
| `order` | いまの「列」に並んだ順番 (§4) |
| `wupcnt` | まだ使われていない `wup_tsk` の回数 (§5) |
| `lefttmo` | 待ち状態のとき、時間切れまでの残りティック数。`TMO_FEVR` なら時間切れなし (§6) |
| `kern_esp` | 実行していない間、カーネルスタック上に保存したフレームのアドレス |

GDB では `print tsk[1]` で Task 1 の状態を、`print run_tskid` で各 CPU が実行中のタスク ID を見られる。

---

## 4. スケジューラ

### 4.1 選び方

`schedule(cpu)` は `tsk[]` を 1 から 16 まで順に見て、次の条件を満たすタスクを選ぶ。

1. `cpu` がこの CPU であり、`TTS_RDY` である (実行中のタスクも、いったん `TTS_RDY` に戻して比べる)
2. 優先度が最も高い (数値が最も小さい)
3. 同じ優先度なら、`order` が最も小さい (先に実行可能になった)

```
 例: CPU 0 で Task 1 が slp_tsk() を呼んだ直後

  ID  cpu  tskstat  tskpri  order
   1   0   WAI       15      8     ← 待ちなので対象外
   3   0   RDY       15      7     ← 優先度 15 で order が最小 → 選ばれる
   5   0   RDY       16      2     ← アイドルタスク (優先度が低い)
```

### 4.2 order による先着順

μITRON の仕様では、同じ優先度の実行可能なタスクは「実行可能になった順」に並ぶ。
多くの RTOS はこれを優先度ごとの連結リストで実装するが、このカーネルはリストを使わない。
代わりに、タスクが列に並ぶ (`make_ready()` / `make_wait()`) たびに通し番号 `order_counter` を
1 増やして `order` に書く。番号が小さいほど先に並んだことになる。

- タスクは最大 16 個なので、毎回全部を見てもすぐ終わる。リストの付け替えより読みやすい
- 実行中のタスクは、実行可能になったときの `order` を持ち続ける。後から実行可能になった
  同じ優先度のタスクより番号が小さいので、同じ優先度のタスクには CPU を奪われない
- 待ち行列 (セマフォなどで待つタスクの列) の順番にも、同じ `order` を使う

### 4.3 CPU アフィニティとアイドルタスク

- タスクは、生成したタスク (または `main()` / `ap_main()`) が動いている CPU に固定される (`tsk[].cpu`)。
  CPU 0 用と CPU 1 用のタスクは、同じ `tsk[]` の中で `cpu` の値だけで区別する
- デモでは、CPU 0 の `main()` が Task 1 を、CPU 1 の `ap_main()` が Task 2 を生成する。
  Task 1 が生成する Task 3 は CPU 0 で、Task 2 が生成する Task 4 は CPU 1 で動く ([smp.md](smp.md))
- CPU ごとに、最低優先度 (16) で決して待たないアイドルタスクがある (Task 5 が CPU 0、
  Task 6 が CPU 1)。その CPU の他のタスクがすべて待ちに入っても、`schedule()` は必ずアイドルタスクを選べる。
  アイドルタスクは Ring 3 で空ループするだけである (`hlt` は特権命令なので使えない)

---

## 5. タスク管理のサービスコール

| サービス | 動作 |
|---------|------|
| `cre_tsk(id, pk_ctsk)` | タスクを生成する。`TA_ACT` 属性なら、すぐに `TTS_RDY` にする。生成した CPU で動く |
| `act_tsk(id)` | 休止中 (`TTS_DMT`) のタスクを `TTS_RDY` にする |
| `slp_tsk()` | `wup_tsk` が来るまで待つ (`TTW_SLP`) |
| `wup_tsk(id)` | `slp_tsk` で待っているタスクを `TTS_RDY` にする |
| `dly_tsk(n)` | n ティック待つ (`TTW_DLY`)。n = 0 ならすぐ戻る |

### 5.1 slp_tsk と wup_tsk

`wup_tsk` は、相手がまだ `slp_tsk` を呼んでいなくても失われない。
相手が待っていなければ、起床要求の回数 `wupcnt` を 1 増やしておく。
次にその相手が `slp_tsk` を呼ぶと、`wupcnt` を 1 減らして、待たずにすぐ戻る。

![slp_tsk の前に届いた起床要求](../images/jp/wakeup-early.svg)

デモの Task 1 と Task 3 は、この 2 つで交互に動く (`kernel/user.c`)。

![Task 1 と Task 3 の交代](../images/jp/sleep-wakeup.svg)

---

## 6. 時間待ちとタイムアウト

### 6.1 ティック

時間の単位は PIT の割り込み 1 回 = 1 ティック (1/60 秒、約 16.7 ms) である
([interrupt.md §5](interrupt.md#5-pit-i8254))。μITRON 4.0 はミリ秒を推奨しているが、
換算をなくすためにティックで数える。`dly_tsk(60)` はおよそ 1 秒待つ。

### 6.2 残り時間を数える

タイムアウト付きの待ちに入るとき、`make_wait()` は待つ上限を `tsk[].lefttmo` に書く。
PIT の割り込みのたびに `c_intr_irq0()` が `sched_tick()` を呼び、時間付きで待っている
すべてのタスクの `lefttmo` を 1 減らす。0 になったタスクは待ちを終える。

```
 PIT 割り込み (1/60 秒ごと)
   └▶ sched_tick()
        for (id = 1..16)
          TTS_WAI で lefttmo != TMO_FEVR のタスクだけ:
            lefttmo--
            0 になったら:
              dly_tsk の待ち (TTW_DLY)  → release_wait(id, E_OK)     予定どおり
              それ以外の待ち             → release_wait(id, E_TMOUT)  待っていた事象が来なかった
```

多くの RTOS は、時間切れの近い順に並べた「タイムアウトキュー」を持ち、
先頭だけを見て済ませる (v0.0.1 もそうしていた)。このカーネルは、タスクが 16 個しかないので
毎ティック全部を数え直す。タスクが増えると遅くなるが、何が起きているかはそのまま読める。

### 6.3 戻り値の書き換え

待ちの終わり方によって、サービスコールの戻り値を変える必要がある
(`dly_tsk` なら `E_OK`、待ちの時間切れなら `E_TMOUT`)。
待っているタスクの EAX は、カーネルスタック上に保存したフレームの中にある
([interrupt.md §11.4](interrupt.md#114-システムコールの戻り値と待ち))。
`release_wait()` は `proc_set_return()` (i386/proc.c) でそのフレームの EAX を書き換えてから
`make_ready()` を呼ぶ。タスクが次に選ばれると、RESTORE_ALL がその値を EAX に戻す。

![保存フレームの EAX に戻り値を書く](../images/jp/return-value.svg)

---

## 7. セマフォ・データキュー・メッセージバッファ

### 7.1 3 つのオブジェクト

| オブジェクト | 運ぶもの | 実装したサービス | デモでの使い方 |
|-------------|---------|-----------------|---------------|
| セマフォ (`sys_sem.c`) | 資源の数 | `cre_sem`、`sig_sem`、`wai_sem`、`pol_sem` | sem 1 で `shared_count` を排他 (Task 2 と Task 3) |
| データキュー (`sys_dtq.c`) | 1 ワードのデータ | `cre_dtq`、`ipsnd_dtq` (割り込みハンドラ用)、`rcv_dtq` | dtq 2 でキー 1 文字ずつ (割り込み → Task 4) |
| メッセージバッファ (`sys_mbf.c`) | 可変長のバイト列 (コピーする) | `cre_mbf`、`psnd_mbf`、`trcv_mbf` | mbf 1 で入力した 1 行 (Task 4 → Task 1) |

![キーが Task 1 に届くまで](../images/jp/key-path.svg)

ID はそれぞれ 1〜4 である (`MAX_SEMID` など)。デモが使うのは 1 と 2 だけで、残りは実験用に空けてある。
データ領域は、生成時のパケットで `NULL` を渡すとカーネルの静的配列を使う
(データキューは 16 ワード、メッセージバッファは 256 バイトまで)。

### 7.2 待ち行列

3 つとも、「相手がまだ来ていなければ待つ」「相手が待っていれば直接渡して起こす」という同じ形をしている。
待ち行列もタスクの列と同じく、リストを作らずに `tsk[]` で表す。

- 待つ側: `make_wait(自分, TTW_SEM, semid, tmout)` のように、何を (`tskwait`) と
  どれを (`wobjid`) 待つかを TCB に書く
- 起こす側: `first_waiter(TTW_SEM, semid)` で、その条件で待っているタスクのうち `order` が最も小さい
  (最も早く待ち始めた) ものを探し、`release_wait()` で起こす

```
 例: セマフォ 1 の資源が 0 のとき

  Task 3: wai_sem(1)  → 資源がない → make_wait(3, TTW_SEM, 1, TMO_FEVR)
  Task 2: sig_sem(1)  → first_waiter(TTW_SEM, 1) = 3
                      → release_wait(3, E_OK)    資源は数えずに Task 3 へ直接渡す
  Task 3: wai_sem(1) が E_OK で戻る
```

待ち行列の順番は、どのオブジェクトも先着順 (`TA_TFIFO`) だけにしている。
優先度順 (`TA_TPRI`) にするなら、`first_waiter()` で `schedule()` と同じように先に優先度を比べればよい。

### 7.3 データの受け渡し

`rcv_dtq` と `trcv_mbf` は、データの置き場所 (ユーザーのバッファ) を引数で受け取る。
受け取る側が先に待ちに入った場合、送る側はそのアドレスを知る必要がある。
そこで、待ちに入るときに TCB の `wait_buf` にバッファのアドレスを書いておき、
送る側 (`sys_ipsnd_dtq()` / `sys_psnd_mbf()`) がそこへ直接書き込んでから `release_wait()` を呼ぶ。

```
 Task 1: trcv_mbf(1, line, 20)  → メッセージがない
           tsk[1].wait_buf = line;  make_wait(1, TTW_RMBF, 1, 20)
 Task 4: psnd_mbf(1, "hi", 2)   → first_waiter(TTW_RMBF, 1) = 1
           line に "hi" をコピー;  release_wait(1, 2)
 Task 1: trcv_mbf が 2 (受け取ったバイト数) を返す
         20 ティック以内に来なければ sched_tick() が release_wait(1, E_TMOUT)
```

カーネルとユーザータスクは同じアドレス空間にあるので、カーネルはユーザーのバッファに直接書ける。

### 7.4 バッファの形

待っている相手がいないとき、データはオブジェクトのリングバッファにたまる。

- データキュー: `dtqcnt` 個のワードのリング。`head` (いちばん古いデータ) と `count` (個数) で表す
- メッセージバッファ: `mbfsz` バイトのリング。メッセージごとに「長さ (UINT の 4 バイト) + 本体」を書く

![メッセージバッファの形](../images/jp/mbf-ring.svg)

リングが一杯のとき、`ipsnd_dtq` / `psnd_mbf` は送らずに `E_TMOUT` を返す (キーは捨てられる)。

---

## 8. μITRON 4.0 仕様との違い

短く読みやすくするため、次の点を仕様から外している。各ソースファイルの先頭にも同じことを書いている。

- ID・引数・状態の誤りを検出しない (`E_ID`、`E_PAR`、`E_OBJ`、`E_NOEXS`、`E_QOVR` を返さない)
- `TSK_SELF` (自タスク指定) を受け付けない
- 休止中でないタスクへの `act_tsk` は無視する (起動要求をためない)
- タスクの関数から戻ってはいけない (`ext_tsk` は未実装)
- 時間の単位はミリ秒ではなくティック (約 16.7 ms)
- 待ち行列は先着順 (`TA_TFIFO`) だけ。`TA_TPRI` は未実装
- `sig_sem` が `maxsem` を超えても検出しない。`psnd_mbf` が `maxmsz` を超えても検出しない

実装していないサービスコールは次のとおり。どれも sem / dtq / mbf と同じ「待ち行列 + 起床」の
変形なので、§7 を読めば自分で追加できる。

| 分類 | 未実装 |
|------|--------|
| タスク | `ext_tsk`、`ter_tsk`、`chg_pri`、`ref_tsk`、`tslp_tsk`、`rel_wai`、`sus_tsk` など |
| セマフォ | `twai_sem`、`del_sem`、`ref_sem` |
| データキュー | `snd_dtq`、`psnd_dtq`、`tsnd_dtq`、`prcv_dtq`、`trcv_dtq` など |
| メッセージバッファ | `snd_mbf`、`tsnd_mbf` (送る側の待ち)、`rcv_mbf`、`prcv_mbf` (`trcv_mbf` で代用できる) |
| その他のオブジェクト | イベントフラグ、メールボックス、ミューテックス、ランデブ、メモリプール、周期・アラームハンドラ |

---

## 関連ドキュメント

- [interrupt.md](interrupt.md) — システムコールの入口、コンテキストスイッチ、TSS、キーボード割り込み
- [smp.md](smp.md) — 2 つの CPU、APIC タイマー、カーネルロック
- [boot.md](boot.md) — `main()` までの起動
