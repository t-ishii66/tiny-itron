# 付録 D. 関数・変数の索引

ソースにあるすべての関数・グローバル変数・構造体・アセンブリのラベル・リンカシンボルについて、
定義している場所と、説明している章をまとめる。ファイルの並びは [0 §3](00-guide.md#3-ファイルの地図) と同じである。

- **説明**: その定義の行を引用して説明している章と節
- **触れている章**: 説明の章のほかに、名前を出している章

この付録は `tools/xref.py` が生成する。手で書き換えず、コードやドキュメントを変えたら `python3 tools/xref.py` を実行する。

---

## i386/boot/boot.s

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `start` | ラベル | 53 | [4 §4.2](04-code-boot.md#42-自分を-0x70000-へ移す) | [3](03-boot.md), [6](06-code-init.md), [11](11-smp.md), [12](12-code-smp.md), [13](13-code-demo.md) |
| `relocated` | ラベル | 69 | [4 §4.2](04-code-boot.md#42-自分を-0x70000-へ移す) | [3](03-boot.md) |
| `print` | ラベル | 82 | [4 §4.3](04-code-boot.md#43-バナーの表示) | [5](05-interrupt.md), [6](06-code-init.md), [8](08-kernel.md), [9](09-code-kernel.md), [12](12-code-smp.md), [13](13-code-demo.md), [14](14-debug.md) |
| `load` | ラベル | 99 | [4 §4.4](04-code-boot.md#44-カーネルの読み込み) | — |
| `next_sector` | ラベル | 104 | [4 §4.4](04-code-boot.md#44-カーネルの読み込み) | — |
| `banner` | ラベル | 145 | [4 §4.5](04-code-boot.md#45-starts-へのジャンプとシグネチャ) | — |

---

## i386/start.s

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `start` | ラベル | 39 | [4 §4.2](04-code-boot.md#42-自分を-0x70000-へ移す) | [3](03-boot.md), [6](06-code-init.md), [11](11-smp.md), [12](12-code-smp.md), [13](13-code-demo.md) |
| `start32` | ラベル | 70 | [4 §5.3](04-code-boot.md#53-start32-データセグメント) | [3](03-boot.md) |
| `ap_entry` | ラベル | 105 | [4 §5.6](04-code-boot.md#56-cpu-1haltcpu_num) | [6](06-code-init.md), [12](12-code-smp.md) |
| `halt` | ラベル | 109 | [4 §5.6](04-code-boot.md#56-cpu-1haltcpu_num) | — |
| `cpu_num` | 変数 | 117 | [4 §5.6](04-code-boot.md#56-cpu-1haltcpu_num) | [3](03-boot.md), [6](06-code-init.md), [11](11-smp.md), [12](12-code-smp.md) |
| `gdt` | ラベル | 136 | [4 §5.7](04-code-boot.md#57-gdt-と-gdt_desc) | [6](06-code-init.md) |
| `gdt_end` | ラベル | 162 | [4 §5.7](04-code-boot.md#57-gdt-と-gdt_desc) | — |
| `gdt_desc` | ラベル | 164 | [4 §5.7](04-code-boot.md#57-gdt-と-gdt_desc) | — |

---

## i386/kernel.ld

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `__user_start` | リンカシンボル | 40 | [4 §2.2](04-code-boot.md#22-ユーザーページ) | [3](03-boot.md), [6](06-code-init.md), [7](07-code-entry.md), [10](10-code-ipc.md), [13](13-code-demo.md) |
| `__bss_start` | リンカシンボル | 47 | [4 §2.2](04-code-boot.md#22-ユーザーページ) | [3](03-boot.md) |
| `__user_end` | リンカシンボル | 53 | [4 §2.2](04-code-boot.md#22-ユーザーページ) | [3](03-boot.md), [6](06-code-init.md), [7](07-code-entry.md), [10](10-code-ipc.md), [13](13-code-demo.md) |
| `__bss_end` | リンカシンボル | 57 | [4 §2.3](04-code-boot.md#23-bss-と捨てるセクション) | [3](03-boot.md) |

---

## i386/main.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `create_task` | 関数 | 33 | [6 §9.2](06-code-init.md#92-create_task) | [9](09-code-kernel.md), [13](13-code-demo.md) |
| `main` | 関数 | 48 | [6 §1.1](06-code-init.md#11-main-の全体) | [1](01-overview.md), [2](02-demo.md), [3](03-boot.md), [4](04-code-boot.md), [5](05-interrupt.md), [7](07-code-entry.md), [8](08-kernel.md), [9](09-code-kernel.md), [11](11-smp.md), [12](12-code-smp.md), [13](13-code-demo.md), [14](14-debug.md) |
| `ap_main` | 関数 | 81 | [6 §10](06-code-init.md#10-ap_main) | [2](02-demo.md), [3](03-boot.md), [4](04-code-boot.md), [7](07-code-entry.md), [8](08-kernel.md), [9](09-code-kernel.md), [11](11-smp.md), [12](12-code-smp.md), [13](13-code-demo.md), [14](14-debug.md) |

---

## i386/interrupt.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `syscall_dispatch` | 関数 | 17 | [7 §3.1](07-code-entry.md#31-宣言) | [5](05-interrupt.md), [6](06-code-init.md), [9](09-code-kernel.md), [10](10-code-ipc.md), [14](14-debug.md) |
| `gate` | 型 | 33 | [6 §5.1](06-code-init.md#51-ゲートと表) | — |
| `idt` | 変数 | 52 | [6 §5.1](06-code-init.md#51-ゲートと表) | [4](04-code-boot.md) |
| `set_gate` | 関数 | 55 | [6 §5.2](06-code-init.md#52-set_gate) | — |
| `idt_init` | 関数 | 68 | [6 §5.3](06-code-init.md#53-idt_init) | [5](05-interrupt.md), [7](07-code-entry.md), [12](12-code-smp.md) |
| `idt_load` | 関数 | 84 | [6 §5.4](06-code-init.md#54-idt_load) | — |
| `tss` | 型 | 113 | [6 §6.1](06-code-init.md#61-struct-tss-と-tss) | [4](04-code-boot.md), [5](05-interrupt.md), [7](07-code-entry.md), [11](11-smp.md), [12](12-code-smp.md) |
| `tss` | 変数 | 122 | [6 §6.1](06-code-init.md#61-struct-tss-と-tss) | [4](04-code-boot.md), [5](05-interrupt.md), [7](07-code-entry.md), [11](11-smp.md), [12](12-code-smp.md) |
| `tss_init` | 関数 | 136 | [6 §6.2](06-code-init.md#62-tss_init) | [4](04-code-boot.md), [5](05-interrupt.md) |
| `tss_set_esp0` | 関数 | 165 | [6 §6.3](06-code-init.md#63-tss_set_esp0) | [5](05-interrupt.md) |
| `pic_init` | 関数 | 189 | [6 §7.1](06-code-init.md#71-pic_init) | [5](05-interrupt.md) |
| `irq_unmask` | 関数 | 210 | [6 §7.2](06-code-init.md#72-irq_unmask) | [5](05-interrupt.md), [7](07-code-entry.md) |
| `timer_ticks` | 変数 | 225 | [6 §7.3](06-code-init.md#73-pit_init-と-timer_ticks), [7 §3.2](07-code-entry.md#32-c_intr_irq0-と-timer_ticks) | [2](02-demo.md), [5](05-interrupt.md), [14](14-debug.md) |
| `pit_init` | 関数 | 228 | [6 §7.3](06-code-init.md#73-pit_init-と-timer_ticks) | [5](05-interrupt.md), [7](07-code-entry.md) |
| `c_intr_irq0` | 関数 | 241 | [7 §3.2](07-code-entry.md#32-c_intr_irq0-と-timer_ticks) | [2](02-demo.md), [5](05-interrupt.md), [6](06-code-init.md), [8](08-kernel.md), [9](09-code-kernel.md), [13](13-code-demo.md) |
| `c_intr_irq1` | 関数 | 257 | [7 §3.3](07-code-entry.md#33-c_intr_irq1) | [5](05-interrupt.md), [6](06-code-init.md), [12](12-code-smp.md) |
| `c_intr_syscall` | 関数 | 270 | [7 §3.4](07-code-entry.md#34-c_intr_syscall) | [5](05-interrupt.md), [6](06-code-init.md), [8](08-kernel.md), [9](09-code-kernel.md), [10](10-code-ipc.md) |
| `halt_forever` | 関数 | 279 | [7 §3.5](07-code-entry.md#35-halt_forever) | — |
| `c_intr_fault` | 関数 | 289 | [7 §3.6](07-code-entry.md#36-c_intr_fault) | [6](06-code-init.md), [14](14-debug.md) |
| `c_intr_unexpected` | 関数 | 306 | [7 §3.7](07-code-entry.md#37-c_intr_unexpected) | [6](06-code-init.md) |

---

## i386/interrupt.h

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `pt_regs` | 型 | 9 | [7 §1.1](07-code-entry.md#11-struct-pt_regs) | [5](05-interrupt.md), [9](09-code-kernel.md), [10](10-code-ipc.md), [14](14-debug.md) |

---

## i386/page.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `page_dir` | 変数 | 44 | [6 §4.1](06-code-init.md#41-定数と表) | — |
| `low_table` | 変数 | 45 | [6 §4.1](06-code-init.md#41-定数と表) | [3](03-boot.md) |
| `lapic_table` | 変数 | 47 | [6 §4.1](06-code-init.md#41-定数と表) | [3](03-boot.md) |
| `paging_init` | 関数 | 54 | [6 §4.2](06-code-init.md#42-paging_init) | [4](04-code-boot.md), [13](13-code-demo.md) |
| `paging_enable` | 関数 | 98 | [6 §4.3](06-code-init.md#43-paging_enable) | [3](03-boot.md) |

---

## i386/video.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `cur_row` | 変数 | 25 | [6 §3.1](06-code-init.md#31-定数とカーソル位置) | — |
| `cur_col` | 変数 | 26 | [6 §3.1](06-code-init.md#31-定数とカーソル位置) | — |
| `video_init` | 関数 | 38 | [6 §3.2](06-code-init.md#32-video_init) | [2](02-demo.md), [3](03-boot.md), [10](10-code-ipc.md), [13](13-code-demo.md) |
| `scroll_up` | 関数 | 52 | [6 §3.3](06-code-init.md#33-video_putc-と-scroll_up) | — |
| `video_putc` | 関数 | 66 | [6 §3.3](06-code-init.md#33-video_putc-と-scroll_up) | — |
| `put_hex` | 関数 | 90 | [6 §3.4](06-code-init.md#34-printk-と-put_hex) | — |
| `printk` | 関数 | 111 | [6 §3.4](06-code-init.md#34-printk-と-put_hex) | [4](04-code-boot.md), [5](05-interrupt.md), [7](07-code-entry.md), [11](11-smp.md) |
| `video_write_at` | 関数 | 130 | [6 §3.5](06-code-init.md#35-位置を指定して書く関数) | [2](02-demo.md), [10](10-code-ipc.md) |
| `video_write_dec_at` | 関数 | 139 | [6 §3.5](06-code-init.md#35-位置を指定して書く関数) | [2](02-demo.md), [7](07-code-entry.md), [10](10-code-ipc.md) |

---

## i386/intr.s

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `SAVE_ALL` | マクロ | 60 | [7 §2.3](07-code-entry.md#23-save_all) | [5](05-interrupt.md) |
| `RESTORE_ALL` | マクロ | 77 | [7 §2.4](07-code-entry.md#24-restore_all) | [5](05-interrupt.md), [6](06-code-init.md), [10](10-code-ipc.md) |
| `intr_irq0` | ラベル | 91 | [7 §2.5](07-code-entry.md#25-intr_irq0--intr_irq1--intr_apic_timer) | [6](06-code-init.md), [12](12-code-smp.md) |
| `intr_irq1` | ラベル | 99 | — | [5](05-interrupt.md), [6](06-code-init.md), [7](07-code-entry.md), [10](10-code-ipc.md), [12](12-code-smp.md), [14](14-debug.md) |
| `intr_apic_timer` | ラベル | 107 | — | [5](05-interrupt.md), [6](06-code-init.md), [7](07-code-entry.md), [12](12-code-smp.md) |
| `intr_syscall` | ラベル | 119 | [7 §2.6](07-code-entry.md#26-intr_syscall) | [5](05-interrupt.md), [6](06-code-init.md), [10](10-code-ipc.md), [12](12-code-smp.md) |
| `intr_return` | ラベル | 143 | [7 §2.7](07-code-entry.md#27-intr_return-タスクの切り替え) | [5](05-interrupt.md), [8](08-kernel.md), [10](10-code-ipc.md), [11](11-smp.md), [12](12-code-smp.md) |
| `intr_resume` | ラベル | 156 | [7 §2.8](07-code-entry.md#28-intr_resume) | [5](05-interrupt.md), [6](06-code-init.md), [10](10-code-ipc.md), [11](11-smp.md), [12](12-code-smp.md), [13](13-code-demo.md) |
| `start_task` | ラベル | 170 | [7 §2.9](07-code-entry.md#29-start_task) | [5](05-interrupt.md), [6](06-code-init.md), [11](11-smp.md), [12](12-code-smp.md) |
| `intr_gp` | ラベル | 182 | [7 §2.10](07-code-entry.md#210-intr_gp--intr_pf) | [5](05-interrupt.md), [6](06-code-init.md), [12](12-code-smp.md) |
| `intr_pf` | ラベル | 188 | [7 §2.10](07-code-entry.md#210-intr_gp--intr_pf) | [5](05-interrupt.md), [6](06-code-init.md), [12](12-code-smp.md) |
| `intr_unexpected` | ラベル | 197 | [7 §2.11](07-code-entry.md#211-intr_unexpected) | [5](05-interrupt.md), [6](06-code-init.md), [12](12-code-smp.md) |

---

## i386/proc.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `kernel_stack` | 変数 | 22 | [7 §4.1](07-code-entry.md#41-2-本のスタック) | [3](03-boot.md), [4](04-code-boot.md) |
| `user_stack` | 変数 | 27 | [7 §4.1](07-code-entry.md#41-2-本のスタック) | [3](03-boot.md), [4](04-code-boot.md), [6](06-code-init.md), [9](09-code-kernel.md), [13](13-code-demo.md) |
| `kernel_stack_top` | 関数 | 31 | [7 §4.1](07-code-entry.md#41-2-本のスタック) | — |
| `proc_setup` | 関数 | 57 | [7 §4.2](07-code-entry.md#42-proc_setup-最初のフレーム) | [5](05-interrupt.md), [6](06-code-init.md), [9](09-code-kernel.md), [13](13-code-demo.md) |
| `switch_task` | 関数 | 95 | [7 §4.3](07-code-entry.md#43-switch_task) | [1](01-overview.md), [5](05-interrupt.md), [6](06-code-init.md), [8](08-kernel.md), [9](09-code-kernel.md), [10](10-code-ipc.md), [11](11-smp.md), [12](12-code-smp.md), [13](13-code-demo.md), [14](14-debug.md) |
| `run_first_task` | 関数 | 117 | [7 §4.4](07-code-entry.md#44-run_first_task-と-proch) | [6](06-code-init.md), [9](09-code-kernel.md), [11](11-smp.md), [12](12-code-smp.md), [13](13-code-demo.md) |

---

## i386/smp.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `lapic_reg` | 関数 | 58 | [12 §2.2](12-code-smp.md#22-lapic_reg) | — |
| `cpu_id` | 関数 | 65 | [12 §2.3](12-code-smp.md#23-cpu_id) | [6](06-code-init.md), [7](07-code-entry.md), [9](09-code-kernel.md), [11](11-smp.md), [13](13-code-demo.md) |
| `lapic_init` | 関数 | 72 | [12 §2.4](12-code-smp.md#24-lapic_init) | [6](06-code-init.md) |
| `apic_timer_init` | 関数 | 80 | [12 §3.1](12-code-smp.md#31-apic_timer_init) | [6](06-code-init.md) |
| `c_intr_apic_timer` | 関数 | 94 | [12 §3.2](12-code-smp.md#32-c_intr_apic_timer) | [7](07-code-entry.md), [11](11-smp.md) |
| `delay` | 関数 | 103 | [12 §5.1](12-code-smp.md#51-icr-の値と-delay) | — |
| `smp_start_ap` | 関数 | 119 | [12 §5.2](12-code-smp.md#52-smp_start_ap) | [4](04-code-boot.md), [6](06-code-init.md), [11](11-smp.md), [13](13-code-demo.md) |
| `kernel_lk` | 変数 | 139 | [12 §4.1](12-code-smp.md#41-kernel_lk-と-xchg) | [1](01-overview.md), [6](06-code-init.md), [9](09-code-kernel.md), [11](11-smp.md) |
| `xchg` | 関数 | 145 | [11 §5.3](11-smp.md#53-xchgl-によるスピンロック), [12 §4.1](12-code-smp.md#41-kernel_lk-と-xchg) | [14](14-debug.md) |
| `kernel_lock` | 関数 | 155 | [12 §4.2](12-code-smp.md#42-kernel_lock--kernel_unlock) | [6](06-code-init.md), [7](07-code-entry.md), [13](13-code-demo.md) |
| `kernel_unlock` | 関数 | 162 | [12 §4.2](12-code-smp.md#42-kernel_lock--kernel_unlock) | [7](07-code-entry.md), [11](11-smp.md) |

---

## i386/keyboard.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `key_map` | 変数 | 30 | [12 §6.2](12-code-smp.md#62-key_map) | [5](05-interrupt.md) |
| `ctrl_down` | 変数 | 41 | [12 §6.3](12-code-smp.md#63-状態の変数) | [5](05-interrupt.md) |
| `key_dtq_id` | 変数 | 45 | [12 §6.3](12-code-smp.md#63-状態の変数) | [2](02-demo.md), [5](05-interrupt.md), [9](09-code-kernel.md), [10](10-code-ipc.md), [13](13-code-demo.md), [14](14-debug.md) |
| `key_intr` | 関数 | 49 | [12 §6.4](12-code-smp.md#64-key_intr) | [1](01-overview.md), [5](05-interrupt.md), [7](07-code-entry.md), [9](09-code-kernel.md), [10](10-code-ipc.md), [11](11-smp.md), [13](13-code-demo.md), [14](14-debug.md) |

---

## include/itron.h

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `T_CTSK` | 型 | 71 | [9 §1.3](09-code-kernel.md#13-パケット) | [6](06-code-init.md), [7](07-code-entry.md), [10](10-code-ipc.md) |
| `T_CSEM` | 型 | 81 | — | [9](09-code-kernel.md) |
| `T_CDTQ` | 型 | 88 | — | [9](09-code-kernel.md) |

---

## kernel/kernel.h

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `T_TSK` | 型 | 21 | [9 §2.2](09-code-kernel.md#22-t_tsk) | [4](04-code-boot.md), [8](08-kernel.md) |

---

## kernel/sched.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `tsk` | 変数 | 24 | [9 §3.1](09-code-kernel.md#31-グローバル変数) | [1](01-overview.md), [3](03-boot.md), [4](04-code-boot.md), [5](05-interrupt.md), [6](06-code-init.md), [7](07-code-entry.md), [8](08-kernel.md), [10](10-code-ipc.md), [11](11-smp.md), [12](12-code-smp.md), [13](13-code-demo.md), [14](14-debug.md) |
| `run_tskid` | 変数 | 25 | [9 §3.1](09-code-kernel.md#31-グローバル変数) | [5](05-interrupt.md), [7](07-code-entry.md), [8](08-kernel.md), [11](11-smp.md), [12](12-code-smp.md), [14](14-debug.md) |
| `switch_request` | 変数 | 30 | [9 §3.1](09-code-kernel.md#31-グローバル変数) | [2](02-demo.md), [5](05-interrupt.md), [7](07-code-entry.md), [8](08-kernel.md), [10](10-code-ipc.md), [11](11-smp.md), [12](12-code-smp.md), [13](13-code-demo.md), [14](14-debug.md) |
| `order_counter` | 変数 | 34 | [9 §3.1](09-code-kernel.md#31-グローバル変数) | [8](08-kernel.md) |
| `request_switch` | 関数 | 39 | [9 §3.2](09-code-kernel.md#32-request_switch) | — |
| `make_ready` | 関数 | 49 | [9 §3.3](09-code-kernel.md#33-make_ready) | [2](02-demo.md), [5](05-interrupt.md), [6](06-code-init.md), [7](07-code-entry.md), [8](08-kernel.md), [10](10-code-ipc.md), [12](12-code-smp.md), [13](13-code-demo.md), [14](14-debug.md) |
| `make_wait` | 関数 | 68 | [9 §3.4](09-code-kernel.md#34-make_wait) | [5](05-interrupt.md), [7](07-code-entry.md), [8](08-kernel.md), [10](10-code-ipc.md), [13](13-code-demo.md) |
| `first_waiter` | 関数 | 83 | [9 §3.5](09-code-kernel.md#35-first_waiter) | [8](08-kernel.md) |
| `sched_tick` | 関数 | 101 | [9 §3.6](09-code-kernel.md#36-sched_tick) | [5](05-interrupt.md), [7](07-code-entry.md), [8](08-kernel.md), [11](11-smp.md), [13](13-code-demo.md) |
| `running_task` | 関数 | 116 | [9 §3.8](09-code-kernel.md#38-running_task) | [10](10-code-ipc.md), [12](12-code-smp.md) |
| `runs_before` | 関数 | 127 | [9 §3.9](09-code-kernel.md#39-runs_before) | — |
| `schedule` | 関数 | 138 | [9 §3.10](09-code-kernel.md#310-schedule) | [5](05-interrupt.md), [6](06-code-init.md), [7](07-code-entry.md), [8](08-kernel.md), [10](10-code-ipc.md), [12](12-code-smp.md), [13](13-code-demo.md), [14](14-debug.md) |

---

## kernel/sys_tsk.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `sys_cre_tsk` | 関数 | 18 | [9 §4.1](09-code-kernel.md#41-sys_cre_tsk) | [6](06-code-init.md), [7](07-code-entry.md), [12](12-code-smp.md), [13](13-code-demo.md) |
| `sys_slp_tsk` | 関数 | 36 | [9 §4.2](09-code-kernel.md#42-sys_slp_tsk) | [8](08-kernel.md), [10](10-code-ipc.md) |
| `sys_wup_tsk` | 関数 | 51 | [9 §4.3](09-code-kernel.md#43-sys_wup_tsk) | [10](10-code-ipc.md) |
| `sys_dly_tsk` | 関数 | 63 | [9 §4.4](09-code-kernel.md#44-sys_dly_tsk) | [10](10-code-ipc.md) |

---

## kernel/sys_sem.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `T_SEM` | 型 | 14 | [10 §4.1](10-code-ipc.md#41-t_sem-と-sem) | — |
| `sem` | 変数 | 18 | [10 §4.1](10-code-ipc.md#41-t_sem-と-sem) | [2](02-demo.md), [13](13-code-demo.md) |
| `sys_cre_sem` | 関数 | 22 | [10 §4.2](10-code-ipc.md#42-sys_cre_sem) | [9](09-code-kernel.md), [13](13-code-demo.md) |
| `sys_sig_sem` | 関数 | 32 | [10 §4.3](10-code-ipc.md#43-sys_sig_sem) | [9](09-code-kernel.md), [13](13-code-demo.md), [14](14-debug.md) |
| `sys_wai_sem` | 関数 | 45 | [10 §4.4](10-code-ipc.md#44-sys_wai_sem) | [9](09-code-kernel.md), [13](13-code-demo.md) |

---

## kernel/sys_dtq.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `T_DTQ` | 型 | 27 | [10 §5.1](10-code-ipc.md#51-t_dtq-と領域) | — |
| `dtq` | 変数 | 34 | [10 §5.1](10-code-ipc.md#51-t_dtq-と領域) | [2](02-demo.md), [8](08-kernel.md), [9](09-code-kernel.md), [13](13-code-demo.md) |
| `dtq_area` | 変数 | 35 | [10 §5.1](10-code-ipc.md#51-t_dtq-と領域) | [8](08-kernel.md), [9](09-code-kernel.md), [13](13-code-demo.md) |
| `sys_cre_dtq` | 関数 | 39 | [10 §5.2](10-code-ipc.md#52-sys_cre_dtq) | [9](09-code-kernel.md), [13](13-code-demo.md) |
| `sys_ipsnd_dtq` | 関数 | 53 | [10 §5.4](10-code-ipc.md#54-sys_ipsnd_dtq) | [5](05-interrupt.md), [8](08-kernel.md), [9](09-code-kernel.md), [12](12-code-smp.md), [13](13-code-demo.md) |
| `sys_rcv_dtq` | 関数 | 73 | [10 §5.5](10-code-ipc.md#55-sys_rcv_dtq) | [7](07-code-entry.md), [9](09-code-kernel.md), [13](13-code-demo.md) |

---

## kernel/syscall.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `sys_print_at` | 関数 | 15 | [10 §3](10-code-ipc.md#3-kernelsyscallc-拡張サービスの本体) | [9](09-code-kernel.md) |
| `sys_print_dec_at` | 関数 | 22 | — | [9](09-code-kernel.md), [10](10-code-ipc.md) |
| `sys_set_key_dtq` | 関数 | 31 | [10 §3](10-code-ipc.md#3-kernelsyscallc-拡張サービスの本体) | [9](09-code-kernel.md), [12](12-code-smp.md) |
| `syscall_dispatch` | 関数 | 42 | [10 §1.4](10-code-ipc.md#14-syscall_dispatch) | [5](05-interrupt.md), [6](06-code-init.md), [7](07-code-entry.md), [9](09-code-kernel.md), [14](14-debug.md) |

---

## lib/lib.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `call_kernel` | 関数 | 29 | [10 §1.1](10-code-ipc.md#11-call_kernel-レジスタに入れて-int-0x99) | [7](07-code-entry.md), [9](09-code-kernel.md), [14](14-debug.md) |
| `cre_tsk` | 関数 | 43 | — | [6](06-code-init.md), [8](08-kernel.md), [9](09-code-kernel.md), [10](10-code-ipc.md), [13](13-code-demo.md) |
| `slp_tsk` | 関数 | 49 | — | [5](05-interrupt.md), [8](08-kernel.md), [9](09-code-kernel.md), [10](10-code-ipc.md) |
| `wup_tsk` | 関数 | 55 | — | [8](08-kernel.md), [9](09-code-kernel.md), [10](10-code-ipc.md) |
| `dly_tsk` | 関数 | 61 | — | [2](02-demo.md), [5](05-interrupt.md), [7](07-code-entry.md), [8](08-kernel.md), [9](09-code-kernel.md), [10](10-code-ipc.md), [13](13-code-demo.md), [14](14-debug.md) |
| `cre_sem` | 関数 | 69 | — | [8](08-kernel.md), [9](09-code-kernel.md), [10](10-code-ipc.md) |
| `sig_sem` | 関数 | 75 | [10 §1.2](10-code-ipc.md#12-スタブ-sig_sem) | [1](01-overview.md), [2](02-demo.md), [8](08-kernel.md), [9](09-code-kernel.md), [11](11-smp.md), [13](13-code-demo.md), [14](14-debug.md) |
| `wai_sem` | 関数 | 81 | — | [1](01-overview.md), [2](02-demo.md), [8](08-kernel.md), [9](09-code-kernel.md), [10](10-code-ipc.md), [12](12-code-smp.md), [13](13-code-demo.md) |
| `cre_dtq` | 関数 | 87 | — | [8](08-kernel.md), [9](09-code-kernel.md), [10](10-code-ipc.md), [13](13-code-demo.md) |
| `psnd_dtq` | 関数 | 93 | — | [2](02-demo.md), [7](07-code-entry.md), [8](08-kernel.md), [9](09-code-kernel.md), [10](10-code-ipc.md), [13](13-code-demo.md) |
| `rcv_dtq` | 関数 | 99 | [10 §2.1](10-code-ipc.md#21-itron-のサービス) | [2](02-demo.md), [5](05-interrupt.md), [7](07-code-entry.md), [8](08-kernel.md), [9](09-code-kernel.md), [12](12-code-smp.md), [13](13-code-demo.md), [14](14-debug.md) |
| `print_at` | 関数 | 107 | [10 §2.2](10-code-ipc.md#22-拡張サービスと-exdh) | [1](01-overview.md), [2](02-demo.md), [4](04-code-boot.md), [6](06-code-init.md), [9](09-code-kernel.md), [11](11-smp.md), [13](13-code-demo.md) |
| `print_dec_at` | 関数 | 113 | — | [2](02-demo.md), [6](06-code-init.md), [9](09-code-kernel.md), [10](10-code-ipc.md) |
| `set_key_dtq` | 関数 | 119 | — | [2](02-demo.md), [5](05-interrupt.md), [9](09-code-kernel.md), [10](10-code-ipc.md), [12](12-code-smp.md), [13](13-code-demo.md) |

---

## kernel/user.c

| 名前 | 種類 | 行 | 説明 | 触れている章 |
|---|---|---:|---|---|
| `task_count` | 変数 | 33 | [13 §2.2](13-code-demo.md#22-gdb-で見るグローバル変数) | [9](09-code-kernel.md), [14](14-debug.md) |
| `chars_sent` | 変数 | 34 | [13 §2.2](13-code-demo.md#22-gdb-で見るグローバル変数) | [2](02-demo.md), [9](09-code-kernel.md), [14](14-debug.md) |
| `chars_shown` | 変数 | 35 | [13 §2.2](13-code-demo.md#22-gdb-で見るグローバル変数) | [2](02-demo.md), [14](14-debug.md) |
| `new_task` | 関数 | 80 | [13 §3.1](13-code-demo.md#31-new_task-タスクを作って動かす) | [9](09-code-kernel.md) |
| `new_dtq` | 関数 | 95 | [13 §3.2](13-code-demo.md#32-new_dtq-データキューを作る) | — |
| `draw_screen` | 関数 | 108 | [13 §3.3](13-code-demo.md#33-draw_screen-変わらない部分を描く) | [6](06-code-init.md) |
| `draw_buckets` | 関数 | 133 | [13 §3.4](13-code-demo.md#34-draw_buckets-使っているバケツを描く) | — |
| `show_char` | 関数 | 145 | [13 §3.5](13-code-demo.md#35-show_char-1-文字を行に足す) | — |
| `relay` | 関数 | 164 | [13 §4](13-code-demo.md#4-relay-リレーの走者) | [2](02-demo.md), [10](10-code-ipc.md) |
| `first_task` | 関数 | 189 | [13 §5.1](13-code-demo.md#51-first_task-task-1) | [2](02-demo.md), [4](04-code-boot.md), [6](06-code-init.md), [14](14-debug.md) |
| `usr_main` | 関数 | 212 | [13 §5.2](13-code-demo.md#52-usr_main-task-3) | [2](02-demo.md), [14](14-debug.md) |
| `second_task` | 関数 | 221 | [13 §6.1](13-code-demo.md#61-second_task-task-2) | [2](02-demo.md), [6](06-code-init.md), [14](14-debug.md) |
| `kbd_task` | 関数 | 235 | [13 §6.2](13-code-demo.md#62-kbd_task-task-4) | [2](02-demo.md), [10](10-code-ipc.md), [14](14-debug.md) |
| `idle_task` | 関数 | 267 | [13 §7](13-code-demo.md#7-idle_task-task-5--task-6) | [2](02-demo.md), [6](06-code-init.md) |

---

[← 付録 C. 数値と定数](c-constants.md) ・ [目次](00-guide.md)
