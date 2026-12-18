#!/usr/bin/env python3
"""Checks the translation tables against the strings used in the program.

  python tools/check_i18n.py              report missing / unused / mismatched entries for every language
  python tools/check_i18n.py --skeleton fr   print the missing entries of src/i18n/lang_fr.cpp, ready to paste

Strings are found as TR("..."), N_("...") and {{...}} (web pages) in src/.  A translation must keep the same
printf placeholders (%d %s %u %%, in the same order) and the same number of \\n line breaks.
"""
import glob, re, sys

STR = r'"((?:[^"\\\n]|\\.)*)"'
USED = [re.compile(r'\bTR\(\s*' + STR + r'\s*\)'), re.compile(r'\bN_\(\s*' + STR + r'\s*\)'), re.compile(r'\{\{([^{}]+)\}\}')]
ENTRY = re.compile(r'\{\s*' + STR + r'\s*,\s*' + STR + r'\s*\}')
PLACE = re.compile(r'%[-+ 0#]*\d*(?:\.\d+)?[a-zA-Z%]')


def used():
    found = {}
    for path in glob.glob('src/**/*.cpp', recursive=True) + glob.glob('src/**/*.h', recursive=True):
        if '/i18n/' in path.replace('\\', '/'):
            continue
        text = open(path, encoding='utf8').read()
        for rx in USED:
            for m in rx.finditer(text):
                found.setdefault(m.group(1), path)
    return found


def table(path):
    text = open(path, encoding='utf8').read()
    return {m.group(1): m.group(2) for m in ENTRY.finditer(text)}


def main():
    langs = sorted(p for p in glob.glob('src/i18n/lang_*.cpp') if not p.endswith('lang_en.cpp'))
    keys = used()
    skeleton = sys.argv[2] if len(sys.argv) > 2 and sys.argv[1] == '--skeleton' else None
    bad = 0
    for path in langs:
        code = re.search(r'lang_(\w+)\.cpp', path).group(1)
        if skeleton and code != skeleton:
            continue
        have = table(path)
        missing = [k for k in keys if k not in have or not have[k]]
        if skeleton:
            for k in missing:
                print('    {"%s", ""},' % k)
            continue
        print('== %s: %d strings, %d missing, %d unused' % (code, len(keys), len(missing), len([k for k in have if k not in keys])))
        for k in missing:
            print('   missing:', k, '  (%s)' % keys[k])
        for k in have:
            if k not in keys:
                print('   unused: ', k)
        for k, v in have.items():
            if v and (PLACE.findall(k) != PLACE.findall(v) or k.count('\\n') != v.count('\\n')):
                print('   MISMATCH placeholders/line breaks:', k, '->', v)
                bad += 1
        bad += len(missing)
    return 1 if bad else 0


sys.exit(main())
