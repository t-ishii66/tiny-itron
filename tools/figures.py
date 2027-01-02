#!/usr/bin/env python3
# figures.py -- generate the SVG figures used by the documents
#
#   python3 tools/figures.py
#
# writes docs/images/jp/<name>.svg (Japanese labels) and
#        docs/images/en/<name>.svg (English labels)
#
# Each figure is one function below.  Labels are written as T("日本語", "English")
# so that both languages share one layout.  Coordinates are plain pixels; no
# automatic layout is attempted, so a figure is adjusted by editing numbers.
#
# Colors carry the same meaning in every figure:
#   kernel (ring 0) blue, user (ring 3) green, hardware / what the CPU does
#   orange, CPU 0 cyan and CPU 1 magenta (as on the demo screen), data grey,
#   the thing being explained yellow.

import os
from xml.sax.saxutils import escape

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")

SANS = ("Hiragino Sans, 'Hiragino Kaku Gothic ProN', 'Noto Sans CJK JP', "
        "'Yu Gothic', Meiryo, 'Segoe UI', Helvetica, Arial, sans-serif")
MONO = "SFMono-Regular, Menlo, Consolas, 'DejaVu Sans Mono', monospace"

INK = "#263238"		# lines and text
NOTE = "#546e7a"	# secondary text
KERNEL = "#dbeafe"	# ring 0
USER = "#dcfce7"	# ring 3
HW = "#ffedd5"		# hardware, or what the CPU itself does
DATA = "#f1f5f9"	# memory, tables
HILITE = "#fef9c3"	# the thing being explained
WHITE = "#ffffff"
GREEN = "#15803d"	# text that belongs to ring 3
BLUE = "#1d4ed8"	# text that belongs to ring 0
CPU0 = "#0891b2"
CPU1 = "#be185d"
CPU0_BG = "#e0f7fa"
CPU1_BG = "#fce7f3"

LANG = "jp"


def T(jp, en):
    """Pick the label for the language being generated."""
    return jp if LANG == "jp" else en


class Fig:
    def __init__(self, w, h):
        self.w = w
        self.h = h
        self.items = []

    # --- primitives ---------------------------------------------------- #

    def rect(self, x, y, w, h, fill=DATA, stroke=INK, rx=6, dash=False, sw=1.2):
        d = ' stroke-dasharray="5 4"' if dash else ""
        self.items.append(
            f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" '
            f'rx="{rx}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"{d}/>')

    def text(self, x, y, s, size=14, anchor="start", mono=False, color=INK,
             bold=False):
        fam = MONO if mono else SANS
        wt = ' font-weight="bold"' if bold else ""
        self.items.append(
            f'<text x="{x:.1f}" y="{y:.1f}" font-family="{fam}" '
            f'font-size="{size}" text-anchor="{anchor}" fill="{color}"{wt}>'
            f'{escape(s)}</text>')

    def line(self, points, arrow=True, color=INK, dash=False, sw=1.4):
        pts = " ".join(f"{x:.1f},{y:.1f}" for x, y in points)
        d = ' stroke-dasharray="5 4"' if dash else ""
        m = ' marker-end="url(#arrow)"' if arrow else ""
        self.items.append(
            f'<polyline points="{pts}" fill="none" stroke="{color}" '
            f'stroke-width="{sw}"{d}{m}/>')

    def path(self, d, fill="none", color=INK, sw=1.4, arrow=False, dash=False):
        m = ' marker-end="url(#arrow)"' if arrow else ""
        ds = ' stroke-dasharray="5 4"' if dash else ""
        self.items.append(f'<path d="{d}" fill="{fill}" stroke="{color}" '
                          f'stroke-width="{sw}"{m}{ds}/>')

    # --- composites ----------------------------------------------------- #

    def box(self, x, y, w, h, lines, fill=DATA, mono=False, size=14, rx=6,
            color=INK, bold=False, dash=False, stroke=INK, sw=1.2):
        """A rectangle with one or more centred lines of text."""
        self.rect(x, y, w, h, fill=fill, rx=rx, dash=dash, stroke=stroke, sw=sw)
        if isinstance(lines, str):
            lines = [lines]
        step = size * 1.4
        top = y + h / 2 - step * (len(lines) - 1) / 2 + size * 0.36
        for i, s in enumerate(lines):
            m = mono[i] if isinstance(mono, (list, tuple)) else mono
            self.text(x + w / 2, top + i * step, s, size=size, anchor="middle",
                      mono=m, color=color, bold=bold and i == 0)

    def arrow(self, x1, y1, x2, y2, label=None, mono=False, size=12,
              side="above", **kw):
        """A straight arrow, optionally labelled at its middle."""
        self.line([(x1, y1), (x2, y2)], **kw)
        if label:
            mx, my = (x1 + x2) / 2, (y1 + y2) / 2
            if side == "above":
                self.text(mx, my - 7, label, size=size, anchor="middle",
                          mono=mono, color=NOTE)
            elif side == "below":
                self.text(mx, my + 17, label, size=size, anchor="middle",
                          mono=mono, color=NOTE)
            else:				# right of a vertical arrow
                self.text(mx + 10, my + 4, label, size=size, mono=mono,
                          color=NOTE)

    def brace(self, x, y1, y2, lines, size=12, color=NOTE, label_y=None):
        """A right-hand bracket ] from y1 to y2, with lines of text after it."""
        self.line([(x, y1), (x + 8, y1), (x + 8, y2), (x, y2)], arrow=False,
                  color=color, sw=1.1)
        ly = label_y if label_y is not None else \
            (y1 + y2) / 2 + 4 - (len(lines) - 1) * size * 0.7
        for i, s in enumerate(lines):
            self.text(x + 14, ly + i * size * 1.4, s, size=size, color=color)

    def hbrace(self, x1, x2, y, label, size=12, color=NOTE):
        """A bracket under a range, from x1 to x2, with a label below."""
        self.line([(x1, y), (x1, y + 8), (x2, y + 8), (x2, y)], arrow=False,
                  color=color, sw=1.1)
        self.text((x1 + x2) / 2, y + 24, label, size=size, anchor="middle",
                  color=color)

    def card(self, x, y, w, title, rows, fill=KERNEL, file=None, codew=150,
             rh=22, size=13, indent=18):
        """A titled box of code lines, each with an optional note.

        rows: (code, note) pairs.  A code starting with '>' is indented one
        step per '>'; one starting with '~' is prose (not monospace).
        Returns the y of the middle of every row and the bottom of the card.
        """
        h = 32 + rh * len(rows) + 8
        self.rect(x, y, w, h, fill=fill)
        self.text(x + 12, y + 21, title, size=size + 1, mono=True, bold=True)
        if file:
            self.text(x + w - 10, y + 21, file, size=11, mono=True,
                      anchor="end", color=NOTE)
        self.line([(x, y + 30), (x + w, y + 30)], arrow=False, color="#90a4ae",
                  sw=0.8)
        mids = []
        for i, (code, note) in enumerate(rows):
            cy = y + 32 + rh * i + rh / 2 + 4
            dx = 0
            while code.startswith(">"):
                code = code[1:]
                dx += indent
            mono = not code.startswith("~")
            code = code.lstrip("~")
            self.text(x + 14 + dx, cy + 4, code, size=size, mono=mono)
            if note:
                self.text(x + 14 + codew, cy + 4, note, size=12, color=NOTE)
            mids.append(cy)
        return mids, y + h

    def fields(self, x, y, cw, h, fields, top=None, size=12):
        """A row of bit or byte fields.

        fields: (units, name, value, fill); units is the width in cells,
        name may have '\\n', value is drawn bold under the name.
        top: (position in cells, label) pairs drawn above the row.
        Returns the x of the right end.
        """
        cx = x
        for units, name, value, fill in fields:
            w = units * cw
            self.rect(cx, y, w, h, fill=fill, rx=0)
            lines = [s for s in name.split("\n") if s] + ([value] if value else [])
            step = size * 1.35
            ty = y + h / 2 - step * (len(lines) - 1) / 2 + size * 0.36
            for i, s in enumerate(lines):
                is_value = bool(value) and i == len(lines) - 1
                self.text(cx + w / 2, ty + i * step, s,
                          size=size + 2 if is_value else size,
                          anchor="middle", mono=True, bold=is_value,
                          color=INK if is_value else NOTE)
            cx += w
        for px, s in top or []:
            self.text(x + px * cw, y - 7, s, size=11, anchor="middle",
                      mono=True, color=NOTE)
        return cx

    def stack(self, x, y, w, rh, rows, size=13):
        """Cells stacked downwards.  rows: (label, fill, units, dash).

        Returns the top y of every row and the bottom of the stack.
        """
        tops = []
        for label, fill, units, dash in rows:
            h = rh * units
            self.rect(x, y, w, h, fill=fill, rx=0, dash=dash)
            if "\t" in label:		# "name<TAB>value": name left, value right
                name, value = label.split("\t")
                self.text(x + 14, y + h / 2 + size * 0.36, name, size=size, mono=True)
                self.text(x + w - 14, y + h / 2 + size * 0.36, value, size=size,
                          anchor="end", mono=value.isascii())
                tops.append(y)
                y += h
                continue
            lines = [s for s in label.split("\n") if s]
            step = size * 1.35
            ty = y + h / 2 - step * (len(lines) - 1) / 2 + size * 0.36
            for i, s in enumerate(lines):
                self.text(x + w / 2, ty + i * step, s, size=size,
                          anchor="middle", mono=not dash,
                          color=NOTE if dash else INK)
            tops.append(y)
            y += h
        return tops, y

    def lifeline(self, x, y1, y2, title, bg, stroke, w=150, sub=None):
        """A sequence-diagram participant: header box and dashed line."""
        h = 46 if sub else 32
        self.box(x - w / 2, y1, w, h, [title] + ([sub] if sub else []),
                 fill=bg, stroke=stroke, bold=True, size=13, sw=1.6)
        self.line([(x, y1 + h), (x, y2)], arrow=False, color="#90a4ae",
                  dash=True, sw=1.2)
        return y1 + h

    def bar(self, x, y1, y2, color):
        """An activation bar on a lifeline (the task or CPU is running)."""
        self.rect(x - 6, y1, 12, y2 - y1, fill=color, stroke=color, rx=2)

    def lane(self, x, y, w, h, label, ring3):
        """A pale background band for ring 3 or ring 0."""
        if ring3:
            self.rect(x, y, w, h, fill="#f0fdf4", stroke="#86efac", rx=8)
        else:
            self.rect(x, y, w, h, fill="#eff6ff", stroke="#93c5fd", rx=8)
        self.text(x + 14, y + 22, label, size=13, bold=True,
                  color=GREEN if ring3 else BLUE)

    def svg(self):
        head = (
            f'<svg xmlns="http://www.w3.org/2000/svg" width="{self.w}" '
            f'height="{self.h}" viewBox="0 0 {self.w} {self.h}" '
            f'xml:space="preserve" style="white-space: pre">\n'
            '<defs>\n'
            '<marker id="arrow" viewBox="0 0 10 10" refX="9" refY="5" '
            'markerWidth="8" markerHeight="8" orient="auto-start-reverse">'
            f'<path d="M0,0 L10,5 L0,10 z" fill="{INK}"/></marker>\n'
            '<pattern id="hatch" width="8" height="8" '
            'patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
            '<rect width="8" height="8" fill="#f8fafc"/>'
            '<line x1="0" y1="0" x2="0" y2="8" stroke="#cbd5e1" '
            'stroke-width="3"/></pattern>\n'
            '</defs>\n'
            f'<rect width="{self.w}" height="{self.h}" fill="#ffffff"/>\n')
        return head + "\n".join(self.items) + "\n</svg>\n"


FIGURES = []


def figure(fn):
    FIGURES.append(fn)
    return fn


def chain(f, y, items, h=34):
    """Boxes left to right joined by labelled arrows.

    items: (x, w, label, fill) for a box, (label,) for the arrow before it.
    Returns the centre x of every box.
    """
    centres = []
    prev = None
    pending = None
    for it in items:
        if len(it) == 1:
            pending = it[0]
            continue
        x, w, label, fill = it
        if prev is not None:
            f.arrow(prev, y + h / 2, x, y + h / 2, pending, mono=True)
        f.box(x, y, w, h, label, fill=fill, size=13)
        centres.append(x + w / 2)
        prev = x + w
        pending = None
    return centres


def pt_regs_rows(hi=()):
    """The 14 words of struct pt_regs, lowest address first."""
    names = ["ES", "DS", "EDI", "ESI", "EBP", "EBX", "EDX", "ECX", "EAX",
             "EIP", "CS", "EFLAGS", "ESP", "SS"]
    rows = []
    for i, n in enumerate(names):
        fill = KERNEL if i < 9 else HW
        if n in hi:
            fill = HILITE
        rows.append((n, fill, 1, False))
    return rows


# ====================================================================== #
# 03-boot.md
# ====================================================================== #

@figure
def overview():
    """01-overview.md 2: the whole system on one page."""
    f = Fig(880, 560)
    # ring 3: the tasks, one column per CPU
    f.lane(10, 10, 860, 150, T("タスク (Ring 3)", "tasks (ring 3)"), True)
    for cx, cpu, fill, stroke, names in (
            (225, 0, CPU0_BG, CPU0, ["Task 1", "Task 3", T("Task 5 (アイドル)", "Task 5 (idle)")]),
            (655, 1, CPU1_BG, CPU1, ["Task 4", "Task 2", T("Task 6 (アイドル)", "Task 6 (idle)")])):
        f.text(cx, 50, f"CPU {cpu}", size=14, anchor="middle", bold=True, color=stroke)
        for i, n in enumerate(names):
            f.box(cx - 195 + i * 132, 66, 126, 36, n, fill=fill, stroke=stroke, size=13)
        f.text(cx, 132, T("ふだん CPU が動かしているのはここ", "where the CPU usually runs"),
               size=12, anchor="middle", color=NOTE)

    # the ways into the kernel
    for x in (120, 550):
        f.arrow(x, 160, x, 210, "int $0x99", mono=True, side="right")
    f.text(230, 192, T("システムコール", "system call"), size=12, color=GREEN)

    # ring 0: one kernel shared by both CPUs
    f.lane(10, 210, 860, 170, T("カーネル (Ring 0) — 2 つの CPU で 1 つ", "kernel (ring 0) — one, shared by both CPUs"), False)
    items = [(25, T("入口", "entry"), "SAVE_ALL"),
             (195, T("サービス", "services"), "syscall_dispatch"),
             (365, T("タスクの表", "task table"), "tsk[ ]"),
             (535, T("同期・通信", "sync / comm"), "sem, dtq"),
             (705, T("出口", "exit"), "switch_task")]
    for x, title, sub in items:
        f.box(x, 250, 150, 52, [title, sub], fill=WHITE, size=13, bold=True, mono=[False, True])
    for x in (175, 345, 515, 685):
        f.arrow(x, 276, x + 20, 276)
    f.box(300, 322, 280, 38, T("kernel_lk: カーネル全体で 1 つのロック", "kernel_lk: one lock for the whole kernel"),
          fill=HILITE, size=12)

    # hardware
    f.rect(10, 430, 860, 120, fill="#fff7ed", stroke="#fdba74", rx=8)
    f.text(24, 452, T("ハードウェア", "hardware"), size=13, bold=True, color="#c2410c")
    hw = [(30, ["PIT", T("60 回/秒", "60 per second")]),
          (180, [T("キーボード", "keyboard"), "IRQ 1"]),
          (350, ["Local APIC", T("タイマー (各 CPU)", "timer (each CPU)")]),
          (540, [T("VGA 画面", "VGA screen"), "0xB8000"]),
          (700, [T("メモリ", "memory"), "16 MB"])]
    for x, lines in hw:
        f.box(x, 470, 140, 56, lines, fill=HW, size=13, bold=True, mono=[False, lines[1] in ("IRQ 1", "0xB8000")])
    f.arrow(100, 470, 100, 380, T("IRQ 0 (CPU 0)", "IRQ 0 (CPU 0)"), side="right")
    f.arrow(250, 470, 250, 380, T("CPU 0 へ", "to CPU 0"), side="right")
    f.arrow(420, 470, 420, 380, T("両 CPU", "both CPUs"), side="right")
    f.arrow(610, 380, 610, 470, "print_at", mono=True, side="right")
    return f


@figure
def boot_flow():
    """03-boot.md 1: from power-on to main()."""
    steps = [
        (T("電源投入", "Power on"), HW, [
            T("BIOS がフロッピーのセクタ 0 (512 バイト) を 0x7C00 に読み込み、",
              "The BIOS loads sector 0 of the floppy (512 bytes) at 0x7C00"),
            T("リアルモード (16 ビット) のまま 0x7C00 へジャンプする",
              "and jumps to 0x7C00, still in real mode (16-bit)")]),
        (T("boot.s (ブートセクタ)", "boot.s (boot sector)"), KERNEL, [
            T("1. 自分自身を 0x70000 へコピーして移動",
              "1. Copy itself to 0x70000 and move there"),
            T("2. BIOS でバナー \"Booting TinyITRON 0.1.0 ...\" を表示",
              "2. Print the banner \"Booting TinyITRON 0.1.0 ...\" via the BIOS"),
            T("3. セクタ 1〜128 (64 KB) をリニアアドレス 0x3000 へ読み込む",
              "3. Load sectors 1-128 (64 KB) at linear address 0x3000"),
            T("4. 0x0300:0000 (= 0x3000) へ far jump",
              "4. Far jump to 0x0300:0000 (= 0x3000)")]),
        (T("start.s (カーネルの先頭)", "start.s (start of the kernel)"), KERNEL, [
            T("1. A20 を有効化", "1. Enable A20"),
            T("2. GDT をロード", "2. Load the GDT"),
            T("3. CR0.PE = 1 にして 32 ビットのコードセグメントへ far jump",
              "3. Set CR0.PE = 1, far jump to the 32-bit code segment"),
            T("4. データセグメントレジスタを設定", "4. Set the data segment registers"),
            T("5. (CPU 0 のみ) .bss をゼロクリア", "5. (CPU 0 only) zero-fill .bss"),
            T("6. CPU ごとのスタックを設定して main() を呼ぶ",
              "6. Set the per-CPU stack and call main()")]),
        ("main()  (i386/main.c)", KERNEL, []),
    ]
    f = Fig(800, 10)
    x, w, h = 20, 230, 44
    blocks = [max(h, 21 * len(n)) for _, _, n in steps]
    y = 20 + (blocks[0] - h) / 2
    for i, (title, fill, notes) in enumerate(steps):
        f.box(x, y, w, h, title, fill=fill, bold=True)
        block = blocks[i]
        ny = y + h / 2 - 21 * (len(notes) - 1) / 2 + 5
        for j, n in enumerate(notes):
            f.text(x + w + 26, ny + j * 21, n, size=13, color=NOTE)
        if notes:
            f.line([(x + w + 14, y + h / 2 - block / 2 + 2),
                    (x + w + 14, y + h / 2 + block / 2 - 2)], arrow=False,
                   color="#b0bec5", sw=2)
        if i + 1 < len(steps):
            ny2 = y + h / 2 + block / 2 + 28 + blocks[i + 1] / 2 - h / 2
            f.arrow(x + w / 2, y + h, x + w / 2, ny2)
            y = ny2
        else:
            y += h
    f.h = int(y + 20)
    return f


@figure
def build_flow():
    """03-boot.md 2.2: the files make produces."""
    f = Fig(880, 300)
    f.box(20, 30, 140, 32, "boot/boot.s", mono=True)
    f.arrow(160, 46, 260, 46, "as + ld", mono=True)
    f.box(260, 30, 130, 32, "boot/boot", mono=True, fill=HILITE)
    f.text(325, 82, T("ブートセクタ (512 バイトの生バイナリ)",
                      "boot sector (512-byte raw binary)"),
           size=12, anchor="middle", color=NOTE)
    for i, n in enumerate(["start.s", "main.c", "video.c", "…"]):
        sy = 112 + i * 32
        f.box(20, sy, 140, 26, n, mono=True, size=13)
        f.line([(160, sy + 13), (178, sy + 13)], arrow=False)
    f.line([(178, 125), (178, 125 + 32 * 3)], arrow=False)
    f.arrow(178, 173, 250, 173, "as / gcc", mono=True)
    f.box(250, 157, 60, 32, "*.o", mono=True)
    f.arrow(310, 173, 430, 173, "ld (kernel.ld)", mono=True)
    f.box(430, 157, 120, 32, "_kernel", mono=True, fill=HILITE)
    f.text(490, 146, T("ELF (GDB 用のシンボル付き)", "ELF (with symbols for GDB)"),
           size=12, anchor="middle", color=NOTE)
    f.arrow(490, 189, 490, 232, "objcopy -O binary", mono=True, side="right")
    f.box(430, 232, 120, 32, "kernel", mono=True, fill=HILITE)
    f.text(490, 284, T("生バイナリ (先頭 = 0x3000)", "raw binary (first byte = 0x3000)"),
           size=12, anchor="middle", color=NOTE)
    f.line([(390, 46), (705, 46), (705, 232)])
    f.arrow(550, 248, 660, 248, "cat", mono=True)
    f.box(660, 232, 90, 32, "i386", mono=True, fill=HILITE)
    f.text(705, 284, T("run.sh がフロッピーの先頭に書き込む",
                       "run.sh writes it to the floppy"),
           size=12, anchor="middle", color=NOTE)
    return f


@figure
def floppy_layout():
    """03-boot.md 2.3: the floppy image."""
    f = Fig(800, 160)
    y, h = 36, 50
    f.fields(20, y, 1, h, [
        (100, "boot/boot", "", HILITE),
        (420, "kernel\n" + T("start.s → コード → 定数 → 初期値付き変数",
                             "start.s → code → constants → initialised data"),
         "", KERNEL),
        (220, T("0 で埋める", "zero-filled"), "", "url(#hatch)"),
    ], top=[(70, T("セクタ 0", "sector 0")), (330, T("セクタ 1〜", "sectors 1-")),
            (650, T("残り", "the rest"))])
    f.hbrace(120, 540, y + h + 6, T("boot.s は常にセクタ 1〜128 (64 KB) を読む",
                                    "boot.s always reads sectors 1-128 (64 KB)"))
    f.text(650, y + h + 30, T("run.sh が 1.44 MB に拡張", "run.sh pads it to 1.44 MB"),
           size=12, anchor="middle", color=NOTE)
    return f


@figure
def kernel_layout():
    """03-boot.md 2.4: sections placed by kernel.ld."""
    f = Fig(820, 410)
    x, w, h = 150, 220, 40
    rows = [
        (".start", T("start.s (両 CPU の入口、GDT、cpu_num)",
                     "start.s (entry for both CPUs, GDT, cpu_num)"), KERNEL, True),
        (".text", T("カーネルのコード", "kernel code"), KERNEL, True),
        (".rodata", T("カーネルの定数 (文字列など)", "kernel constants (strings etc.)"),
         KERNEL, True),
        (".data", T("カーネルの初期値付きグローバル変数",
                    "kernel initialised global variables"), KERNEL, True),
        (".user_text", T("ユーザー側のコード (user.o と libc.a)",
                         "user code (user.o and libc.a)"), USER, True),
        (".user_data", T("ユーザー側の定数と初期値付きの変数",
                         "user constants and initialised variables"), USER, True),
        (".user_bss", T("ユーザー側の初期値なしの変数、ユーザースタック",
                        "user uninitialised variables, user stacks"), USER, False),
        (".bss", T("カーネルの初期値なし (0) のグローバル変数",
                   "kernel uninitialised (zero) global variables"), KERNEL, False),
    ]
    marks = {".start": ("0x3000", None),
             ".user_text": ("__user_start", T("4 KB 境界", "4 KB boundary")),
             ".bss": ("__user_end", T("4 KB 境界", "4 KB boundary"))}
    y = 30
    for name, desc, fill, in_image in rows:
        f.box(x, y, w, h, name, fill=fill, mono=True, dash=not in_image)
        f.text(x + w + 16, y + 25, desc, size=13, color=NOTE)
        if name in marks:
            a, b = marks[name]
            f.text(x - 10, y + 5, a, size=12, mono=True, anchor="end")
            if b:
                f.text(x - 10, y + 19, b, size=11, anchor="end", color=NOTE)
        y += h
    f.brace(720, 190, 310, [T("Ring 3 が", "pages that"), T("触れるページ", "ring 3 may"),
                            T("(§6)", "touch (§6)")], color=GREEN)
    f.rect(20, 372, 26, 16, fill=WHITE, rx=2)
    f.text(54, 385, T("kernel (生バイナリ) に入る", "in the raw binary kernel"),
           size=12, color=NOTE)
    f.rect(300, 372, 26, 16, fill=WHITE, rx=2, dash=True)
    f.text(334, 385, T("入らない (start.s が 0 で埋める)",
                       "not in it (start.s fills it with zero)"), size=12, color=NOTE)
    return f


@figure
def gdt_descriptor():
    """03-boot.md 4.3: one GDT descriptor."""
    f = Fig(860, 240)
    f.text(30, 24, T("例: カーネルのコード (セレクタ 0x08)",
                     "Example: kernel code (selector 0x08)"), size=13, bold=True)
    f.fields(30, 62, 100, 60, [
        (2, "limit[15:0]", "0xFFFF", DATA),
        (2, "base[15:0]", "0x0000", DATA),
        (1, "base\n[23:16]", "0x00", DATA),
        (1, "access", "0x9A", HILITE),
        (0.5, "flags", "0xC", KERNEL),
        (0.5, "limit\n[19:16]", "0xF", DATA),
        (1, "base\n[31:24]", "0x00", DATA),
    ], top=[(i + 0.5, T(f"バイト {i}", f"byte {i}")) for i in range(8)])
    rows = [
        ("access", "0x9A", T("存在, DPL 0, コード, 読み出し可",
                             "present, DPL 0, code, readable"),
         "0xFA", T("同じで DPL 3", "same with DPL 3")),
        ("", "0x92", T("存在, DPL 0, データ, 書き込み可",
                       "present, DPL 0, data, writable"),
         "0xF2", T("同じで DPL 3", "same with DPL 3")),
        ("flags", "0xC", T("G (リミットを 4 KB 単位で数える) + D/B (32 ビットセグメント)",
                           "G (limit counted in 4 KB units) + D/B (32-bit segment)"),
         "", ""),
    ]
    for i, (k, v1, d1, v2, d2) in enumerate(rows):
        yy = 162 + i * 24
        f.text(30, yy, k, size=13, mono=True, bold=True)
        f.text(100, yy, v1, size=13, mono=True)
        f.text(145, yy, d1, size=13, color=NOTE)
        if v2:
            f.text(500, yy, v2, size=13, mono=True)
            f.text(545, yy, d2, size=13, color=NOTE)
    return f


@figure
def cpu_branch():
    """03-boot.md 4.5: where the two CPUs part in start.s."""
    f = Fig(640, 330)
    cx = 320
    f.path(f"M{cx},20 L{cx + 110},55 L{cx},90 L{cx - 110},55 Z", fill=HILITE)
    f.text(cx, 60, "cpu_num == 0 ?", size=14, mono=True, anchor="middle")
    cols = [
        (160, T("はい", "yes"), "CPU 0 (BSP)", CPU0, CPU0_BG,
         [(T(".bss を 0 で埋める", "fill .bss with zero"), False),
          ("ESP = 0x7A0000", True), ("call main", True)]),
        (480, T("いいえ", "no"), "CPU 1 (AP)", CPU1, CPU1_BG,
         [(T("何もしない (CPU 0 が埋めた)", "nothing (CPU 0 already did)"), None),
          ("ESP = 0x770000", True), ("call ap_main", True)]),
    ]
    for x, ans, name, col, bg, steps in cols:
        sx = cx - 110 if x < cx else cx + 110
        f.line([(sx, 55), (x, 55), (x, 110)])
        f.text((sx + x) / 2, 47, ans, size=13, anchor="middle", color=NOTE)
        f.box(x - 115, 110, 230, 34, name, fill=bg, stroke=col, bold=True, sw=1.8)
        y = 144
        for label, mono in steps:
            f.arrow(x, y, x, y + 26)
            y += 26
            f.box(x - 115, y, 230, 34, label,
                  fill=KERNEL if mono is not None else WHITE, mono=bool(mono),
                  dash=mono is None, color=NOTE if mono is None else INK, size=13)
            y += 34
    return f


@figure
def memory_map():
    """03-boot.md 5: physical memory."""
    f = Fig(900, 10)
    ax, bx, bw = 122, 134, 300
    nx = bx + bw + 48			# notes column
    y = 20
    # (address, lines, fill, height, note, monospace)
    rows = [
        ("0x00000000", [T("割り込みベクタ表, BIOS データ", "interrupt vector table, BIOS data")],
         DATA, 30, T("ページ 0 は割り当てない (§6)", "page 0 is not mapped (§6)"), False),
        ("0x00000500", [T("リアルモード用スタック", "real-mode stack")], DATA, 30,
         T("start.s の 16 ビット部分だけが使う", "only the 16-bit part of start.s uses it"), False),
        ("0x00003000", [".start .text .rodata .data"], KERNEL, 30, None, True),
        ("0x00005000", [".user_text .user_data"], USER, 30, None, True),
        ("0x000057C0", [".user_bss   task_count ...", "user_stack[17][4 KB]"], USER, 46,
         None, True),
        ("0x00017000", [".bss   idt, tss", "kernel_stack[17][4 KB]"], KERNEL, 46, None, True),
        ("0x00029000", ["page_dir, low_table[2], lapic_table"], KERNEL, 30,
         T("ページング用の表 (4 KB 境界)", "paging tables (4 KB aligned)"), True),
        ("0x0002D000", [T("tsk[]、セマフォなどの表", "tsk[], semaphore tables etc.")],
         KERNEL, 30, None, False),
        ("0x0002D480", [T("(空き)", "(free)")], WHITE, 30, None, False),
        ("0x00070000", [T("boot.s の移動先 (もう使わない)", "where boot.s moved (no longer used)")],
         DATA, 30, None, False),
        ("0x000B8000", [T("VGA テキスト画面", "VGA text screen")], HW, 30,
         T("video.c が直接書き込む (カーネルページ)", "video.c writes it directly (kernel page)"),
         False),
        ("0x00100000", [""], WHITE, 120,
         T("A20 を有効にしたので使える", "usable because A20 is enabled"), False),
        ("0x00800000", [T("(割り当てない)", "(not mapped)")], "url(#hatch)", 40, None, False),
    ]
    tops = {}
    for addr, lines, fill, h, note, mono in rows:
        tops[addr] = (y, h)
        f.text(ax, y + 4, addr, size=12, mono=True, anchor="end")
        free = lines[0].startswith("(")
        f.box(bx, y, bw, h, lines, fill=fill, rx=0, mono=mono, size=13,
              color=NOTE if free else INK)
        if note:
            ny = y + 24 if h > 60 else y + h / 2 + 5
            f.text(nx, ny, note, size=12, color=NOTE)
        y += h
    f.text(ax, y + 4, "0x01000000", size=12, mono=True, anchor="end")
    f.text(nx, y + 5, "← 16 MB (QEMU -m 16)", size=12, color=NOTE)

    # the two boot stacks inside the free megabytes
    fy, fh = tops["0x00100000"]
    f.text(bx + bw / 2, fy + 24, T("(空き)", "(free)"), size=13, anchor="middle", color=NOTE)
    for addr, who, col, yy in (
            ("0x00770000", T("CPU 1 の起動時スタック", "CPU 1 boot stack"), CPU1, fy + 66),
            ("0x007A0000", T("CPU 0 の起動時スタック", "CPU 0 boot stack"), CPU0, fy + 100)):
        f.text(ax, yy + 4, addr, size=12, mono=True, anchor="end")
        f.line([(bx, yy), (bx + bw, yy)], arrow=False, dash=True, color=col, sw=1)
        f.arrow(bx + 30, yy, bx + 30, yy - 20, color=col)
        f.text(bx + 42, yy - 6, who + T(" (低いアドレスへ伸びる)", " (grows down)"),
               size=12, color=col)
    f.text(nx, tops["0x0002D480"][0] + 4, "← __bss_end", size=12, mono=True, color=NOTE)
    f.text(nx, tops["0x00800000"][0] + 4,
           T("← ここまでを割り当てる (§6)", "← mapped up to here (§6)"), size=12, color=NOTE)
    # the loaded image and the user pages
    t0 = tops["0x00003000"][0]
    t1 = tops["0x00005000"]
    f.brace(bx + bw + 6, t0, t1[0] + t1[1],
            [T("boot.s が読み込んだ範囲 (最大 64 KB)", "loaded by boot.s (up to 64 KB)")],
            label_y=t0 + 14)
    u = tops["0x000057C0"]
    f.brace(bx + bw + 26, t1[0], u[0] + u[1],
            [T("ユーザーページ (U/S = 1)", "user pages (U/S = 1)")], color=GREEN,
            label_y=u[0] + 24)
    # the Local APIC, far above
    y += 14
    f.text(bx + bw / 2, y + 12, "⋮", size=16, anchor="middle", color=NOTE)
    y += 24
    f.text(ax, y + 4, "0xFEE00000", size=12, mono=True, anchor="end")
    f.box(bx, y, bw, 30, T("Local APIC のレジスタ (smp.c)", "Local APIC registers (smp.c)"),
          fill=HW, rx=0, size=13)
    f.text(nx, y + 20, T("この 4 KB だけ割り当てる", "only these 4 KB are mapped"),
           size=12, color=NOTE)
    f.h = int(y + 50)
    return f


@figure
def paging():
    """03-boot.md 6.2: two-level translation."""
    f = Fig(820, 400)
    ax = 250
    f.text(ax - 14, 52, T("リニアアドレス", "linear address"), size=13, anchor="end", bold=True)
    fx = [(150, "31..22", T("PDE の添字", "PDE index")),
          (150, "21..12", T("PTE の添字", "PTE index")),
          (170, "11..0", T("ページ内のオフセット", "offset in the page"))]
    x = ax
    mids = []
    for w, bits, name in fx:
        f.box(x, 30, w, 36, bits, fill=HILITE, rx=0, mono=True, size=13)
        f.text(x + w / 2, 84, name, size=12, anchor="middle", color=NOTE)
        mids.append(x + w / 2)
        x += w

    def table(x, y, w, h, hi, label, sub, fill):
        f.rect(x, y, w, h, fill=fill, rx=0)
        for yy in range(y + 20, y + h, 20):
            f.line([(x, yy), (x + w, yy)], arrow=False, color="#cbd5e1", sw=0.8)
        if hi is not None:
            f.rect(x, hi, w, 20, fill=HILITE, rx=0)
        f.text(x + w / 2, y + h + 22, label, size=13, anchor="middle", mono=label.isascii())
        if sub:
            f.text(x + w / 2, y + h + 40, sub, size=12, anchor="middle", color=NOTE)

    ty, th = 160, 180
    f.box(20, ty - 17, 80, 34, "CR3", fill=KERNEL, mono=True, bold=True)
    table(170, ty, 140, th, ty + 60, "page_dir[1024]",
          T("ページディレクトリ", "page directory"), KERNEL)
    f.text(240, ty + 74, "PDE", size=12, anchor="middle", mono=True)
    table(420, ty, 140, th, ty + 120, T("ページテーブル[1024]", "page table[1024]"),
          "low_table, lapic_table", KERNEL)
    f.text(490, ty + 134, "PTE", size=12, anchor="middle", mono=True)
    table(650, ty, 140, th, None, T("4 KB のページ", "4 KB page"), None, WHITE)
    f.rect(650, ty + 150, 140, 10, fill=HILITE, rx=0)
    f.text(700, ty + 144, T("目的のバイト", "the byte"), size=12, anchor="middle", color=NOTE)
    f.arrow(100, ty, 170, ty)
    f.line([(mids[0], 92), (mids[0], 120), (240, 120), (240, ty + 60)])
    f.line([(310, ty + 70), (365, ty + 70), (365, ty), (420, ty)])
    f.line([(mids[1], 92), (mids[1], 120), (490, 120), (490, ty + 120)])
    f.line([(560, ty + 130), (605, ty + 130), (605, ty), (650, ty)])
    f.line([(mids[2], 92), (mids[2], 120), (760, 120), (760, ty + 150)])
    return f


# ====================================================================== #
# 05-interrupt.md
# ====================================================================== #

@figure
def interrupt_flow():
    """05-interrupt.md 1: a timer interrupt, end to end."""
    f = Fig(760, 420)
    c = chain(f, 20, [(40, 120, T("PIT (タイマー)", "PIT (timer)"), HW), ("IRQ 0",),
                      (250, 80, "PIC", HW), (T("ベクタ 0x80", "vector 0x80"),),
                      (490, 80, "CPU", HW)])
    f.arrow(c[2], 54, c[2], 110, T("IDT[0x80] を引く", "looks up IDT[0x80]"), side="right")
    m1, b1 = f.card(330, 110, 400, "intr_irq0", [
        ("SAVE_ALL", T("レジスタをスタックに積む", "push the registers")),
        ("call c_intr_irq0", "")], file="intr.s", codew=150)
    f.card(20, 190, 270, "c_intr_irq0", [
        ("timer_ticks++", ""),
        ("sched_tick()", T("時間待ちを数える", "count timed waits")),
        (T("~PIC に EOI を送る", "~send EOI to the PIC"), "")], file="interrupt.c",
        codew=120)
    f.line([(330, m1[1]), (310, m1[1]), (310, 212), (290, 212)])
    f.arrow(c[2], b1, c[2], 290)
    f.card(330, 290, 400, "intr_return", [
        ("call switch_task", T("必要ならタスクを切り替える (§11)",
                               "switch tasks if needed (§11)")),
        ("RESTORE_ALL", T("レジスタを戻す", "restore the registers")),
        ("iret", T("割り込まれた場所へ戻る", "return to the interrupted code"))],
        file="intr.s", codew=150)
    return f


@figure
def idt_gate():
    """05-interrupt.md 3: one IDT gate."""
    f = Fig(860, 215)
    f.fields(30, 36, 100, 56, [
        (2, "offset[15:0]", "", DATA),
        (2, "selector", "0x08", DATA),
        (1, "0", "", DATA),
        (1, "type", "0x8E", HILITE),
        (2, "offset[31:16]", "", DATA),
    ], top=[(i + 0.5, T(f"バイト {i}", f"byte {i}")) for i in range(8)])
    rows = [
        ("offset", T("受け口 (intr_irq0 など) のアドレス。下位と上位の 16 ビットに分かれる",
                     "address of the entry point (intr_irq0 etc.), split into low and high 16 bits")),
        ("selector", T("0x08 = カーネルのコード", "0x08 = kernel code")),
        ("type", T("0x8E = 存在 | DPL 0 | 32 ビット割り込みゲート",
                   "0x8E = present | DPL 0 | 32-bit interrupt gate")),
        ("", T("0xEE = 同じで DPL 3 (システムコールだけ)", "0xEE = same with DPL 3 (system call only)")),
    ]
    for i, (k, d) in enumerate(rows):
        f.text(30, 126 + i * 24, k, size=13, mono=True, bold=True)
        f.text(120, 126 + i * 24, d, size=13, color=NOTE)
    return f


@figure
def pic():
    """05-interrupt.md 4: master and slave PIC."""
    f = Fig(700, 320)
    f.box(270, 30, 190, 130, [T("マスタ", "master"), T("ポート 0x20 / 0x21", "ports 0x20 / 0x21")],
          fill=HW, bold=True)
    f.box(270, 220, 190, 70, [T("スレーブ", "slave"), T("ポート 0xA0 / 0xA1", "ports 0xA0 / 0xA1")],
          fill=HW, bold=True)
    for y, s in ((60, "IRQ 0 (PIT)"), (95, T("IRQ 1 (キーボード)", "IRQ 1 (keyboard)")),
                 (130, T("IRQ 3〜7", "IRQ 3-7"))):
        f.arrow(170, y, 270, y)
        f.text(164, y + 4, s, size=13, anchor="end")
    f.arrow(170, 255, 270, 255)
    f.text(164, 259, T("IRQ 8〜15", "IRQ 8-15"), size=13, anchor="end")
    f.arrow(365, 220, 365, 160)
    f.text(377, 194, T("IRQ 2 に入る", "into IRQ 2"), size=12, color=NOTE)
    f.arrow(460, 95, 570, 95, "INTR", mono=True)
    f.box(570, 75, 90, 40, "CPU", fill=HW, bold=True)
    return f


@figure
def cpu_push():
    """05-interrupt.md 6.1: what the CPU pushes."""
    f = Fig(720, 300)
    rh = 30
    f.text(160, 24, T("Ring 3 から来たとき", "From ring 3"), size=14, anchor="middle", bold=True)
    f.text(160, 44, T("(スタックを切り替える)", "(the stack is switched)"), size=12,
           anchor="middle", color=NOTE)
    tops, bot = f.stack(100, 70, 120, rh, [(r, HW, 1, False) for r in
                                            ("SS", "ESP", "EFLAGS", "CS", "EIP")])
    f.text(228, 74, "← tss.esp0", size=12, mono=True, color=NOTE)
    f.text(228, bot - 11, "← ESP", size=13, mono=True, bold=True)
    f.text(500, 24, T("Ring 0 から来たとき", "From ring 0"), size=14, anchor="middle", bold=True)
    f.text(500, 44, T("(同じスタックのまま)", "(the same stack)"), size=12,
           anchor="middle", color=NOTE)
    tops, bot2 = f.stack(440, 70, 120, rh, [
        (T("割り込まれた\nコードのデータ", "data of the\ninterrupted code"), WHITE, 2, True),
        ("EFLAGS", HW, 1, False), ("CS", HW, 1, False), ("EIP", HW, 1, False)])
    f.text(568, bot2 - 11, "← ESP", size=13, mono=True, bold=True)
    f.arrow(44, bot2, 44, 86)
    f.text(44, 76, T("高いアドレス", "high address"), size=11, anchor="middle", color=NOTE)
    f.text(360, 282, T("tiny-itron では割り込みは常に Ring 3 で起きるので、左の形だけが現れる",
                       "In tiny-itron interrupts always arrive in ring 3, so only the left shape occurs"),
           size=12, anchor="middle", color=NOTE)
    return f


@figure
def pt_regs():
    """05-interrupt.md 6.2: the frame SAVE_ALL completes."""
    f = Fig(560, 410)
    x, w, rh = 150, 130, 24
    tops, bot = f.stack(x, 36, w, rh, pt_regs_rows())
    for i, t in enumerate(tops):
        f.text(x - 12, t + 17, f"ESP+0x{i * 4:02X}", size=12, mono=True, anchor="end",
               color=NOTE)
    f.brace(x + w + 8, tops[0], tops[9], [T("SAVE_ALL が積む", "pushed by SAVE_ALL")])
    f.brace(x + w + 8, tops[9], tops[12], [T("CPU が積む", "pushed by the CPU")])
    f.brace(x + w + 8, tops[12], bot, [T("CPU が積む", "pushed by the CPU,"),
                                       T("(Ring 3 から来たときだけ)", "from ring 3 only")])
    f.text(x, 26, "ESP (= struct pt_regs *)", size=12, mono=True)
    f.arrow(44, 40, 44, bot)
    f.text(44, bot + 16, T("高いアドレス", "high address"), size=11, anchor="middle", color=NOTE)
    return f


@figure
def tss():
    """05-interrupt.md 8: how the CPU finds the kernel stack."""
    f = Fig(780, 290)
    x, w = 20, 400
    f.box(x, 20, w, 40, T("Ring 3 で割り込み発生", "an interrupt arrives in ring 3"), fill=USER)
    f.arrow(x + w / 2, 60, x + w / 2, 110,
            T("CPU が Task Register の指す TSS を読む", "the CPU reads the TSS the Task Register points to"),
            side="right")
    f.box(x, 110, w, 50, ["SS = tss.ss0 (0x10),  ESP = tss.esp0",
                          T("ここからカーネルスタック", "from here on: the kernel stack")],
          fill=KERNEL, mono=[True, False], size=13)
    f.arrow(x + w / 2, 160, x + w / 2, 210)
    f.box(x, 210, w, 40, T("SS, ESP, EFLAGS, CS, EIP を積んで受け口へ",
                           "push SS, ESP, EFLAGS, CS, EIP, jump to the entry"), fill=HW, size=13)
    tx = 580
    f.box(tx, 20, 170, 34, "TR = 0x28 / 0x30", fill=HW, mono=True, size=13)
    f.text(tx + 85, 72, "CPU 0 / CPU 1", size=11, anchor="middle", color=NOTE)
    f.arrow(tx + 85, 78, tx + 85, 96)
    tops, bot = f.stack(tx, 96, 170, 26, [("tss[cpu]", KERNEL, 1, False),
                                          ("…", WHITE, 1, True),
                                          ("esp0", HILITE, 1, False),
                                          ("ss0 = 0x10", HILITE, 1, False),
                                          ("…", WHITE, 1, True)])
    f.line([(tx, tops[2] + 26), (500, tops[2] + 26), (500, 135), (x + w + 2, 135)], dash=True)
    f.text(tx + 85, bot + 22, T("switch_task が esp0 を書き換える (§11)",
                                "switch_task rewrites esp0 (§11)"),
           size=11, anchor="middle", color=NOTE)
    return f


@figure
def syscall_flow():
    """05-interrupt.md 9.1: print_at from ring 3 to the kernel and back."""
    f = Fig(800, 555)
    f.lane(10, 10, 780, 100, "Ring 3", True)
    f.lane(10, 130, 780, 415, "Ring 0", False)
    x, w = 110, 560
    f.box(x, 44, 300, 34, 'print_at(4, 0, "...", 0x07)', fill=USER, mono=True, size=13)
    f.text(x + w, 40, "lib/lib.c", size=11, mono=True, anchor="end", color=NOTE)
    f.text(x + 316, 66, T("call_kernel(): EAX = 機能コード, EBX〜EDI = 引数",
                          "call_kernel(): EAX = function code, EBX-EDI = arguments"),
           size=12, color=NOTE)
    f.arrow(x + 150, 78, x + 150, 164, "int $0x99", mono=True, side="right")
    m, b = f.card(x, 164, w, "intr_syscall", [
        ("SAVE_ALL", T("ユーザーの EAX〜EDI が pt_regs に入る", "the user's EAX-EDI go into pt_regs")),
        ("push ESP", T("= struct pt_regs * を引数にする", "= pass struct pt_regs * as the argument"))],
        file="intr.s", codew=110)
    f.arrow(x + 150, b, x + 150, b + 22)
    m, b = f.card(x, b + 22, w, "c_intr_syscall(regs)", [
        ("regs->eax = syscall_dispatch(regs->eax, regs->ebx, ...)", "")], file="interrupt.c")
    f.arrow(x + 150, b, x + 150, b + 22)
    m, b = f.card(x, b + 22, w, "syscall_dispatch(fncd, a1..a5)", [
        ("switch (fncd)", T("で各サービスの関数を呼ぶ", "calls the function of each service"))],
        file="kernel/syscall.c", codew=130)
    f.arrow(x + 150, b, x + 150, b + 22)
    m, b = f.card(x, b + 22, w, "intr_return", [
        ("RESTORE_ALL", T("regs->eax がユーザーの EAX に戻る", "regs->eax goes back to the user's EAX")),
        ("iret", T("Ring 3 へ", "to ring 3"))], file="intr.s", codew=110)
    f.line([(x, m[1]), (60, m[1]), (60, 61), (x, 61)])
    f.text(54, (m[1] + 61) / 2, "iret", size=12, mono=True, anchor="end", color=NOTE)
    return f


@figure
def first_frame():
    """05-interrupt.md 10: the frame a new task starts from."""
    f = Fig(880, 360)
    x, w, rh = 190, 250, 26
    rows = [(T("(下へ伸びる)", "(grows down)"), WHITE, 2, True),
            ("es\t0x23", KERNEL, 1, False), ("ds\t0x23", KERNEL, 1, False),
            ("edi … eax\t0", KERNEL, 1, False),
            ("eip\t" + T("タスクの入口", "task entry"), HILITE, 1, False),
            ("cs\t0x1B", HILITE, 1, False), ("eflags\t0x202", HILITE, 1, False),
            ("esp\t" + T("スタックの上端", "stack top"), HILITE, 1, False),
            ("ss\t0x23", KERNEL, 1, False)]
    f.text(x + w / 2, 22, T("タスクのカーネルスタック", "the task's kernel stack"), size=13,
           anchor="middle", bold=True)
    tops, bot = f.stack(x, 34, w, rh, rows, size=13)
    f.text(x - 10, tops[1] + 5, "frame →", size=12, mono=True, anchor="end")
    f.text(x - 10, bot + 5, T("一番上 (= tss.esp0) →", "top (= tss.esp0) →"), size=12, anchor="end")
    f.text(x + w + 16, tops[1] + 30, T("0x23 = ユーザーデータ", "0x23 = user data"), size=12,
           color=NOTE)
    f.text(x + w + 16, tops[5] + 17, T("ユーザーコード、RPL 3 → iret で Ring 3 に下りる",
                                       "user code, RPL 3: iret drops to ring 3"), size=12, color=NOTE)
    f.text(x + w + 16, tops[6] + 17, T("IF = 1: Ring 3 に入った瞬間から割り込みを受け付ける",
                                       "IF = 1: interrupts are taken from the first instruction"),
           size=12, color=NOTE)
    f.box(720, tops[4] - 52, 140, 44, [T("タスクの関数", "task function"), "(user.c)"],
          fill=USER, size=12, mono=[False, True])
    f.line([(x + w, tops[4] + 13), (680, tops[4] + 13), (680, tops[4] - 30), (720, tops[4] - 30)])
    f.box(720, tops[7] + 36, 140, 44, [T("ユーザースタック", "user stack"), "user_stack[id]"],
          fill=USER, size=12, mono=[False, True])
    f.line([(x + w, tops[7] + 13), (680, tops[7] + 13), (680, tops[7] + 58), (720, tops[7] + 58)])
    return f


@figure
def context_switch():
    """05-interrupt.md 11.1: switching from task A to task B."""
    f = Fig(960, 320)
    sw = 150

    def task_stack(x, name):
        f.text(x + sw / 2, 24, T(f"タスク {name} のカーネルスタック", f"task {name}'s kernel stack"),
               size=13, anchor="middle", bold=True)
        label = T(f"{name} の pt_regs", f"{name}'s pt_regs")
        tops, bot = f.stack(x, 36, sw, 30, [("", WHITE, 2, True), (label, KERNEL, 2, False)])
        return tops[1]

    a = task_stack(120, "A")
    b = task_stack(660, "B")
    f.text(112, a + 5, T("いまの ESP →", "current ESP →"), size=12, anchor="end")
    f.text(818, b + 5, "← tsk[B].kern_esp", size=12, mono=True)
    m, bot = f.card(330, 60, 290, "switch_task(frame)", [
        ("tsk[A].kern_esp = ESP", ""),
        ("B = schedule(cpu)", ""),
        ("tss.esp0 = " + T("B の一番上", "top of B"), ""),
        ("return tsk[B].kern_esp", "")], file="proc.c", size=12)
    f.arrow(270, a + 50, 330, a + 50)
    f.line([(330, m[0]), (272, m[0])], dash=True)
    f.text(195, a + 84, T("A の続きの場所を覚える", "remembers where A resumes"), size=11,
           anchor="middle", color=NOTE)
    f.arrow(475, bot, 475, bot + 34)
    f.box(315, bot + 34, 320, 36, "movl %eax, %esp → RESTORE_ALL → iret", fill=HILITE,
          mono=True, size=12)
    f.line([(635, bot + 52), (735, bot + 52), (735, a + 60)])
    f.text(745, bot + 46, T("B が動き出す", "B runs"), size=12, color=NOTE)
    return f


@figure
def keyboard_flow():
    """05-interrupt.md 12.1: from a key press to the data queue."""
    f = Fig(820, 400)
    c = chain(f, 20, [(20, 60, T("キー", "key"), HW), ("",),
                      (120, 190, T("キーボードコントローラ", "keyboard controller"), HW),
                      ("IRQ 1",), (390, 70, "PIC", HW), (T("ベクタ 0x81", "vector 0x81"),),
                      (590, 90, "CPU 0", CPU0_BG)])
    f.arrow(c[3], 54, c[3], 100)
    m1, b1 = f.card(430, 100, 370, "intr_irq1", [
        ("SAVE_ALL", ""), ("call c_intr_irq1", "")], file="intr.s")
    f.card(20, 150, 370, "c_intr_irq1", [
        ("key_intr()", ""),
        (">inb(0x60)", T("スキャンコードを読む", "read the scan code")),
        (T(">~文字に変換する", ">~convert it to a character"), ""),
        (">sys_ipsnd_dtq(key_dtq_id, " + T("文字", "c") + ")", ""),
        (T("~PIC に EOI を送る", "~send EOI to the PIC"), "")],
        file="interrupt.c, keyboard.c", codew=130)
    f.line([(430, m1[1]), (410, m1[1]), (410, 172), (390, 172)])
    f.arrow(c[3], b1, c[3], 300)
    f.card(430, 300, 370, "intr_return", [
        ("switch_task → RESTORE_ALL → iret", "")], file="intr.s")
    return f


# ====================================================================== #
# 08-kernel.md
# ====================================================================== #

@figure
def task_states():
    """08-kernel.md 2: task states."""
    f = Fig(900, 310)

    def state(x, y, name, sub, fill, dash=False):
        f.box(x, y, 150, 56, [name, sub], fill=fill, mono=[True, False], bold=True,
              dash=dash, rx=28)

    state(360, 50, "TTS_RDY", T("実行可能", "ready"), KERNEL)
    state(650, 50, "TTS_RUN", T("実行中", "running"), HILITE)
    state(650, 230, "TTS_WAI", T("待ち", "waiting"), DATA)
    f.arrow(200, 78, 360, 78)
    f.text(280, 66, "cre_tsk", size=11, mono=True, anchor="middle", color=NOTE)
    f.text(280, 96, "make_ready()", size=11, mono=True, anchor="middle", color=NOTE)
    f.arrow(510, 66, 650, 66, "schedule()", mono=True)
    f.arrow(650, 92, 510, 92, T("別のタスクが選ばれた", "another task chosen"), side="below")
    f.arrow(725, 106, 725, 230)
    f.text(737, 160, T("slp_tsk、wai_sem など", "slp_tsk, wai_sem etc."), size=12, color=NOTE)
    f.text(737, 176, "make_wait()", size=11, mono=True, color=NOTE)
    f.line([(650, 258), (435, 258), (435, 106)])
    f.text(445, 190, T("wup_tsk、sig_sem など", "wup_tsk, sig_sem etc."), size=12, color=NOTE)
    f.text(445, 206, "make_ready()", size=11, mono=True, color=NOTE)
    return f


@figure
def wakeup_early():
    """08-kernel.md 5.1: a wakeup that arrives before slp_tsk."""
    f = Fig(760, 250)
    x1, x3 = 160, 450
    f.lifeline(x1, 20, 230, "Task 1", CPU0_BG, CPU0)
    f.lifeline(x3, 20, 230, "Task 3", CPU0_BG, CPU0,
               sub=T("まだ slp_tsk の前", "not yet in slp_tsk"))
    f.arrow(x1, 100, x3, 100, "wup_tsk(3)", mono=True)
    f.text(x3 + 12, 104, "wupcnt: 0 → 1", size=13, mono=True)
    f.text(x3, 150, "⋮", size=16, anchor="middle", color=NOTE)
    f.path(f"M{x3},180 h36 v22 h-32", arrow=True)
    f.text(x3 + 48, 190, "slp_tsk():  wupcnt 1 → 0", size=13, mono=True)
    f.text(x3 + 48, 210, T("待たずに戻る", "returns without waiting"), size=12, color=NOTE)
    return f


@figure
def sleep_wakeup():
    """08-kernel.md 5.1: two tasks take turns with slp_tsk / wup_tsk."""
    f = Fig(760, 420)
    x1, x3 = 230, 520
    f.lifeline(x1, 20, 400, "Task A", CPU0_BG, CPU0)
    f.lifeline(x3, 20, 400, "Task B", CPU0_BG, CPU0)
    f.bar(x1, 52, 250, CPU0)
    f.bar(x3, 250, 350, CPU0)
    f.bar(x1, 350, 400, CPU0)
    f.arrow(x1 + 6, 80, x3 - 6, 80, "cre_tsk(B)", mono=True)
    f.text(x3 + 16, 84, T("(生成されたが、まだ順番が来ない)", "(created, not yet its turn)"),
           size=12, color=NOTE)
    f.rect(110, 120, 600, 250, fill="none", stroke="#90a4ae", rx=4, dash=True)
    f.text(120, 138, T("繰り返し", "loop"), size=12, bold=True, color=NOTE)
    f.text(x1 - 14, 164, T("処理する", "does its work"), size=13, anchor="end")
    f.arrow(x1 + 6, 200, x3 - 6, 200, "wup_tsk(B)", mono=True)
    f.text(x3 + 16, 204, T("起床 (実行可能になる)", "woken (becomes ready)"), size=12, color=NOTE)
    f.text(x1 - 14, 254, "slp_tsk()", size=13, mono=True, anchor="end")
    f.text(x3 + 16, 284, T("処理する", "does its work"), size=13)
    f.arrow(x3 - 6, 320, x1 + 6, 320, "wup_tsk(A)", mono=True)
    f.text(x1 - 14, 324, T("起床", "woken"), size=12, anchor="end", color=NOTE)
    f.text(x3 + 16, 354, "slp_tsk()", size=13, mono=True)
    f.rect(560, 386, 14, 12, fill=CPU0, stroke=CPU0, rx=2)
    f.text(580, 396, T("= CPU 0 で実行中", "= running on CPU 0"), size=12, color=NOTE)
    return f


@figure
def relay_path():
    """02-demo.md 3 and 08-kernel.md 7.1: a key through the bucket relay."""
    f = Fig(780, 640)
    cx, tw, qw, h = 400, 130, 90, 40
    tx, qx = cx - tw / 2, cx - qw / 2

    def queue(y, name):
        f.rect(qx, y, qw, h, fill=DATA)
        for i in range(1, 4):
            f.line([(qx + qw - i * 12, y), (qx + qw - i * 12, y + h)], arrow=False,
                   color="#94a3b8", sw=0.8)
        f.text(qx + 29, y + 25, name, size=13, mono=True, anchor="middle", bold=True)

    def task(y, name, cpu):
        fill, stroke = (CPU0_BG, CPU0) if cpu == 0 else (CPU1_BG, CPU1)
        f.box(tx, y, tw, h, name, fill=fill, size=13, stroke=stroke, bold=True)
        f.text(tx + tw + 10, y + 25, f"CPU {cpu}", size=12, color=stroke)

    def down(y1, y2, label):
        f.arrow(cx, y1, cx, y2, label, mono=True, side="right")

    # the key, read on CPU 0
    y = 20
    f.box(20, y, 70, h, T("キー", "key"), fill=HW, size=13)
    f.arrow(90, y + 20, 160, y + 20, "IRQ 1", mono=True)
    f.box(160, y, 110, h, "key_intr", fill=CPU0_BG, mono=True, size=13, stroke=CPU0)
    f.text(215, y + 60, T("CPU 0 の割り込みハンドラ", "CPU 0 interrupt handler"), size=12,
           anchor="middle", color=CPU0)
    f.arrow(270, y + 20, qx, y + 20, "ipsnd_dtq", mono=True)
    queue(y, "dtq 1")

    # dtq 3 is where the character moves from CPU 1 to CPU 0
    f.line([(40, 360), (560, 360)], arrow=False, color=NOTE, dash=True, sw=1)
    f.text(40, 352, "CPU 1", size=12, color=CPU1)
    f.text(40, 376, "CPU 0", size=12, color=CPU0)

    # the relay, top to bottom as on the screen
    rows = [(100, "Task 4", 1, T("キーを表示", "shows the key")),
            (260, "Task 2", 1, T("0.2 秒持って表示", "holds 0.2 s, shows")),
            (420, "Task 3", 0, T("0.2 秒持って表示", "holds 0.2 s, shows")),
            (580, "Task 1", 0, T("0.2 秒持って表示", "holds 0.2 s, shows"))]
    for i, (ty, name, cpu, note) in enumerate(rows):
        down(ty - 40, ty, "rcv_dtq")
        task(ty, name, cpu)
        f.text(tx - 14, ty + 25, note, size=12, anchor="end", color=NOTE)
        if i < 3:
            down(ty + h, ty + 80, "psnd_dtq")
            queue(ty + 80, f"dtq {i + 2}")

    # semaphore 1: the buckets
    sx, sy, sw_, sh = 610, 320, 140, 80
    f.box(sx, sy, sw_, sh, ["sem 1", T("バケツ 3 個", "3 buckets")], fill=HILITE, mono=[True, False],
          size=13, bold=True)
    f.line([(tx + tw + 55, 120), (sx + sw_ / 2, 120), (sx + sw_ / 2, sy)])
    f.text(sx + sw_ / 2 + 8, 150, "wai_sem", size=12, mono=True, color=NOTE)
    f.text(sx + sw_ / 2 + 8, 166, T("1 個取る", "takes one"), size=12, color=NOTE)
    f.line([(tx + tw + 55, 600), (sx + sw_ / 2, 600), (sx + sw_ / 2, sy + sh)])
    f.text(sx + sw_ / 2 + 8, 560, "sig_sem", size=12, mono=True, color=NOTE)
    f.text(sx + sw_ / 2 + 8, 576, T("1 個返す", "gives one back"), size=12, color=NOTE)
    return f


# ====================================================================== #
# 11-smp.md
# ====================================================================== #

@figure
def ap_start():
    """11-smp.md 3.1: CPU 0 wakes CPU 1."""
    f = Fig(900, 460)
    x0, x1 = 210, 560
    f.lifeline(x0, 20, 440, "CPU 0 (BSP)", CPU0_BG, CPU0)
    f.lifeline(x1, 20, 440, "CPU 1 (AP)", CPU1_BG, CPU1)
    f.bar(x0, 52, 440, CPU0)
    f.rect(x1 - 6, 120, 12, 80, fill=CPU1_BG, stroke=CPU1, rx=2)
    f.bar(x1, 200, 440, CPU1)
    f.text(x1 + 14, 84, T("(停止中)", "(halted)"), size=12, color=NOTE)
    f.text(x0 - 16, 76, "smp_start_ap()", size=13, mono=True, anchor="end")
    f.text(x0 - 16, 96, "cpu_num = 1", size=13, mono=True, anchor="end")
    f.arrow(x0 + 6, 120, x1 - 6, 120, "ICR ← INIT", mono=True)
    f.text(x1 + 14, 124, T("初期化されて STARTUP を待つ", "reset, waits for STARTUP"), size=12,
           color=NOTE)
    f.text(x0 - 16, 164, T("(待つ)", "(wait)"), size=12, anchor="end", color=NOTE)
    f.arrow(x0 + 6, 200, x1 - 6, 200, "ICR ← STARTUP, 3", mono=True)
    f.text(x1 + 14, 198, T("リアルモードで CS:IP = 0x0300:0000", "real mode, CS:IP = 0x0300:0000"),
           size=12)
    f.text(x1 + 14, 216, T("= 物理 0x3000 (start.s) から実行", "= runs from physical 0x3000 (start.s)"),
           size=12)
    f.text(x0 - 16, 244, T("(待つ)", "(wait)"), size=12, anchor="end", color=NOTE)
    f.arrow(x0 + 6, 280, x1 - 6, 280, "ICR ← STARTUP, 3", mono=True, dash=True)
    f.text((x0 + x1) / 2, 298, T("2 回目。1 回目で起きていれば無視される",
                                 "2nd time; ignored if the 1st one worked"),
           size=11, anchor="middle", color=NOTE)
    for i, (s, mono) in enumerate([(T("start.s: プロテクトモードへ", "start.s: to protected mode"), False),
                                   ("cpu_num == 1 → ap_entry", True),
                                   ("ESP = 0x770000", True), ("ap_main()", True)]):
        f.text(x1 + 14, 334 + i * 24, s, size=13, mono=mono)
    f.text(x0 - 16, 338, "run_first_task(0)", size=13, mono=True, anchor="end")
    return f


# ====================================================================== #
# 02-demo.md
# ====================================================================== #

@figure
def vga_cell():
    """02-demo.md 4.1: one VGA text cell."""
    f = Fig(700, 200)
    f.text(30, 30, T("セル (row, col) のアドレス = 0xB8000 + (row × 80 + col) × 2",
                     "address of cell (row, col) = 0xB8000 + (row × 80 + col) × 2"),
           size=14, mono=True)
    cw = 38
    x2 = f.fields(30, 80, cw, 50, [
        (4, T("背景色", "background"), "", KERNEL),
        (4, T("文字色", "foreground"), "", KERNEL),
        (8, T("文字コード (ASCII)", "character (ASCII)"), "", HILITE)],
        top=[(0.35, "15"), (3.65, "12"), (4.35, "11"), (7.65, "8"), (8.35, "7"), (15.65, "0")])
    f.hbrace(30, 30 + 8 * cw - 4, 136, T("属性 (アドレス + 1)", "attribute (address + 1)"))
    f.hbrace(30 + 8 * cw + 4, x2, 136, T("文字 (アドレス + 0)", "character (address + 0)"))
    return f


# ====================================================================== #
# README
# ====================================================================== #

@figure
def readme_boot():
    """README: the boot in one picture."""
    f = Fig(820, 10)
    x, w, h = 30, 250, 40
    seq = [("BIOS", HW, T("セクタ 0 を 0x7C00 に読み込む", "loads sector 0 at 0x7C00")),
           (T("ブートセクタ (boot.s)", "boot sector (boot.s)"), KERNEL,
            T("カーネルを 0x3000 に読み込む", "loads the kernel at 0x3000")),
           ("start.s", KERNEL, T("A20、GDT、プロテクトモード", "A20, GDT, protected mode")),
           ("main()  (CPU 0)", CPU0_BG, None)]
    y = 20
    for name, fill, note in seq:
        f.box(x, y, w, h, name, fill=fill, bold=True,
              stroke=CPU0 if fill == CPU0_BG else INK, sw=1.6 if fill == CPU0_BG else 1.2)
        if note:
            f.arrow(x + w / 2, y + h, x + w / 2, y + h + 40, note, side="right")
            y += h + 40
    my = y
    f.text(x + w / 2, my + h + 22, T("ページング、IDT、TSS、PIC、PIT、", "paging, IDT, TSS, PIC, PIT,"),
           size=12, anchor="middle", color=NOTE)
    f.text(x + w / 2, my + h + 40, T("Local APIC、Task 1 の生成", "Local APIC, create Task 1"),
           size=12, anchor="middle", color=NOTE)
    rx = 540
    f.arrow(x + w, my + h / 2, rx, my + h / 2, T("INIT / STARTUP で CPU 1 を起こす",
                                                 "wake CPU 1 with INIT / STARTUP"))
    f.box(rx, my, w, h, "CPU 1: start.s → ap_main()", fill=CPU1_BG, stroke=CPU1, bold=True, sw=1.6)
    f.text(rx + w / 2, my + h + 22, T("ページング、IDT、TSS、", "paging, IDT, TSS,"), size=12,
           anchor="middle", color=NOTE)
    f.text(rx + w / 2, my + h + 40, T("Task 2 の生成", "create Task 2"), size=12,
           anchor="middle", color=NOTE)
    fy = my + h + 84
    f.arrow(x + w / 2, my + h + 50, x + w / 2, fy)
    f.arrow(rx + w / 2, my + h + 50, rx + w / 2, fy)
    f.box(x, fy, rx + w - x, h, T("最初のタスクへ (RESTORE_ALL + iret で Ring 3 へ)",
                                  "to the first task (RESTORE_ALL + iret into ring 3)"),
          fill=USER, bold=True)
    f.h = int(fy + h + 20)
    return f


@figure
def readme_syscall():
    """README: a system call that switches tasks."""
    f = Fig(860, 470)
    f.lane(10, 10, 250, 450, T("ユーザータスク (Ring 3)", "user task (ring 3)"), True)
    f.lane(280, 10, 570, 450, T("カーネル (Ring 0)", "kernel (ring 0)"), False)
    m1, b1 = f.card(300, 130, 530, "intr_syscall", [
        ("SAVE_ALL", T("レジスタをタスクのカーネルスタックへ", "registers to the task's kernel stack")),
        ("kernel_lock()", ""),
        ("c_intr_syscall()", "→ syscall_dispatch() → sys_slp_tsk()")], codew=150)
    ux, uw = 30, 210
    iy = m1[0] - 16			# the int $0x99 box lines up with SAVE_ALL
    f.box(ux, iy - 104, uw, 32, "slp_tsk()", fill=USER, mono=True, size=13)
    f.arrow(ux + uw / 2, iy - 72, ux + uw / 2, iy - 52)
    f.box(ux, iy - 52, uw, 32, "call_kernel(TFN_SLP_TSK)", fill=USER, mono=True, size=12)
    f.arrow(ux + uw / 2, iy - 20, ux + uw / 2, iy)
    f.box(ux, iy, uw, 32, "int $0x99", fill=USER, mono=True, size=13)
    f.arrow(ux + uw, m1[0], 300, m1[0], T("ゲート", "gate"))
    f.arrow(565, b1, 565, b1 + 24)
    m2, b2 = f.card(300, b1 + 24, 530, "intr_return", [
        ("switch_task()", T("必要なら schedule() で別のタスクを選び、",
                            "if needed, schedule() picks another task")),
        ("", T("そのタスクのフレームを返す", "and returns that task's frame")),
        ("ESP = " + T("返ったフレーム", "the returned frame"), ""),
        ("kernel_unlock()", ""),
        ("RESTORE_ALL", ""),
        ("iret", "")], codew=150)
    f.box(ux, m2[5] - 24, uw, 48, [T("(別のタスクが)", "(another task)"),
                                   T("Ring 3 で再開", "resumes in ring 3")], fill=USER, size=13)
    f.arrow(300, m2[5], ux + uw, m2[5])
    return f


def main():
    global LANG
    for lang in ("jp", "en"):
        LANG = lang
        out = os.path.join(ROOT, "docs", "images", lang)
        os.makedirs(out, exist_ok=True)
        for fn in FIGURES:
            name = fn.__name__.replace("_", "-")
            with open(os.path.join(out, name + ".svg"), "w") as fp:
                fp.write(fn().svg())
    print(f"{len(FIGURES)} figures x 2 languages -> docs/images/{{jp,en}}/")


if __name__ == "__main__":
    main()
