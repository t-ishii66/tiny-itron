#!/usr/bin/env python3
# loc.py -- count source lines the way README.md / README-jp.md report them
#
#   tools/loc.py            the working tree (tracked and untracked files)
#   tools/loc.py v0.0.1     any git revision, read with `git show`
#
# Counted: *.c, *.h, *.s under i386/, kernel/, lib/, include/.
# "Code lines" drop comments (/* */ and // in C; /* */ and # in .s)
# and blank lines.  "All lines" is wc -l.

import re
import subprocess
import sys

DIRS = ["i386", "kernel", "lib", "include"]


def git(*args):
    return subprocess.check_output(["git"] + list(args)).decode()


def list_files(rev):
    if rev is None:
        out = git("ls-files", "-co", "--exclude-standard", *DIRS)
    else:
        out = git("ls-tree", "-r", "--name-only", rev, *DIRS)
    return [f for f in out.split() if re.search(r"\.[chs]$", f)]


def read(rev, path):
    if rev is None:
        with open(path, encoding="utf-8", errors="replace") as f:
            return f.read()
    return git("show", rev + ":" + path)


def code_lines(text, is_asm):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    line_comment = r"#.*" if is_asm else r"//.*"
    return sum(1 for line in text.split("\n")
               if re.sub(line_comment, "", line).strip())


def main():
    rev = sys.argv[1] if len(sys.argv) > 1 else None
    totals = {d: [0, 0, 0] for d in DIRS}	# files, all lines, code lines
    for path in list_files(rev):
        text = read(rev, path)
        t = totals[path.split("/")[0]]
        t[0] += 1
        t[1] += text.count("\n")
        t[2] += code_lines(text, path.endswith(".s"))

    print(f"{'':10}{'files':>7}{'all lines':>11}{'code lines':>12}")
    for d in DIRS:
        print(f"{d + '/':10}{totals[d][0]:7}{totals[d][1]:11,}{totals[d][2]:12,}")
    s = [sum(t[i] for t in totals.values()) for i in range(3)]
    print(f"{'total':10}{s[0]:7}{s[1]:11,}{s[2]:12,}")


main()
