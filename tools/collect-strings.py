#!/usr/bin/env python3
# RiffForge - collect the on-screen text for translators (2.4.6, Language.h).
# Writes Languages/template.txt in JUCE's translation format: copy it to riffforge_<code>.txt,
# set "language:" and "countries:", and put the translation on the right of each line.
# Run from the repository root: python3 tools/collect-strings.py
import pathlib, re

lit = r'"((?:[^"\\\n]|\\.)*)"'
patterns = [
    re.compile(r'TRANS\s*\(\s*' + lit + r'\s*\)'),
    re.compile(r'engraving\s*\([^;]*?,\s*' + lit),                 # engraved labels (translated when drawn)
    re.compile(r'\bcard\s*\(\s*\w+\s*,\s*' + lit),                 # LOOK card titles
    re.compile(r'\brow\s*\(\s*' + lit + r'\s*,'),                  # LOOK headings
    re.compile(r'cards\.push_back\s*\(\s*\{\s*[^,]+,\s*' + lit),   # Settings card titles
]
lists = [re.compile(r'tabNames\s*\{([^}]*)\}'), re.compile(r'Choice\s*\(\s*\{([^}]*)\}'), re.compile(r'\w+\s*\(\s*\{([^}]*)\}\s*,\s*[^,]+,\s*\d+\s*\)')]
found = []
for f in sorted(pathlib.Path("Source").glob("*.[ch]*")):
    text = f.read_text(encoding="utf-8", errors="replace")
    for p in patterns:
        for m in p.finditer(text):
            found.append(m.group(1))
    for p in lists:
        for m in p.finditer(text):
            found += re.findall(lit, m.group(1))
seen, out = set(), []
for s in found:
    if s and s not in seen and re.search(r'[A-Za-z]', s):
        seen.add(s); out.append(s)
lines = ["// RiffForge translation template (made by tools/collect-strings.py; don't edit this file, copy it).",
         "// Save your copy as riffforge_<code>.txt (riffforge_de.txt) in the Languages folder, set the two lines",
         "// below, and replace the text on the right of each line. Lines you leave as they are stay in English.",
         "// Words in capitals like N, BAR and BARS are filled in by RiffForge: keep them in your translation.",
         "", "language: English", "countries: en", ""]
lines += ['"%s" = "%s"' % (s, s) for s in out]
pathlib.Path("Languages").mkdir(exist_ok=True)
pathlib.Path("Languages/template.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
print(len(out), "strings")
