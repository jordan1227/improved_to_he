# NLC: find Cyrillic text literals in Lua scripts that bypass the string tables.
#
# Usage:
#   python -I engine\nlc_tools\scan_script_literals.py                 # summary per file + likely player-visible literals
#   python -I engine\nlc_tools\scan_script_literals.py --all            # also list literals in debug calls and other code
#   python -I engine\nlc_tools\scan_script_literals.py --md report.md   # write every finding as a markdown table
#   options: --scripts <gamedata\scripts>
#
# A Russian literal handed to a display function is shown unchanged in the English game. The scanner
# reads every *.script file (Windows-1251), drops comments, walks the string literals ("..", '..', [[..]])
# and keeps those that contain Cyrillic. Each one is classified from the call or assignment in front of it:
#   display    send_tip, news and message calls, SetText and similar, "text"/"title"/"caption" fields,
#              translate_string (a raw Russian text passed to the string table finds no id and is
#              returned as it is)
#   debug      log*, printf, Msg, print, console commands: never shown to the player
#   other      comparisons, level and character names used as keys, table entries: usually code
#              identifiers and not translatable, but review them when they feed a display call later.
# It is a static heuristic: it cannot see a literal that reaches the screen through a variable.
import argparse
import os
import re
import sys
from collections import Counter, defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_SCRIPTS = os.path.normpath(os.path.join(HERE, "..", "..", "gamedata", "scripts"))
CYR = re.compile("[\u0400-\u04ff]")
DISPLAY = re.compile(r"(send_tip|send_news|add_news|news_manager|SetText|set_text|SetTextST|AddText|"
                     r"SetHint|SetTitle|SetCaption|translate_string|add_new_lc|show_message|message_box|"
                     r"ShowMessage|SetWindowName|ChangeToolTip|SetStaticText|msg_box|add_item|AddItem)\b")
DISPLAY_KEY = re.compile(r"\b(text|title|caption|hint|label|msg|message|desc|descr|description|name_text)\s*=\s*$", re.I)
DEBUG = re.compile(r"\b(log\d?|printf|Msg|print|console|execute|get_console|error_log|assert|dbg\w*|debug\w*)\b", re.I)


def lex(src):
    """Yield (line, literal_text, text_before_literal_on_that_line_and_previous) for each string literal."""
    i, n, line = 0, len(src), 1
    out = []
    while i < n:
        c = src[i]
        if c == "\n":
            line += 1
            i += 1
        elif src.startswith("--", i):
            m = re.match(r"--\[(=*)\[", src[i:])
            if m:
                close = "]" + m.group(1) + "]"
                j = src.find(close, i + len(m.group(0)))
                j = n if j < 0 else j + len(close)
                line += src.count("\n", i, j)
                i = j
            else:
                j = src.find("\n", i)
                i = n if j < 0 else j
        elif c in "\"'":
            q, j, start_line = c, i + 1, line
            while j < n and src[j] != q and src[j] != "\n":
                j += 2 if src[j] == "\\" else 1
            out.append((start_line, src[i + 1:j], src[max(0, i - 160):i]))
            i = j + 1
        elif c == "[":
            m = re.match(r"\[(=*)\[", src[i:])
            if m:
                close = "]" + m.group(1) + "]"
                j = src.find(close, i + len(m.group(0)))
                j = n if j < 0 else j
                out.append((line, src[i + len(m.group(0)):j], src[max(0, i - 160):i]))
                line += src.count("\n", i, j)
                i = j + len(close)
            else:
                i += 1
        else:
            i += 1
    return out


def classify(before):
    tail = before.split("\n")[-1] if before.split("\n")[-1].strip() else before
    window = before[-120:]
    if DEBUG.search(window.split("\n")[-1]) and not DISPLAY.search(window.split("\n")[-1]):
        return "debug"
    if DISPLAY.search(window) or DISPLAY_KEY.search(before.rstrip()[-40:] + " "):
        return "display"
    return "other"


def callee(before):
    m = re.search(r"([\w\.:]+)\s*\(\s*(?:[^()]*,\s*)?$", before[-120:])
    if m:
        return m.group(1)
    m = re.search(r"([\w\.\[\]\"']+)\s*=\s*$", before[-60:])
    return m.group(1) if m else ""


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--scripts", default=DEFAULT_SCRIPTS)
    ap.add_argument("--all", action="store_true", help="list debug and other findings too")
    ap.add_argument("--md", metavar="FILE", help="write the findings as a markdown table")
    ap.add_argument("--md-class", choices=("display", "debug", "other"), help="only this class in the --md table")
    a = ap.parse_args()

    found = []   # (cls, relfile, line, callee, text)
    for root, _, files in os.walk(a.scripts):
        for fn in sorted(files):
            if not fn.endswith(".script"):
                continue
            p = os.path.join(root, fn)
            src = open(p, "rb").read().decode("cp1251", "replace").replace("\r\n", "\n")
            rel = os.path.relpath(p, a.scripts)
            for line, text, before in lex(src):
                if CYR.search(text):
                    found.append((classify(before), rel, line, callee(before), text))

    by_cls = Counter(f[0] for f in found)
    print("scripts: %s; %d Cyrillic literals: display %d, debug %d, other %d"
          % (a.scripts, len(found), by_cls["display"], by_cls["debug"], by_cls["other"]))
    per_file = defaultdict(Counter)
    for f in found:
        per_file[f[1]][f[0]] += 1
    print("\ndisplay literals per file:")
    for rel, c in sorted(per_file.items(), key=lambda kv: -kv[1]["display"]):
        if c["display"]:
            print("  %-46s %d" % (rel, c["display"]))
    for cls in ("display",) + (("debug", "other") if a.all else ()):
        print("\n== %s ==" % cls)
        for c, rel, line, fn, text in found:
            if c == cls:
                print("%s:%d  %s(...)  %r" % (rel, line, fn or "?", text[:110]))
    if a.md:
        with open(a.md, "w", encoding="utf-8", newline="\n") as f:
            f.write("# Cyrillic literals in scripts\n\n| Class | File:line | Call/target | Text |\n| --- | --- | --- | --- |\n")
            for c, rel, line, fn, text in found:
                if a.md_class and c != a.md_class:
                    continue
                f.write("| %s | %s:%d | `%s` | %s |\n" % (c, rel, line, fn, text[:160].replace("|", "\\|").replace("\n", " ")))
        print("wrote", a.md)


if __name__ == "__main__":
    main()
