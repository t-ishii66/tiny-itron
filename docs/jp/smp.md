# SMP: 2 つの CPU で動かす

2 つ目の CPU をどう起こし、2 つの CPU がカーネルのデータをどう共有しているかを説明する。
対象ファイルは `i386/smp.c`、`i386/main.c`、`i386/start.s`、`i386/intr.s` である。

---

## 1. BSP と AP

電源を入れると、CPU のうち 1 つだけが BIOS を実行し、残りは止まったまま待つ。

- **BSP** (Bootstrap Processor): 最初から動く CPU。このカーネルでは CPU 0
- **AP** (Application Processor): BSP に起こされるまで止まっている CPU。このカーネルでは CPU 1

QEMU を `-smp 2` で起動すると、BSP が 1 つ、AP が 1 つになる。

2 つの CPU はメモリを共有し、同じカーネルのコードとデータを使う。
CPU ごとに別に持つのは次のものだけである。

| CPU ごとのもの | 置き場所 |
|---------------|---------|
| 起動時のスタック | CPU 0: 0x7A0000、CPU 1: 0x770000 (`start.s`、[boot.md](boot.md)) |
| TSS | `tss[0]`、`tss[1]` (`interrupt.c`、[interrupt.md §8](interrupt.md#8-tss)) |
| 実行中のタスク | `run_tskid[0]`、`run_tskid[1]` (`sched.c`) |
| 切り替え要求 | `switch_request[0]`、`switch_request[1]` |
| Local APIC | 各 CPU に 1 つ (§2) |

---

## 2. Local APIC

Local APIC は、CPU ごとに 1 つずつある割り込みコントローラである。
レジスタは物理アドレス 0xFEE00000 からの 4 KB にメモリマップされている。
どの CPU から見てもアドレスは同じだが、各 CPU には自分の Local APIC だけが見える。

このカーネルが使うレジスタは次のとおり (`smp.c`、Intel SDM Vol.3 10.4)。

| オフセット | 名前 | 使い方 |
|-----------|------|-------|
| 0x020 | ID | ビット 24〜31 が APIC ID。QEMU では CPU 0 が 0、CPU 1 が 1 |
| 0x0B0 | EOI | 0 を書くと割り込みの処理完了を伝える |
| 0x0F0 | SVR | ビット 8 を 1 にすると Local APIC が有効になる。下位 8 ビットは spurious 割り込みのベクタ (0xFF) |
| 0x300 | ICR | 書き込むと、他の CPU にメッセージ (IPI) を送る (§3) |
| 0x320 | LVT Timer | APIC タイマーのベクタとモード |
| 0x380 | Initial Count | APIC タイマーの初期値 |
| 0x3E0 | Divide Config | APIC タイマーの分周 |

### 2.1 自分はどの CPU か

`cpu_id()` は ID レジスタを読み、24 ビット右にシフトした値 (0 か 1) を返す。
スケジューラは、これを添字にして `run_tskid[]` や `switch_request[]` を引く。

### 2.2 外部 IRQ は CPU 0 だけに届く

PIT (IRQ 0) とキーボード (IRQ 1) は、これまでどおり PIC (i8259) を通る
([interrupt.md §4](interrupt.md#4-pic-i8259))。PIC は CPU 0 にしかつながっていない。
複数の CPU に IRQ を配る I/O APIC は使わない (設定が複雑になるため)。

そのため、時間待ちを数える `sched_tick()` も、キーボードの `key_intr()` も、CPU 0 だけで動く。

---

## 3. AP の起動

### 3.1 手順

CPU 0 の `main()` が `smp_start_ap()` を呼ぶと、次の順で CPU 1 が動き出す。

```
 CPU 0 (BSP)                                   CPU 1 (AP)
 smp_start_ap()                                (停止中)
   cpu_num = 1
   ICR ← INIT           ─────────────────────▶ 初期化されて STARTUP を待つ
   (待つ)
   ICR ← STARTUP, 3     ─────────────────────▶ リアルモードで CS:IP = 0x0300:0000
   (待つ)                                        = 物理 0x3000 (start.s) から実行
   ICR ← STARTUP, 3     (2 回目。1 回目で       start.s: プロテクトモードへ
                         起きていれば無視される)  cpu_num == 1 → ap_entry
 run_first_task(0)                               ESP = 0x770000
                                                 ap_main()
```

- INIT、STARTUP、STARTUP の順は、Intel の MultiProcessor Specification が定める手順である
- ICR の宛先には「自分以外の全員」(0x000C0000) を使う。CPU が 2 つなので、CPU 1 のことになる
- STARTUP の下位 8 ビット (ベクタ) V を受けた AP は、物理アドレス V × 0x1000 から実行を始める。
  V = 3 で 0x3000、つまり boot.s が `start.s` を読み込んだ場所である ([boot.md](boot.md))
- 手順は INIT の後に 10 ms、STARTUP の後に 200 μs 待つことを求めている。`smp_start_ap()` は
  空ループで待つ。回数は実測で決めた値ではなく、十分に長いと見込んだ値である (QEMU は待たなくても動く)

### 3.2 start.s での分岐

CPU 1 も CPU 0 と同じ `start.s` を先頭から実行する。違いは、32 ビットモードに入った後の 1 か所だけである。

```
 start32:
   cmpl $0, cpu_num     CPU 0 のとき 0、CPU 1 のときは CPU 0 が 1 にしてある
   jne  ap_entry
   (CPU 0)  .bss をクリア → ESP = 0x7A0000 → main()
 ap_entry:
   (CPU 1)  ESP = 0x770000 → ap_main()      .bss はクリアしない (CPU 0 が使用中)
```

`cpu_num` を .bss ではなく読み込むイメージの中に置く理由は [boot.md](boot.md) を参照。

### 3.3 ap_main

```
 ap_main()
   idt_load()           CPU 0 が作った IDT を、この CPU の IDTR にも読み込む
   tss_init(1)          CPU 1 用の TSS
   lapic_init()         Local APIC を有効にする
   apic_timer_init()    APIC タイマーを動かす (§4)
   kernel_lock()        (CPU 0 が最初のタスクに入るまで待つ)
   Task 2 と アイドル Task 6 を生成
   run_first_task(1)
```

タスクは、それを生成したタスク (または `main()` / `ap_main()`) と同じ CPU で動く
([kernel.md §4.3](kernel.md#43-cpu-アフィニティとアイドルタスク))。
そこで、CPU 1 で動かしたい Task 2 は CPU 1 の `ap_main()` が生成する。Task 2 が生成する Task 4 も CPU 1 で動く。

---

## 4. APIC タイマー

### 4.1 なぜ必要か

タスクの切り替えは、カーネルの出口 `intr_return` で `switch_request[cpu]` を見たときにだけ起きる
([interrupt.md §11](interrupt.md#11-コンテキストスイッチ))。
CPU 1 には PIC の割り込みが来ないので、CPU 1 のタスクがシステムコールを呼ばない限り、CPU 1 はカーネルに入らない。
たとえば CPU 1 でアイドルタスクが空回りしているとき、CPU 0 が Task 4 を起こしても (キー入力)、
CPU 1 はそれに気づけない。

APIC タイマーは、各 CPU に約 8.4 ms ごとに割り込みを入れ、強制的にカーネルの出口を通らせる。
ハンドラ `c_intr_apic_timer()` は EOI を書くだけで、仕事は出口の `switch_task()` がする。

```
 CPU 0: IRQ 1 → key_intr → ipsnd_dtq → release_wait(4)   switch_request[1] = 1
 CPU 1: (アイドルタスク実行中) … APIC タイマー → intr_return → switch_task
        switch_request[1] == 1 → schedule(1) → Task 4
```

### 4.2 周期

APIC タイマーは、初期値から (バスクロック ÷ 分周) の速さで数を減らし、0 になると割り込みを入れて初期値に戻る (周期モード)。

```
 QEMU のバスクロック 1 GHz ÷ 16 (Divide Config = 0x03) = 62.5 MHz (1 カウント 16 ns)
 初期値 0x80000 (524,288) × 16 ns ≈ 8.4 ms   → 約 120 回 / 秒
```

初期値と分周は v0.0.1 と同じ値である。実測では、PIT が 597 回 (約 9.95 秒) 進む間に
APIC タイマーは各 CPU で 1,168 回進んだ (約 117 回 / 秒)。
実機ではバスクロックが違うので、周期も変わる。

ベクタは両方の CPU で同じ 0x9A を使う。
PIT と違って時間待ちを数えないので、周期が多少ずれても動作は変わらない。

---

## 5. カーネルロック

### 5.1 1 つのロックで全部を守る

2 つの CPU が同時に `tsk[]` やセマフォを書き換えると、データが壊れる。
このカーネルは、カーネルのデータ全体を 1 つのロック `kernel_lk` で守る
(Big Kernel Lock と呼ばれる方式)。
CPU はカーネルに入るとすぐにロックを取り、カーネルを出る直前に放す。
カーネルのコードを実行している CPU は、いつも多くても 1 つになる。

```
 intr_irq0 / intr_irq1 / intr_apic_timer / intr_syscall
   SAVE_ALL
   call kernel_lock       ← 取る (もう一方の CPU が持っていれば空回りで待つ)
   call c_intr_...        C のハンドラ
 intr_return:
   call switch_task       スケジューラ
   movl %eax, %esp        再開するタスクのスタックへ
 intr_resume:
   call kernel_unlock     ← 放す
   RESTORE_ALL
   iret
```

- カーネルの中では割り込みが禁止されている ([interrupt.md §11.3](interrupt.md#113-割り込みは入れ子にならない))。
  ロックを持っている CPU が割り込まれることはないので、ロックはすぐに放される
- 例外の入口 (#GP など) はロックを取らない。表示して停止するだけだからである
- `main()` / `ap_main()` もタスクを生成する前にロックを取る。`run_first_task()` から `start_task` を経て
  `intr_resume` に入り、そこで放す

### 5.2 放すのが RESTORE_ALL の直前である理由

ロックを放すと、もう一方の CPU が、いま離れたタスク A のフレームを書き換えられるようになる
(`release_wait()` がフレームの EAX に戻り値を書く。[kernel.md §6.3](kernel.md#63-戻り値の書き換え))。
そのため、ESP が A のフレームを指しているうちに放してはいけない。
`movl %eax, %esp` で次に動かすタスク B のスタックに移った後なら、A のフレームに触れる者はいない。

### 5.3 xchgl によるスピンロック

```c
static int
xchg(volatile int *lock, int value)
{
	__asm__ volatile ("xchgl %0, %1" : "+r"(value), "+m"(*lock) : : "memory");
	return value;
}

void kernel_lock(void)   { while (xchg(&kernel_lk, 1) != 0) ; }
void kernel_unlock(void) { xchg(&kernel_lk, 0); }
```

`xchgl` は、レジスタとメモリの値を入れ替える命令である。メモリを相手にするとき、CPU はバスをロックして
読み出しと書き込みを 1 つの操作として行う。2 つの CPU が同時に `xchg(&kernel_lk, 1)` を実行しても、
古い値 0 を受け取る (ロックを取れる) のはどちらか一方だけである。

### 5.4 画面出力にもロックは 1 つで足りる

`printk` や `print_at` の VGA への書き込みも、すべてカーネルの中 (ロックを持った状態) で行う。
そのため、画面用に別のロックは要らない。v0.0.1 は画面用の `video_lk` を別に持っていた。

---

## 6. 確認

GDB で 2 つの CPU を見られる ([debug.md](debug.md))。

```
(gdb) info threads          Thread 1 = CPU 0、Thread 2 = CPU 1
(gdb) print run_tskid       例: {1, 2}  (CPU 0 で Task 1、CPU 1 で Task 2)
(gdb) print tsk[4].cpu      1
```

---

## 関連ドキュメント

- [boot.md](boot.md) — `start.s`、`cpu_num`、メモリマップ
- [interrupt.md](interrupt.md) — IDT、TSS、コンテキストスイッチ
- [kernel.md](kernel.md) — スケジューラ、CPU アフィニティ
- [debug.md](debug.md) — GDB で 2 つの CPU を見る
