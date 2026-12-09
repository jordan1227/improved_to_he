# NLC: check that the English string tables are complete and well-formed against the Russian ones.
#
# Usage:
#   python -I engine\nlc_tools\check_text_parity.py                 # summary
#   python -I engine\nlc_tools\check_text_parity.py --details 20     # also list up to 20 ids per problem class
#   python -I engine\nlc_tools\check_text_parity.py --md missing.md   # translator handoff table of missing ids
#   python -I engine\nlc_tools\check_text_parity.py --strict          # warnings fail too (exit 1)
#   options: --config <gamedata\config> --src rus --dst eng --ignore <file> --glossary <file>
#
# What it does (Python 3 standard library only; text files are Windows-1251, so it never uses an XML parser:
# several string tables have no root element and rely on the engine's lenient loader):
#   1. Works out which files the engine really loads for each language: the "files =" list of
#      [string_table] in system.ltx plus every '#include "text\<lang>\x.xml"' reachable from them.
#      Files that exist on disk but are never loaded are only listed as information.
#   2. Reads every <string id="..."><text>...</text></string> of the loaded files.
#   3. ERRORS (exit code 1): an id present in --src but not in --dst (missing); a string that is not
#      closed correctly; a loaded file with a BOM, bare LF, mixed line endings, bytes that are not
#      Windows-1251, or a wrong <?xml encoding?>; %c[...] colour tags, $placeholders, &entities;
#      %s/%d or literal "\n" counts that differ between the two languages.
#   4. WARNINGS: ids present only in --dst (orphans); an id defined twice in one language (the engine
#      keeps one of them; which one wins depends on load order); em/en dashes and Cyrillic in --dst
#      text; a --dst text identical to the --src text that contains Cyrillic (left untranslated);
#      different digits between the two texts; banned names from the glossary file.
#   Ids listed in text_parity_ignore.txt (one per line, "#" comments) are dead strings and are skipped
#   everywhere. text_parity_glossary.txt holds "banned = preferred" pairs, matched as whole words in
#   --dst text.
import argparse
import os
import re
import sys
from collections import Counter, defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_CONFIG = os.path.normpath(os.path.join(HERE, "..", "..", "gamedata", "config"))

STRING_RE = re.compile(r'<string\s+id="([^"]+)"\s*>\s*<text>(.*?)</text>\s*</string>', re.S)
OPEN_RE = re.compile(r'<string\s+id="([^"]+)"')
INCLUDE_RE = re.compile(r'^\s*#include\s+"([^"]+)"', re.M)
TAG_RE = re.compile(r'%c\[[^\]]*\]')
PLACEHOLDER_RE = re.compile(r'\$\w+')
ENTITY_RE = re.compile(r'&#?\w+;')
FORMAT_RE = re.compile(r'%[sd]')
CYR_RE = re.compile('[Ѐ-ӿ]')
BS_N = chr(92) + "n"


def read_text(path):
    raw = open(path, "rb").read()
    return raw, raw.decode("cp1251", "replace")


def loaded_files(config, lang):
    """Return (ordered list of file paths the engine loads for lang, error list)."""
    errors = []
    sysltx = os.path.join(config, "system.ltx")
    _, text = read_text(sysltx)
    m = re.search(r"^\[string_table\]\s*$(.*?)(?=^\[)", text, re.S | re.M)
    if not m:
        errors.append("system.ltx: [string_table] section not found")
        return [], errors
    body = m.group(1)
    fm = re.search(r"^\s*files\s*=\s*(.+?)\s*$", body, re.M)
    if not fm:
        errors.append("system.ltx: [string_table] has no files = line")
        return [], errors
    names = [n.strip() for n in fm.group(1).split(",") if n.strip()]
    text_dir = os.path.join(config, "text", lang)
    order, seen = [], set()

    def add(path):
        key = os.path.normcase(os.path.abspath(path))
        if key in seen:
            return
        seen.add(key)
        if not os.path.isfile(path):
            errors.append("%s: file listed or included but missing" % os.path.relpath(path, config))
            return
        order.append(path)
        _, t = read_text(path)
        for inc in INCLUDE_RE.findall(t):
            inc = inc.replace("\\", os.sep).replace("/", os.sep)
            parts = inc.split(os.sep)
            # text\<lang>\x.xml -> keep the language being checked
            if len(parts) >= 3 and parts[0].lower() == "text":
                parts[1] = lang
            add(os.path.join(config, *parts))

    for n in names:
        add(os.path.join(text_dir, n + ".xml"))
    return order, errors


def file_hygiene(path, raw, text, config):
    out = []
    rel = os.path.relpath(path, config)
    if raw[:3] == b"\xef\xbb\xbf":
        out.append("%s: has a UTF-8 BOM" % rel)
    try:
        raw.decode("cp1251")
    except UnicodeDecodeError as e:
        out.append("%s: not valid Windows-1251 (%s)" % (rel, e))
    crlf = raw.count(b"\r\n")
    lf = raw.count(b"\n")
    if lf != crlf:
        out.append("%s: %d bare LF line ending(s) (file has %d CRLF)" % (rel, lf - crlf, crlf))
    head = raw[:200].decode("latin-1")
    if head.lstrip().startswith("<?xml") and "windows-1251" not in head.lower():
        out.append("%s: <?xml?> declaration is not windows-1251" % rel)
    # every <string opener must be matched by a complete entry
    opens = len(OPEN_RE.findall(text))
    full = len(STRING_RE.findall(text))
    if opens != full:
        out.append("%s: %d <string> opener(s) but %d complete entries (unclosed or malformed string)" % (rel, opens, full))
    return out


def read_strings(files, config):
    strings = {}          # id -> (relfile, text)
    dups = defaultdict(list)
    hygiene = []
    for path in files:
        raw, text = read_text(path)
        hygiene += file_hygiene(path, raw, text, config)
        rel = os.path.relpath(path, config)
        for m in STRING_RE.finditer(text):
            sid, body = m.group(1), m.group(2)
            if sid in strings:
                dups[sid].append(rel)
                continue
            strings[sid] = (rel, body)
    return strings, dups, hygiene


def load_list(path):
    out = []
    if path and os.path.isfile(path):
        for line in open(path, "rb").read().decode("cp1251", "replace").splitlines():
            line = line.split("#", 1)[0].strip()
            if line:
                out.append(line)
    return out


def load_glossary(path):
    pairs = []
    for line in load_list(path):
        if "=" in line:
            bad, good = [x.strip() for x in line.split("=", 1)]
            if bad:
                pairs.append((bad, good))
    return pairs


def tokens(s):
    return (Counter(TAG_RE.findall(s)), Counter(PLACEHOLDER_RE.findall(s)), Counter(ENTITY_RE.findall(s)),
            Counter(FORMAT_RE.findall(s)), s.count(BS_N))


def main():
    # Windows consoles default to a legacy code page; ids and Russian excerpts must not crash the report.
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--config", default=DEFAULT_CONFIG)
    ap.add_argument("--src", default="rus")
    ap.add_argument("--dst", default="eng")
    ap.add_argument("--ignore", default=os.path.join(HERE, "text_parity_ignore.txt"))
    ap.add_argument("--glossary", default=os.path.join(HERE, "text_parity_glossary.txt"))
    ap.add_argument("--details", type=int, default=0, metavar="N", help="list up to N ids per problem class")
    ap.add_argument("--md", metavar="FILE", help="write the missing ids as a markdown handoff table")
    ap.add_argument("--strict", action="store_true", help="exit 1 on warnings as well")
    a = ap.parse_args()

    ignore = set(load_list(a.ignore))
    glossary = load_glossary(a.glossary)

    src_files, e1 = loaded_files(a.config, a.src)
    dst_files, e2 = loaded_files(a.config, a.dst)
    src, src_dups, src_hyg = read_strings(src_files, a.config)
    dst, dst_dups, dst_hyg = read_strings(dst_files, a.config)

    errors = defaultdict(list)
    warns = defaultdict(list)
    errors["load problems"] += e1 + e2
    errors["file hygiene (%s)" % a.src] += src_hyg
    errors["file hygiene (%s)" % a.dst] += dst_hyg

    missing = [k for k in src if k not in dst and k not in ignore]
    orphans = [k for k in dst if k not in src and k not in ignore]
    errors["missing in %s" % a.dst] += missing
    warns["only in %s (orphans)" % a.dst] += orphans
    warns["defined twice in %s" % a.dst] += ["%s (%s, also %s)" % (k, dst[k][0], ", ".join(v)) for k, v in dst_dups.items() if k not in ignore]
    warns["defined twice in %s" % a.src] += ["%s (%s, also %s)" % (k, src[k][0], ", ".join(v)) for k, v in src_dups.items() if k not in ignore]

    for k, (f, body) in dst.items():
        if k in ignore:
            continue
        if "—" in body or "–" in body or "\x96" in body or "\x97" in body:
            warns["em/en dash in %s" % a.dst].append("%s (%s)" % (k, f))
        if CYR_RE.search(body):
            if k in src and body.strip() == src[k][1].strip():
                warns["left untranslated in %s" % a.dst].append("%s (%s)" % (k, f))
            else:
                warns["Cyrillic in %s" % a.dst].append("%s (%s)" % (k, f))
        for bad, good in glossary:
            if re.search(r"(?<![\w'])%s(?![\w])" % re.escape(bad), body):
                warns["glossary: %s -> %s" % (bad, good)].append("%s (%s)" % (k, f))
        if k in src:
            sb = src[k][1]
            ts, td = tokens(sb), tokens(body)
            names = ("%c[..] colour tags", "$placeholders", "&entities;", "%s/%d formats", "literal \\n count")
            for name, x, y in zip(names, ts, td):
                if x != y:
                    errors["token mismatch: " + name].append("%s (%s): %s vs %s" % (k, f, dict(x) if isinstance(x, Counter) else x, dict(y) if isinstance(y, Counter) else y))
            if sorted(re.findall(r"\d+", sb)) != sorted(re.findall(r"\d+", body)):
                warns["digits differ"].append("%s (%s)" % (k, f))

    print("%s -> %s: %d ids in %s (%d files loaded), %d in %s (%d files loaded), %d ignored dead ids"
          % (a.src, a.dst, len(src), a.src, len(src_files), len(dst), a.dst, len(dst_files), len(ignore)))
    on_disk = set(os.path.normcase(os.path.abspath(os.path.join(a.config, "text", a.dst, f)))
                  for f in os.listdir(os.path.join(a.config, "text", a.dst)) if f.lower().endswith(".xml"))
    unloaded = on_disk - set(os.path.normcase(os.path.abspath(p)) for p in dst_files)
    if unloaded:
        print("info: %d %s file(s) are on disk but never loaded: %s" % (len(unloaded), a.dst, ", ".join(sorted(os.path.basename(p) for p in unloaded))))

    def show(title, groups, tag):
        n = 0
        for name, items in groups.items():
            if not items:
                continue
            n += len(items)
            print("%s  %-44s %d" % (tag, name, len(items)))
            for it in items[: a.details]:
                print("        " + it)
            if a.details and len(items) > a.details:
                print("        ... %d more" % (len(items) - a.details))
        return n

    ne = show("errors", errors, "ERROR")
    nw = show("warnings", warns, "WARN ")
    if missing:
        byfile = Counter(src[k][0] for k in missing)
        print("missing ids by %s file: %s" % (a.src, ", ".join("%s %d" % (f, n) for f, n in byfile.most_common())))
    if a.md:
        with open(a.md, "w", encoding="utf-8", newline="\n") as f:
            f.write("# Missing %s strings (%s -> %s)\n\n| ID | %s source | %s | File |\n| --- | --- | --- | --- |\n"
                    % (a.dst, a.src, a.dst, a.src.upper(), a.dst.upper()))
            for k in missing:
                body = src[k][1].replace("\r\n", "\\n").replace("|", "\\|")
                f.write("| `%s` | %s |  | %s |\n" % (k, body, src[k][0]))
        print("wrote %s (%d ids)" % (a.md, len(missing)))
    print("result: %d error(s), %d warning(s)" % (ne, nw))
    return 1 if ne or (a.strict and nw) else 0


if __name__ == "__main__":
    sys.exit(main())
