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
#   1. Reproduces what the engine (xrGame/string_table.cpp + xrXMLParser.cpp) loads for a language: the
#      "files =" list of [string_table] in system.ltx, then every file of an optional [string_table_files]
#      section, with each '#include "text\<lang>\x.xml"' line (first column) replaced in place by that
#      file's content. Strings are stored in a map in that order, so when an id appears twice THE LAST ONE
#      WINS. Files on disk that are never reached are listed as information.
#   2. ERRORS (exit code 1): an id present in --src but not in --dst (missing); a string that is not
#      closed correctly; a loaded file with a BOM, bare LF, mixed line endings, bytes that are not
#      Windows-1251, or a wrong <?xml encoding?>; %c[...] colour tags, $placeholders, &entities;
#      %s/%d or literal "\n" counts that differ between the winning --src and --dst strings.
#   3. WARNINGS: ids present only in --dst (orphans); an id defined twice in one language with different
#      text (the later definition wins; identical repeats are only counted); em/en dashes and Cyrillic in
#      --dst text; a --dst text identical to the --src text that contains Cyrillic (left untranslated);
#      different digits between the two texts; banned names from the glossary file.
#   Ids listed in text_parity_ignore.txt (one per line, "#" comments) are dead strings and are skipped
#   everywhere; an entry written "cyr:<id>" only allows Cyrillic in that id's English text (names in
#   the credits, quoted keyboard letters, in-game markings).
#   text_parity_glossary.txt holds "banned = preferred" pairs, matched as whole words in --dst text.
import argparse
import os
import re
import sys
from collections import Counter, defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_CONFIG = os.path.normpath(os.path.join(HERE, "..", "..", "gamedata", "config"))

STRING_RE = re.compile(r'<string\s+id="([^"]+)"\s*>\s*<text>(.*?)</text>\s*</string>', re.S)
OPEN_RE = re.compile(r'<string\s+id="([^"]+)"')
INCLUDE_RE = re.compile(r'^#include[^\r\n]*', re.M)
TAG_RE = re.compile(r'%c\[[^\]]*\]')
PLACEHOLDER_RE = re.compile(r'\$\w+')
ENTITY_RE = re.compile(r'&#?\w+;')
FORMAT_RE = re.compile(r'%[sd]')
CYR_RE = re.compile('[Ѐ-ӿ]')
BS_N = chr(92) + "n"


def read_text(path):
    raw = open(path, "rb").read()
    return raw, raw.decode("cp1251", "replace")


def top_level_files(config, lang):
    """Names (without .xml) the engine loads first-level for lang, in order, plus errors."""
    errors = []
    _, text = read_text(os.path.join(config, "system.ltx"))
    names = []
    m = re.search(r"^\[string_table\]\s*$(.*?)(?=^\[)", text, re.S | re.M)
    fm = re.search(r"^\s*files\s*=\s*(.+?)\s*$", m.group(1), re.M) if m else None
    if not fm:
        errors.append("system.ltx: [string_table] files = line not found")
    else:
        names += [n.strip() for n in fm.group(1).split(",") if n.strip()]
    # optional section read by CStringTable::Init after the main list
    sm = re.search(r"^\[string_table_files\]\s*$(.*?)(?=^\[|\Z)", text, re.S | re.M)
    if sm:
        for line in sm.group(1).splitlines():
            line = line.split(";", 1)[0].strip()
            if line:
                names.append(re.split(r"[\s=]", line, 1)[0])
    return names, errors


def walk(config, path, out, visited, errors, depth=0):
    """Append (id, body, relfile) to out in engine order, expanding #include lines in place."""
    rel = os.path.relpath(path, config)
    if depth > 16:
        errors.append("%s: #include nesting too deep" % rel)
        return
    if not os.path.isfile(path):
        errors.append("%s: file listed or included but missing" % rel)
        return
    visited.add(os.path.normcase(os.path.abspath(path)))
    _, text = read_text(path)
    events = [(m.start(), "inc", m.group(0)) for m in INCLUDE_RE.finditer(text)]
    events += [(m.start(), "str", (m.group(1), m.group(2))) for m in STRING_RE.finditer(text)]
    for _, kind, data in sorted(events, key=lambda e: e[0]):
        if kind == "str":
            out.append((data[0], data[1], rel))
        else:
            parts = data.split('"')
            if len(parts) < 2:
                continue
            inc = parts[1].replace("\\", os.sep).replace("/", os.sep)
            walk(config, os.path.join(config, inc), out, visited, errors, depth + 1)


def read_strings(config, lang):
    names, errors = top_level_files(config, lang)
    out, visited = [], set()
    for n in names:
        walk(config, os.path.join(config, "text", lang, n + ".xml"), out, visited, errors)
    strings = {}                        # id -> (relfile, body) of the definition that wins
    dups = defaultdict(list)            # id -> [(relfile, body)] of earlier, overridden definitions
    for sid, body, rel in out:
        if sid in strings:
            dups[sid].append(strings[sid])
        strings[sid] = (rel, body)
    return strings, dups, visited, errors


def file_hygiene(path, config):
    raw, text = read_text(path)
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
    opens = len(OPEN_RE.findall(text))
    full = len(STRING_RE.findall(text))
    if opens != full:
        out.append("%s: %d <string> opener(s) but %d complete entries (unclosed or malformed string)" % (rel, opens, full))
    return out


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

    ignore, cyr_ok = set(), set()
    for entry in load_list(a.ignore):
        if entry.lower().startswith("cyr:"):
            cyr_ok.add(entry[4:].strip())     # Cyrillic is intended in the English text of this id
        else:
            ignore.add(entry)
    glossary = load_glossary(a.glossary)

    src, src_dups, src_files, e1 = read_strings(a.config, a.src)
    dst, dst_dups, dst_files, e2 = read_strings(a.config, a.dst)

    errors = defaultdict(list)
    warns = defaultdict(list)
    errors["load problems"] += e1 + e2
    for lang, files in ((a.src, src_files), (a.dst, dst_files)):
        for p in sorted(files):
            errors["file hygiene (%s)" % lang] += file_hygiene(p, a.config)

    missing = [k for k in src if k not in dst and k not in ignore]
    # "prefix*" in the ignore list: ids that exist in one language on purpose
    prefixes = tuple(e[:-1] for e in ignore if e.endswith("*"))
    orphans = [k for k in dst if k not in src and k not in ignore and not (prefixes and k.startswith(prefixes))]
    errors["missing in %s" % a.dst] += missing
    warns["only in %s (orphans)" % a.dst] += orphans

    for lang, strings, dups in ((a.dst, dst, dst_dups), (a.src, src, src_dups)):
        same = 0
        for k, earlier in dups.items():
            if k in ignore:
                continue
            for rel, body in earlier:
                if body == strings[k][1]:
                    same += 1
                else:
                    warns["conflicting duplicate in %s (last wins)" % lang].append(
                        "%s: wins from %s, overrides %s" % (k, strings[k][0], rel))
        if same:
            print("info: %d identical repeated definition(s) in %s (harmless)" % (same, lang))

    for k, (f, body) in dst.items():
        if k in ignore:
            continue
        if "—" in body or "–" in body or "\x96" in body or "\x97" in body:
            warns["em/en dash in %s" % a.dst].append("%s (%s)" % (k, f))
        if CYR_RE.search(body) and k not in cyr_ok:
            if k in src and body.strip() == src[k][1].strip():
                warns["left untranslated in %s" % a.dst].append("%s (%s)" % (k, f))
            else:
                warns["Cyrillic in %s" % a.dst].append("%s (%s)" % (k, f))
        for bad, good in glossary:
            # a literal \n glues its "n" to the next word, which would hide the name
            if re.search(r"(?<![\w'])%s(?![\w])" % re.escape(bad), body.replace("\\n", " ")):
                warns["glossary: %s -> %s" % (bad, good)].append("%s (%s)" % (k, f))
        if k in src:
            sb = src[k][1]
            if not sb.replace("\xa0", "").strip() and body.replace("\xa0", "").strip():
                # the Russian text is blank / a no-break space: the label is deliberately hidden in the layout
                warns["hidden in %s (blank) but visible in %s" % (a.src, a.dst)].append("%s (%s)" % (k, f))
            ts, td = tokens(sb), tokens(body)
            names = ("%c[..] colour tags", "$placeholders", "&entities;", "%s/%d formats", "literal \\n count")
            for name, x, y in zip(names, ts, td):
                if x != y:
                    errors["token mismatch: " + name].append("%s (%s): %s vs %s" % (
                        k, f, dict(x) if isinstance(x, Counter) else x, dict(y) if isinstance(y, Counter) else y))
            if sorted(re.findall(r"\d+", sb)) != sorted(re.findall(r"\d+", body)):
                warns["digits differ"].append("%s (%s)" % (k, f))

    print("%s -> %s: %d ids in %s (%d files reached), %d in %s (%d files reached), %d ignored dead ids"
          % (a.src, a.dst, len(src), a.src, len(src_files), len(dst), a.dst, len(dst_files), len(ignore)))
    on_disk = set(os.path.normcase(os.path.abspath(os.path.join(a.config, "text", a.dst, f)))
                  for f in os.listdir(os.path.join(a.config, "text", a.dst)) if f.lower().endswith(".xml"))
    unloaded = on_disk - dst_files
    if unloaded:
        print("info: %d %s file(s) are on disk but never loaded: %s" % (len(unloaded), a.dst, ", ".join(sorted(os.path.basename(p) for p in unloaded))))

    def show(groups, tag):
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

    ne = show(errors, "ERROR")
    nw = show(warns, "WARN ")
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
