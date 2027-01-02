# tiny-itron プロジェクト方針

## プロジェクトの価値基準

このプロジェクトの目的は「動かす」ことではなく **「理解する」** ことにある。
コードが動作するだけでは不十分で、**なぜその値なのか、どこから来たのか** を
読者が納得できることに価値がある。

コードを書く・修正するときは以下を常に意識すること:

- **数値の根拠**: アドレスや定数を使うとき、それが計算で導出された値なのか、
  決め打ちで問題ない値なのかを明確にする。「0x3000」は SIPI のベクタ 3 ×
  0x1000 から決まる値であり、「0x7A0000」(CPU 0 の起動時スタック) はカーネル末尾との十分な
  ギャップがあるから決め打ちで問題ない値である。この区別が重要
- **コメントで「なぜ」を書く**: what (何をしているか) だけでなく
  why (なぜその方法なのか、なぜその値なのか) を書く。
  ソースコードのコメントはすべて英語で統一する
- **アセンブリファイルには特に詳細なコメントを**:
  手書きアセンブリ (intr.s, start.s, boot.s) は、各命令が何をしているか、
  レジスタに何が入っているか、スタックの状態がどうなっているかを
  行単位またはブロック単位でコメントする
- **ドキュメントの整合性**: コードを変更したらドキュメントも更新する。
  特に 03-boot.md (ビルド、メモリマップ) と 05-interrupt.md (フレーム、コンテキストスイッチ) は実装と密結合しており、
  stale な記述は誤解の元になる
- **過剰な抽象化より明快さ**: 汎用化やリファクタリングよりも、
  「この値はここから来ている」と追跡できる素朴さを優先する

## ドキュメント記述方針

- **対象読者**: OS・組み込みに興味のある学生・エンジニア。x86 や ITRON の前提知識なし
- **言語**:
  - ソースコード中のコメント: **英語のみ**
  - ドキュメント: **日本語が原本**、その後英語に翻訳。必ずこの順番
  - ディレクトリ構成: `docs/jp/` (日本語原本)、`docs/en/` (英語翻訳)
- **読む順番の原則**:
  - ファイル名の番号が読む順番である (`00-guide.md` が目次)。仕組みの章 (03-boot など) と、
    そのコードを読む章 (04-code-boot など) を交互に並べる。付録は `a-glossary.md` 〜 `d-index.md`
  - 各章は、それより前の章で説明したことだけを使う。先の章の内容を使うときは 1〜2 文で補い、その章へリンクする
  - 各章の末尾に「← 前 ・ 目次 ・ 次 →」のリンクを置く。章を足したり並べ替えたりしたら、前後の章のリンクと 00-guide.md も直す
  - 付録 D (`d-index.md`) は `python3 tools/xref.py` で生成する。コードやコードの引用を変えたら実行する
  - 翻訳時は内容の同期を保つ。日本語を変更したら英語も更新する
- **正確さの原則**:
  - コードを引用するなら、実際のソースと一致させる (関数名・構造体フィールド等)
  - サイズ・個数の記述はコード変更で大きく変わった場合に更新する
  - コマンド例は実際に実行可能であること
- **具体性の原則**:
  - 入出力ファイルを明示する (「バイナリに変換する」ではなく「`_kernel` (ELF) → `kernel` (フラットバイナリ)」)
  - 仕組みの説明では具体的な名前を使う (「スタックに保存」ではなく「SAVE_ALL マクロで per-task カーネルスタックに push」)
  - 主語を省略しない (「保存される」ではなく「CPU が SS/ESP を push する」)
- **図の活用**:
  - 混乱しやすい内容 (スタックレイアウト、メモリマップ、状態遷移等) は図で示す
  - ブロック図は SVG にする。`tools/figures.py` に図ごとの関数を書き、`python3 tools/figures.py` で
    `docs/images/jp/` と `docs/images/en/` の両方を生成する (ラベルは `T("日本語", "English")`)。
    画面出力・GDB の出力・コードの抜粋はテキストのまま
  - 「言葉で説明するより図のほうが早い」と感じたら図にする
- **構成の原則**:
  - 1 ドキュメント 1 テーマ
  - 冒頭 1〜2 行で目的を述べる
  - 関連ドキュメントへのリンクを末尾に記載
- **参照可能性の原則**:
  - 各セクションはなるべく外部ドキュメントからリンクされることを前提に書く
  - リンク先のセクションだけ読んでも意味がわかる自己完結性を持たせる
  - 他ドキュメントと内容が重複する場合、権威ソース側を自己完結に保ち、
    参照する側は概要 + リンクに留める
  - 「前後を読まないとわからない」セクションは参照先として不適格
- **コードとの同期**:
  - アーキテクチャ変更時は必ず関連ドキュメントを更新する
  - 特に 03-boot.md, 05-interrupt.md, 08-kernel.md はコードと密結合
  - デモの画面や数値を変えたら 02-demo.md、GDB で見る変数を変えたら 14-debug.md も更新する
  - 定数やアドレスを変えたら付録 C (c-constants.md)、サービスコールを足したら付録 B (b-syscalls.md) も更新する

## プロジェクト概要

Micro ITRON v4.0.0 仕様の教育用 RTOS カーネル (i386)。
SMP (2 CPU, Local APIC) 対応。QEMU `-smp 2` で動作する。

v0.1.0 は v0.0.1 (タグ) を書き直し、「2 CPU のマルチタスク」の教材として価値の薄いもの (メッセージバッファ、act_tsk、
pol_sem、タイムアウト、画面の飾りなど) を削り、デモをバケツリレーに作り直した版である (約 1,500 行)。画面は v0.0.1 と同じではない。
途中段階 (v0.0.1 と同じ画面の書き直し) は公開していないので、README やドキュメントでは触れない。
短くするときは技巧を使わず、機能やほとんど起きないエラー処理を「削る」ことで短くする。
異様に技巧的なコードや、厳密すぎる (実用向けすぎる) コードは要らない。
行数は `tools/loc.py` で数える (`tools/loc.py v0.0.1` のように旧版も数えられる)。

## ビルドと実行

```bash
# ビルド
make              # トップレベル Makefile が kernel → lib → i386 の順にビルド
make clean        # 全体クリーン

# QEMU で実行 (2 CPU)
./run.sh          # curses モード (デフォルト、ターミナル上に VGA テキスト表示)
./run.sh -g       # GTK ウィンドウモード (Ctrl+Alt+G でグラブ解除)
./run.sh -n       # nographic (シリアルのみ、VGA 出力は見えない)
./run.sh -d       # デバッグ (割り込みログ → qemu.log)
./run.sh -G       # GDB モード (ポート 1234 で待機)
```

- ビルド結果: `i386/_kernel` (ELF、シンボル付き) → `objcopy` → `i386/kernel` (フラットバイナリ)、
  `i386/boot/boot` + `i386/kernel` → `i386/i386` (フロッピーに書くイメージ)
- `i386/kernel` は 64 KB (boot.s の `SECTORS` = 128) を超えるとビルドが失敗する
- 各 Makefile は、ヘッダが変わるとすべての .o を作り直す (古い構造体レイアウトの .o が残る事故を防ぐ)

### QEMU GTK モードの注意
GTK ウィンドウをクリックすると QEMU が入力をグラブ (キャプチャ) する。
全てのキーボード・マウス入力が VM に送られるため、デスクトップが操作不能に見える。
**Ctrl+Alt+G** でグラブを解除できる。

## アーキテクチャ上の注意点

### CPU レベル
- GCC はデフォルトで cmovs 等の Pentium Pro 以降の命令を生成する
- QEMU の `-cpu 486` では動かない。`-cpu pentium3` 以上を使う

### 特権レベルとセレクタ (GDT は start.s に直書き)
- Ring 0 (カーネル): CS=0x08, DS=SS=0x10
- Ring 3 (ユーザー): CS=0x1B, DS=SS=0x23
- TSS: CPU 0 = 0x28、CPU 1 = 0x30 (記述子は tss_init() が実行時に書く)
- ユーザータスクから cli/sti などの特権命令を実行すると #GP 例外が発生する
- ページング: ユーザーページ (`__user_start`〜`__user_end`、kernel.ld) 以外に Ring 3 から触ると #PF。
  ユーザー側のコードは kernel/user.c と lib/lib.c で、kernel.ld がファイル名で選んでユーザーページに置く

### 割り込みとタスクスイッチ
- IDT のゲートはすべて割り込みゲート。カーネル内は常に IF=0 で、割り込みは入れ子にならない
- 割り込みは常に Ring 3 で受けるので、pt_regs フレームは常に SS/ESP を含む 14 ワード
- タスクの切り替えは共通の出口 `intr_return` (intr.s) だけで起きる:
  `switch_task(frame)` (proc.c) が再開するフレームを返し、それを ESP に入れて RESTORE_ALL + iret
- `switch_task` がスケジューラを呼ぶのは `switch_request[cpu]` が立っているときだけ
  (make_ready / make_wait が両 CPU 分を立てる)。タイムスライスはない
- 最初のタスクへは `run_first_task()` → `start_task` (intr.s) → `intr_resume` (RESTORE_ALL + iret)
- main() / ap_main() で sti を呼んではいけない。最初のタスクに入る iret が EFLAGS の IF=1 をロードする
- 待ちに入るサービスもすぐ E_OK を返し、c_intr_syscall がそれを自分の保存フレームの EAX に書く。
  待ちはどれも正常に終わる (タイムアウトなし) ので、起こす側は make_ready() を呼ぶだけで戻り値を書き換えない

### SMP
- IRQ: PIC (i8259) を維持。外部 IRQ は CPU 0 のみに配送。I/O APIC は使わない
- Local APIC: CPU 識別 (`cpu_id()`、smp.c)、APIC タイマー、EOI、AP 起動 (ICR)
- PIT (IRQ0、CPU 0 のみ) が唯一の `sched_tick()` 呼び出し元
- APIC タイマー (両 CPU、ベクタ 0x9A、約 8.4 ms): EOI だけ。出口の switch_task で他 CPU の要求に気づくため
- カーネルロック `kernel_lk` (smp.c、xchgl のスピンロック) が全カーネルデータを保護する唯一のロック。
  入口 (intr_irq0 / intr_irq1 / intr_apic_timer / intr_syscall) で SAVE_ALL 直後に取り、
  `intr_resume` で RESTORE_ALL 直前に放す (ESP が次のタスクに移った後)。
  画面出力もカーネル内なので、画面用のロックは不要
- main() / ap_main() はタスク生成の前に kernel_lock() を取り、run_first_task() 経由で intr_resume が放す

### AP (CPU 1) 起動シーケンス
1. BSP の main() がページング、IDT、TSS、PIC、PIT、Local APIC を初期化し、Task 1 / 5 を生成
2. `smp_start_ap()`: cpu_num = 1、INIT → STARTUP (ベクタ 3 → 0x3000) × 2 を「自分以外の全員」に送る
3. AP は start.s を先頭から実行し、cpu_num != 0 で ap_entry へ (ESP = 0x770000、.bss はクリアしない)
4. ap_main(): paging_enable (CD/NW もクリア)、idt_load、tss_init(1)、lapic_init、apic_timer_init、
   kernel_lock、Task 2 / 6 を生成、run_first_task(1)

### PIC (i8259) 初期化
- ICW1-4 の後に OCW1 で全 IRQ をマスクすること
- QEMU では PIC 初期化後に全 IRQ がアンマスクされる (実機と異なる可能性)

## カーネル構成

### 主要定数
- TMAX_TPRI = 16 (優先度 1〜16、数値が小さいほど高優先度。include/itron.h)
- MAX_TSKID = 16、MAX_SEMID = MAX_DTQID = 4 (kernel/kernel.h)
- タイマーティック: PIT HZ=60 (約 16.7 ms)。時間の単位はミリ秒ではなくティック

### スケジューラ (kernel/sched.c)
- 連結リストは使わない。レディキュー・待ち行列は tsk[] の状態 (tskstat / tskwait / wobjid) で表し、
  同じ優先度・同じ待ち行列の中の順番は `order` (通し番号) で決める
- 時間で終わる待ちは dly_tsk だけ。tsk[].lefttmo を sched_tick() が毎ティック 1 減らす (タイムアウトキューはない)
- 状態は TTS_NON / RDY / RUN / WAI だけ (cre_tsk は常に起動するので休止状態はない)
- タスクは生成した CPU で動く (`tsk[].cpu = cpu_id()`)。CPU ごとにアイドルタスク (5, 6) がある

### サービスコール (すべて動作確認済み)
- タスク: cre_tsk, slp_tsk, wup_tsk, dly_tsk
- セマフォ: cre_sem, sig_sem, wai_sem
- データキュー: cre_dtq, psnd_dtq (タスクから), ipsnd_dtq (ISR から), rcv_dtq。psnd_dtq も ipsnd_dtq も sys_ipsnd_dtq で処理する
- slp_tsk / wup_tsk はデモでは使わない (ITRON の基本サービスとして残している)
- 拡張: print_at, print_dec_at, set_key_dtq (ハードウェアカーソルは video_init で消す)
- printk は %x だけ。例外メッセージにだけ使う
- ID・引数のエラー検出はしない。TSK_SELF なし。未実装の一覧は docs/jp/08-kernel.md §8

## ユーザータスク設計方針

### 目的
教育用デモ。2 CPU で複数タスクがマルチタスクで動作する様子を画面で確認でき、
GDB でタスク状態を調査できることを目標とする。デモは打った文字を 4 タスクが順に手渡すバケツリレー。

### 設計原則
- 簡素であること
- 画面出力は落ち着いた表示
- GDB で観察しやすいグローバル変数を用意する
- 経路: キー (IRQ 1、CPU 0) → dtq 1 → Task 4 (CPU 1) → dtq 2 → Task 2 (CPU 1) → dtq 3 → Task 3 (CPU 0) → dtq 4 → Task 1 (CPU 0)。
  文字は CPU を 2 回またぐ
- Task 2 / 3 / 1 は同じ relay(): rcv_dtq → dly_tsk(STEP_PAUSE = 12、0.2 秒) → 表示 → psnd_dtq
- セマフォ 1 = バケツ (計数セマフォ、NUM_BUCKETS = 3 = 文字を持つ走者の数)。Task 4 が送る前に wai_sem、
  Task 1 が表示後に sig_sem。流れる文字は 3 個以下なので dtq 2〜4 (容量 3) は満杯にならない。
  速く打つと Task 4 が "sem 1: wait" で眠り、CPU 0 の Task 1 の sig_sem で起きる
- 画面は CPU 0 のタスクを水色、CPU 1 のタスクを紫で表示。文字は上 (Task 4) から下 (Task 1) へ流れる
- 速さは空ループではなく時間待ちで決める

### タスク構成
| タスク ID | 関数 | CPU | 優先度 | 生成元 | 役割 |
|-----------|------|-----|--------|--------|------|
| 1 | first_task | 0 | 15 | main() | セマフォ 1・dtq 2〜4・Task 3 生成、画面描画。リレーの最後 (バケツを返す) |
| 2 | second_task | 1 | 15 | ap_main() | dtq 1・Task 4 生成。リレーの 2 番目 |
| 3 | usr_main | 0 | 15 | Task 1 | リレーの 3 番目 |
| 4 | kbd_task | 1 | 1 (最高) | Task 2 | キー入力を表示し、バケツを取ってリレーに送り出す |
| 5, 6 | idle_task | 0, 1 | 16 | main() / ap_main() | アイドル |

### キーボードの仕組み
- IRQ1 (ベクタ 0x81) → c_intr_irq1 → key_intr (小文字だけの ASCII 変換 + sys_ipsnd_dtq で DTQ 1 に送信)
- IRQ1 は CPU 0 に配送。ipsnd_dtq → make_ready → switch_request を両 CPU に立てるので、
  CPU 1 の次の APIC タイマー割り込みで Task 4 が起床
- kbd_task が rcv_dtq(1) で待ち、文字をエコーしてリレーに送る。1 行 40 文字 (LINE_MAX)。Enter も 1 文字としてリレーされ、各行を順に消す。Backspace は無視
- key_dtq_id = 1: kbd_task が起動時に set_key_dtq(1) で設定
- Ctrl+C: キーボードコントローラに 0xFE (CPU リセット)。run.sh の -no-reboot で QEMU が終了

### GDB で確認できるグローバル変数
- `task_count[]`: タスクごとの、扱った文字の数
- `chars_sent` / `chars_shown`: Task 4 が取った / Task 1 が返したバケツの数 (差が使用中のバケツ)
- `tsk[]`: TCB、`run_tskid[]`: 各 CPU の実行中タスク、`switch_request[]`
- `timer_ticks`: PIT の割り込み回数
- `key_dtq_id`: キーボード用 DTQ ID (1)
- `cpu_num`: AP 起動フラグ (start.s、CPU 0 が 1 にする)

## GDB デバッグ

docs/jp/14-debug.md を参照。接続直後はカーネルが未ロードなので、ブレークポイントは `hbreak` を使う。

```bash
# ターミナル 1
./run.sh -G

# ターミナル 2
gdb i386/_kernel
(gdb) set architecture i386
(gdb) target remote :1234
(gdb) hbreak first_task
(gdb) continue
(gdb) info threads        # 2 CPU が見える
```
