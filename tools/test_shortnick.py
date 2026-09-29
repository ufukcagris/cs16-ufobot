#!/usr/bin/env python3
"""Self-check for BotChatManager::shortNick: compiles the function out of src/chatlib.cpp with a few cases.
usage: python3 tools/test_shortnick.py   (exit 0 = all ok)"""
import os, subprocess, sys, tempfile
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = open(os.path.join(root, "src/chatlib.cpp")).read()
body = src[src.index("String BotChatManager::shortNick"):src.index("void BotChatManager::humanizePlayerName")]
body = body.replace("String BotChatManager::shortNick", "static String shortNick")
code = "#include <crlib/crlib.h>\n#include <string.h>\n#include <ctype.h>\n#include <stdio.h>\nusing namespace cr;\n" + body + 'int main () {\n   struct { const char *in, *out; } t[] = {\n      { "_-_aZrail_-_", "azrail" }, { "-=AsKeR=-", "asker" }, { "[KFE]Tetikci", "tetikci" },\n      { "xXKurtXx", "kurt" }, { "KeyboardWarrior", "keyboardwarrior" }, { "^1Red^7Dog", "reddog" },\n      { "[TR]", "tr" }, { "Dark.Knight", "dark knight" }, { "agranduc", "agranduc" }, { "(1)Player", "player" },\n      { "Çılgın_Türk", "Çılgın türk" },\n   };\n   int bad = 0;\n   for (auto &c : t) {\n      auto r = shortNick (c.in);\n      printf ("%-18s -> %-16s %s\\n", c.in, r.chars (), r == c.out ? "ok" : "FAIL");\n      bad += r != c.out;\n   }\n   return bad;\n}\n'
with tempfile.TemporaryDirectory() as d:
    cpp, exe = os.path.join(d, "t.cpp"), os.path.join(d, "t")
    open(cpp, "w").write(code)
    subprocess.check_call(["clang++", "-std=c++17", "-w", "-I", os.path.join(root, "ext/crlib"), cpp, "-o", exe])
    sys.exit(subprocess.call([exe]))
