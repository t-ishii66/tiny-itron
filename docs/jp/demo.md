# デモ: 画面の見方

`./run.sh` で起動したときに画面に出るデモが、何を表示し、カーネルのどの機能を使っているかを説明する。
対象ファイルは `kernel/user.c` (デモのタスク)、`lib/lib.c`、`include/exd.h`、`i386/video.c` である。
1 行ずつの解説は [code-demo.md](code-demo.md) にある。

---

## 1. 画面

```
  TinyITRON/386 SMP (2 CPU)                             [Ctrl+C to quit]

    Timer tick =       531                          ← ① PIT の割り込み回数

  CPU 0  Task 1  #       70                         ← ② ループの回数
         Task 3  #       70   sem 1: wait           ← ③ セマフォを待っている

  CPU 1  Task 2  #       59   sem 1: LOCK           ← ③ セマフォを持っている
         Task 4  > hellx 12_                        ← ④ キー入力

  shared_count           79                         ← ⑤ セマフォで守られた共有カウンタ

  Copyright (c) 2000-2026 t-ishii66. All rights reserved.
```

CPU 0 のタスク (Task 1、Task 3) は水色、CPU 1 のタスク (Task 2、Task 4) は紫で表示する。

| 番号 | 表示 | 表しているもの |
|-----:|------|--------------|
| ① | `Timer tick =` | PIT の割り込み回数 `timer_ticks`。1 秒に 60 増える。PIT の割り込みハンドラ (`c_intr_irq0()`) が直接書く |
| ② | `#` の後ろ | そのタスクがループを回った回数 `task_count[ID]`。数が止まっていれば、そのタスクは待っている |
| ③ | `sem 1: wait` / `sem 1: LOCK` | Task 2 と Task 3 のセマフォ 1 の取り合い (§3.2)。何も出ていなければセマフォを使っていない |
| ④ | `>` の後ろ | キーボードから入力中の行。`_` が次の文字の位置。Enter で消える |
| ⑤ | `shared_count` | セマフォ 1 を持っているタスクだけが増やす変数。色は最後に増やしたタスクの CPU の色 |

Ctrl+C を押すと QEMU が終了する ([interrupt.md §12.3](interrupt.md#123-ctrlc))。

---

## 2. タスク

| ID | 関数 | CPU | 優先度 | 生成するもの | 役割 |
|---:|------|----:|------:|-------------|------|
| 1 | `first_task` | 0 | 15 | `main()` | セマフォ 1 と Task 3 を生成。画面を描く。Task 3 と交互に動く |
| 3 | `usr_main` | 0 | 15 | Task 1 | Task 1 と交互に動く。セマフォ 1 を Task 2 と取り合う |
| 5 | `idle_task` | 0 | 16 | `main()` | CPU 0 のアイドルタスク |
| 2 | `second_task` | 1 | 15 | `ap_main()` | データキュー 1 と Task 4 を生成。セマフォ 1 を Task 3 と取り合う |
| 4 | `kbd_task` | 1 | 1 | Task 2 | キー入力を表示する |
| 6 | `idle_task` | 1 | 16 | `ap_main()` | CPU 1 のアイドルタスク |

- タスクは、それを生成した側と同じ CPU で動く ([kernel.md §4.3](kernel.md#43-cpu-アフィニティとアイドルタスク))
- 優先度は 1 が最も高い。Task 4 を最も高くしているので、キーが届くと CPU 1 ではすぐに Task 4 が動く
- アイドルタスクは、その CPU の他のタスクがすべて待っているときにだけ動く

---

## 3. 使っているカーネルの機能

### 3.1 Task 1 と Task 3: slp_tsk / wup_tsk

2 つのタスクは同じ CPU 0 の上で、相手を起こしてから自分が眠ることを繰り返す。
同時に動くことはなく、必ず交互に 1 回ずつ数える。そのため、画面の 2 つの数はいつも同じになる
([kernel.md §5.1](kernel.md#51-slp_tsk-と-wup_tsk))。

```
 Task 1: 数える → wup_tsk(3) → slp_tsk()
 Task 3:                       数える → セマフォの 1 ステップ → dly_tsk(6) → wup_tsk(1) → slp_tsk()
```

ループの速さは、Task 3 の `dly_tsk(6)` (6 ティック = 0.1 秒) で決まる。2 つとも 1 秒におよそ 10 回数える。

### 3.2 Task 2 と Task 3: セマフォ

Task 2 (CPU 1) と Task 3 (CPU 0) は、共有の変数 `shared_count` をセマフォ 1 で守りながら増やす。
2 つの CPU で別々に動くタスクどうしの排他制御である。

```
 各タスクのループ 1 回ごとの 1 ステップ (semaphore_step):
   休む      SEM_REST (10) 回の間は何もしない
   取る      "sem 1: wait" を出して wai_sem(1)。相手が持っていれば、返されるまで眠る
             取れたら "sem 1: LOCK"
   持つ      SEM_HOLD (20) 回の間、1 回ごとに shared_count++
   返す      sig_sem(1)。相手が待っていれば、相手を起こす。表示を消す
```

持つ時間 (20 回) が休む時間 (10 回) より長いので、取りに行くと、たいてい相手がまだ持っている。
そのときは `wai_sem` の中で眠り、画面には `sem 1: wait` が残ったまま、そのタスクの数が止まる。

- Task 3 が待っている間は、Task 1 も止まる。Task 1 は Task 3 に起こされるのを待っているからである。
  CPU 0 ではアイドルタスク (Task 5) だけが動く
- 相手が `sig_sem(1)` を呼ぶと、待っていたタスクに資源が直接渡され、別の CPU の上で眠っていたタスクが起きる
  ([kernel.md §7.2](kernel.md#72-待ち行列))
- 2 つのタスクが交互にセマフォを持つので、`shared_count` は 2 つの CPU から順番に増える

GDB で `print shared_count` とすると、画面と同じ値が見える。

### 3.3 キー入力の流れ

![キーが Task 4 に届くまで](../images/jp/key-path.svg)

- CPU 0 のキーボード割り込みハンドラが、1 文字ずつデータキュー 1 に送る ([interrupt.md §12](interrupt.md#12-キーボード-irq-1))
- CPU 1 の Task 4 は `rcv_dtq` で待っており、文字が届くと起きて表示する。
  CPU 1 は次の APIC タイマー割り込み (約 8.4 ms 以内) で Task 4 に切り替わる ([smp.md §4](smp.md#4-apic-タイマー))
- Backspace で 1 文字戻る。Enter を押す (または 59 文字になる) と、行を消す
- 文字は小文字・数字・記号だけである (Shift は無視する)

各オブジェクトの仕組みは [kernel.md §7](kernel.md#7-セマフォとデータキュー) を参照。

---

## 4. 画面への出力

### 4.1 VGA テキスト画面

画面は、物理アドレス 0xB8000 から並ぶ 80 × 25 個の 16 ビットのセルである。

![VGA テキスト画面のセル](../images/jp/vga-cell.svg)

| 値 | 色 | デモでの使い道 |
|----|----|--------------|
| 0x07 | 灰 | タイマー、`shared_count` の見出し、`[Ctrl+C to quit]`、著作権表示 |
| 0x0B | 明るい水色 | CPU 0 (Task 1、Task 3) |
| 0x0C | 明るい赤 | `sem 1: wait` |
| 0x0D | 明るい紫 | CPU 1 (Task 2、Task 4) |
| 0x0E | 黄 | `sem 1: LOCK`、入力中の行 |
| 0x0F | 白 | タイトル |

セルに書けばすぐ画面に出る。BIOS がこのモードにしてあるので、初期化は要らない。
起動時に `video_init()` が画面全体を空白で消し、点滅するハードウェアカーソルを消す
(入力の位置は Task 4 が `_` で示す)。

### 4.2 拡張サービス

タスクは Ring 3 で動き、0xB8000 はカーネルのページなので、タスクは画面に直接書けない
([boot.md §6](boot.md#6-ページング))。そこで、画面への出力は ITRON の仕様にない独自のシステムコール
(拡張サービス、`include/exd.h`) で行う。

| 関数 | 機能コード | 動作 |
|------|-----------|------|
| `print_at(row, col, s, attr)` | -0xE3 | 文字列を書く (`video_write_at()`) |
| `print_dec_at(row, col, n, width, attr)` | -0xE4 | 10 進数を右寄せで書く (`video_write_dec_at()`) |
| `set_key_dtq(dtqid)` | -0xE8 | キーの送り先のデータキューを決める (`key_dtq_id`) |

機能コードの値は v0.0.1 と同じである。

---

## 5. 数値の根拠

| 値 | 場所 | 根拠 |
|----|------|------|
| 6 ティック (`STEP_PAUSE`) | Task 2、Task 3 | 1 秒に約 10 回。目で追える速さとして決めた値 |
| 10 / 20 回 (`SEM_REST` / `SEM_HOLD`) | セマフォ | 持つ時間を休む時間より長くして、相手を待つ場面 (`sem 1: wait`) がよく見えるようにした。各 CPU で 1 秒ほど待つ |
| 59 文字 (`INPUT_MAX`) | Task 4 | 入力欄が 19〜77 列。`_` が 78 列まで来る |
| 16 個 (`dtqcnt`) | データキュー 1 | Task 4 が追いつく前にたまるキーの数。普通に打つ分には十分 |

---

## 関連ドキュメント

- [kernel.md](kernel.md) — タスク、スケジューラ、セマフォ・データキュー
- [smp.md](smp.md) — 2 つの CPU と APIC タイマー
- [interrupt.md](interrupt.md) — キーボード割り込み、システムコール
- [debug.md](debug.md) — GDB でタスクの状態を見る
