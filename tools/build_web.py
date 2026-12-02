"""Builds web/RUSHHOUR.EXE (the file the browser version runs) from src/.

emu8086 has no command-line compiler, so this script
  1. joins src/RUSHHOUR.asm and the .inc files it includes into one text,
  2. converts that emu8086 / MASM-style source into FASM syntax,
  3. assembles it with the FASM.EXE that is installed together with emu8086.
The game code itself is not changed.

Usage (from the project folder):
    python tools/build_web.py [path\\to\\FASM.EXE]
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src", "RUSHHOUR.asm")
OUT_DIR = os.path.join(ROOT, "web")
TMP = os.path.join(OUT_DIR, "_build_fasm.asm")
EXE = os.path.join(OUT_DIR, "RUSHHOUR.EXE")
FASM = sys.argv[1] if len(sys.argv) > 1 else r"C:\emu8086\fasm\FASM.EXE"


def split_comment(line):
    quote = None
    for i, ch in enumerate(line):
        if quote:
            if ch == quote:
                quote = None
        elif ch in "\"'":
            quote = ch
        elif ch == ";":
            return line[:i], line[i:]
    return line, ""


def split_operands(text):
    out, cur, quote = [], "", None
    for ch in text:
        if quote:
            cur += ch
            if ch == quote:
                quote = None
        elif ch in "\"'":
            quote = ch
            cur += ch
        elif ch == ",":
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def load_source(path):
    """the main file with every 'include xxx.inc' replaced by that file"""
    lines = []
    for line in open(path, encoding="latin-1").read().splitlines():
        m = re.match(r"^\s*include\s+'?([\w.]+)'?\s*$", line, re.I)
        if m:
            lines += load_source(os.path.join(os.path.dirname(path), m.group(1)))
        else:
            lines.append(line)
    return lines


def main():
    lines = load_source(SRC)

    # names declared in the data segment become [memory] operands in FASM
    variables, in_data = set(), False
    for raw in lines:
        s = split_comment(raw)[0].strip().lower()
        if s in (".data", ".code"):
            in_data = s == ".data"
            continue
        m = re.match(r"^([a-z_]\w*)\s+(db|dw)\b", s)
        if in_data and m:
            variables.add(m.group(1))

    def operand(op):
        o = op.strip()
        if o.lower().startswith("offset "):
            return o[7:].strip()
        m = re.match(r"^(byte|word)\s+ptr\s+(.*)$", o, re.I)
        if m:
            return m.group(1).lower() + " " + operand(m.group(2))
        m = re.match(r"^(es|ds|cs|ss):\[(.+)\]$", o, re.I)
        if m:
            return f"[{m.group(1)}:{m.group(2)}]"
        m = re.match(r"^([A-Za-z_]\w*)\[(.+)\]$", o)
        if m and m.group(1).lower() in variables:
            inner = m.group(2)
            return f"[{m.group(1)}{'' if inner[0] in '+-' else '+'}{inner}]"
        if re.fullmatch(r"[A-Za-z_]\w*", o) and o.lower() in variables:
            return f"[{o}]"
        if o.lower() == "@data":
            return "data_seg"
        return o

    out = ["format MZ", "entry code_seg:main", "stack 200h", ""]
    section = None
    for raw in lines:
        code, comment = split_comment(raw)
        s = code.strip()
        low = s.lower()
        if not s:
            out.append(comment)
        elif low.startswith((".model", ".stack")) or re.match(r"^end\b", low):
            continue
        elif low in (".data", ".code"):
            section = low[1:]
            out.append(f"segment {section}_seg")
        elif re.match(r"^\w+\s+proc\b", low):
            out.append(s.split()[0] + ":")
        elif re.match(r"^\w+\s+endp\b", low):
            continue
        elif section == "data" or re.match(r"^\w+\s+equ\b", low):
            out.append("    " + re.sub(r"(\d+)\s+dup\s*\(", r"\1 dup (", s))
        else:
            label = ""
            m = re.match(r"^([A-Za-z_]\w*)\s*:\s*(.*)$", s)
            if m:
                label, s = m.group(1) + ":", m.group(2)
            if s:
                parts = s.split(None, 1)
                if len(parts) > 1 and parts[0].lower() != "rep":
                    s = parts[0] + " " + ", ".join(operand(x) for x in split_operands(parts[1]))
            out.append((label + " " + s).strip() if label else "    " + s)

    os.makedirs(OUT_DIR, exist_ok=True)
    with open(TMP, "w", encoding="latin-1", newline="\r\n") as f:
        f.write("\n".join(out) + "\n")
    try:
        subprocess.run([FASM, TMP, EXE], check=True)
    finally:
        os.remove(TMP)
    print("built", EXE, os.path.getsize(EXE), "bytes")


if __name__ == "__main__":
    main()
