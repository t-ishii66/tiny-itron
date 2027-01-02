#!/usr/bin/env python3
# xref.py -- write docs/jp/d-index.md: every function, global variable,
# structure, assembly label and linker symbol, where it is defined, and which
# chapters explain it.
#
#   tools/xref.py           rewrite docs/jp/d-index.md
#
# "Explained in" is the chapter whose code excerpt quotes the definition
# line (the same line as in the source, comments aside), with the section
# heading above that excerpt.  "Mentioned in" lists the other chapters that
# name the symbol in `backquotes`.  Run it again after changing the code or
# the docs; the index then cannot drift from either.

import glob
import os
import re

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
DOCS = os.path.join(ROOT, "docs", "jp")
OUT = os.path.join(DOCS, "d-index.md")

# Source files in the order of the reading guide (00-guide.md section 3).
SOURCES = [
    "i386/boot/boot.s", "i386/start.s", "i386/kernel.ld",
    "i386/main.c", "i386/x86.h", "i386/interrupt.c", "i386/interrupt.h",
    "i386/page.c", "i386/page.h", "i386/video.c", "i386/video.h",
    "i386/intr.s", "i386/proc.c", "i386/proc.h",
    "i386/smp.c", "i386/smp.h", "i386/keyboard.c",
    "include/itron.h", "include/exd.h", "kernel/kernel.h",
    "kernel/sched.c", "kernel/sys_tsk.c", "kernel/sys_sem.c",
    "kernel/sys_dtq.c", "kernel/syscall.c", "lib/lib.c", "kernel/user.c",
]

C_KEYWORDS = {"if", "for", "while", "switch", "return", "sizeof"}


def strip_comment(line):
    """The line without a trailing comment, as chk-style comparison needs."""
    line = re.sub(r"\s*/\*.*?\*/\s*$", "", line)
    line = re.sub(r"\s+#\s.*$", "", line)
    return line.rstrip()


def symbols_c(path, lines):
    """Functions (name at the start of a line, or `type name(` on one line)
    and file-scope variables of a .c file."""
    out = []
    depth = 0
    in_comment = False
    for i, raw in enumerate(lines, 1):
        line = raw
        if in_comment:
            if "*/" in line:
                in_comment = False
                line = line.split("*/", 1)[1]
            else:
                continue
        line = re.sub(r"/\*.*?\*/", "", line)
        if "/*" in line:
            in_comment = True
            line = line.split("/*", 1)[0]
        if depth == 0 and not line.startswith(("#", " ", "\t", "}", "{")) and line.strip():
            m = re.match(r"^(?:[\w\s\*]*?[\s\*])?(\w+)\s*\(", line)
            if m and m.group(1) not in C_KEYWORDS and not line.rstrip().endswith(";"):
                out.append((m.group(1), "関数", i, raw))
            else:
                # A file-scope variable: no "(" once __attribute__((...)) is
                # gone, and either ends the statement here or is an array
                # whose declaration goes on to the next line.
                decl = re.sub(r"__attribute__\(\(.*\)\)", "", line).rstrip()
                if "(" not in decl and not decl.startswith(("typedef", "extern", "struct", "}")):
                    m = re.match(r"^.*?(\w+)\s*((\[[^\]]*\])*)\s*(=.*|;)?$", decl)
                    if m and (decl.endswith(";") or m.group(2) or m.group(4)):
                        out.append((m.group(1), "変数", i, raw))
        depth += line.count("{") - line.count("}")
    return out


def symbols_types(lines):
    """Structures: `typedef struct ... {` ... `} NAME;` and `struct name {`."""
    out = []
    start = None
    for i, raw in enumerate(lines, 1):
        m = re.match(r"^struct (\w+) \{", raw)
        if m:
            out.append((m.group(1), "型", i, raw))
        elif raw.startswith("typedef struct") and raw.rstrip().endswith("{"):
            start = (i, raw)
        elif start:
            m = re.match(r"^\} (\w+);", raw)
            if m:
                # "typedef struct {" is the same line for every anonymous
                # structure, so those are found by their closing line.
                key = raw if start[1].strip() == "typedef struct {" else start[1]
                out.append((m.group(1), "型", start[0], key))
                start = None
    return out


def symbols_h(path, lines):
    """Structures, and inline helpers like inb/outb."""
    out = symbols_types(lines)
    for i, raw in enumerate(lines, 1):
        m = re.match(r"^static inline .*?(\w+)\s*\(", raw)
        if m:
            out.append((m.group(1), "関数", i, raw))
    return out


def symbols_s(path, lines):
    out = []
    for i, raw in enumerate(lines, 1):
        m = re.match(r"^\.macro\s+(\w+)", raw)
        if m:
            out.append((m.group(1), "マクロ", i, raw))
            continue
        m = re.match(r"^(\w+):", raw)
        if m:
            kind = "変数" if re.search(r":\s*\.(long|word|byte)", raw) else "ラベル"
            out.append((m.group(1), kind, i, raw))
    return out


def symbols_ld(path, lines):
    out = []
    for i, raw in enumerate(lines, 1):
        m = re.match(r"^\s*(__\w+)\s*=", raw)
        if m:
            out.append((m.group(1), "リンカシンボル", i, raw))
    return out


def slug(h):
    h = h.strip().lower()
    h = re.sub(r"[^\w\- ]", "", h)
    return h.replace(" ", "-")


def load_docs():
    """For each chapter: its number label, the code-block lines with the
    heading above them, and the whole text."""
    docs = {}
    for path in sorted(glob.glob(os.path.join(DOCS, "*.md"))):
        name = os.path.basename(path)
        if not re.match(r"^\d\d-", name) or name == "00-guide.md":
            continue
        text = open(path, encoding="utf-8").read()
        title = text.split("\n", 1)[0]
        num = re.match(r"# (\d+)\.", title).group(1)
        blocks = []
        heading = None
        in_code = False
        for line in text.split("\n"):
            if line.startswith("```"):
                in_code = not in_code
                continue
            if in_code:
                blocks.append((strip_comment(line), heading))
            else:
                m = re.match(r"^(#+)\s+(.*)", line)
                if m and len(m.group(1)) > 1:
                    heading = m.group(2)
        docs[name] = (num, blocks, text)
    return docs


def explained_in(docs, raw):
    key = strip_comment(raw)
    found = []
    for name, (num, blocks, _) in docs.items():
        for line, heading in blocks:
            if line == key and line:
                sec = re.match(r"^([\d.]+)\s", heading or "")
                label = num + (" §" + sec.group(1).rstrip(".") if sec else "")
                anchor = "#" + slug(heading) if heading else ""
                found.append(f"[{label}]({name}{anchor})")
                break
    return found


def mentioned_in(docs, sym, skip):
    out = []
    pat = re.compile(r"`[^`\n]*\b" + re.escape(sym) + r"\b[^`\n]*`")
    for name, (num, _, text) in docs.items():
        if name in skip:
            continue
        if pat.search(text):
            out.append(f"[{num}]({name})")
    return out


def main():
    docs = load_docs()
    rows = {}
    for src in SOURCES:
        path = os.path.join(ROOT, src)
        lines = open(path, encoding="utf-8").read().split("\n")
        if src.endswith(".c"):
            syms = sorted(symbols_types(lines) + symbols_c(src, lines), key=lambda r: r[2])
        elif src.endswith(".h"):
            syms = symbols_h(src, lines)
        elif src.endswith(".s"):
            syms = symbols_s(src, lines)
        else:
            syms = symbols_ld(src, lines)
        rows[src] = syms

    out = []
    w = out.append
    w("# 付録 D. 関数・変数の索引")
    w("")
    w("ソースにあるすべての関数・グローバル変数・構造体・アセンブリのラベル・リンカシンボルについて、")
    w("定義している場所と、説明している章をまとめる。ファイルの並びは [0 §3](00-guide.md#3-ファイルの地図) と同じである。")
    w("")
    w("- **説明**: その定義の行を引用して説明している章と節")
    w("- **触れている章**: 説明の章のほかに、名前を出している章")
    w("")
    w("この付録は `tools/xref.py` が生成する。手で書き換えず、コードやドキュメントを変えたら `python3 tools/xref.py` を実行する。")
    w("")
    total = 0
    for src in SOURCES:
        syms = rows[src]
        if not syms:
            continue
        w("---")
        w("")
        w(f"## {src}")
        w("")
        w("| 名前 | 種類 | 行 | 説明 | 触れている章 |")
        w("|---|---|---:|---|---|")
        for sym, kind, line, raw in syms:
            exp = explained_in(docs, raw)
            skip = {e.split("](")[1].split("#")[0].rstrip(")") for e in exp}
            men = mentioned_in(docs, sym, skip)
            w(f"| `{sym}` | {kind} | {line} | {', '.join(exp) or '—'} | {', '.join(men) or '—'} |")
            total += 1
        w("")
    w("---")
    w("")
    w("[← 付録 C. 数値と定数](c-constants.md) ・ [目次](00-guide.md)")
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    print(f"{total} symbols -> {os.path.relpath(OUT, ROOT)}")


if __name__ == "__main__":
    main()
