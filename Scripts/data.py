#!/usr/bin/env python3
"""Spieldaten ansehen und aendern, ohne in den JSON-Dateien zu suchen.

  data.py                                   alle Tabellen
  data.py Settings                          eine Tabelle, bei Settings mit Erklaerung
  data.py Settings Tiere                    nur Zeilen, die "Tiere" enthalten
  data.py Items Beef                        alle Werte eines Eintrags
  data.py Items --felder SpoilMinutes Food  bestimmte Spalten, nur wo etwas eingetragen ist
  data.py setze Items Beef SpoilMinutes 90  Wert aendern
  data.py setze Settings FoodMinutes 60     Einstellung aendern
"""
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "Content/OWG/Data"


def load(table):
    path = DATA / f"{table}.json"
    if not path.is_file():
        sys.exit(f"Tabelle {table} gibt es nicht. Vorhanden: {', '.join(sorted(p.stem for p in DATA.glob('*.json')))}")
    return path, json.loads(path.read_text("utf-8"))


def render(rows):
    return "[\n" + ",\n".join("\t" + json.dumps(row, ensure_ascii=False) for row in rows) + "\n]\n"


def show(table, args):
    _, rows = load(table)
    if args[:1] == ["--felder"]:
        for row in rows:
            values = {field: row.get(field) for field in args[1:]}
            if any(values.values()):
                print(f"{row['Name']:20} {row.get('DisplayName', ''):26} " + "  ".join(f"{k}={v}" for k, v in values.items()))
        return
    exact = [row for row in rows if args and row["Name"] == args[0]]
    if exact:
        for field, value in exact[0].items():
            print(f"{field:18} {value}")
        return
    for row in rows:
        line = f"{row['Name']:24} {row['Value']:<8g} {row['Info']}" if table == "Settings" else f"{row['Name']:24} {row.get('DisplayName', row.get('Description', ''))}"
        if not args or args[0].lower() in line.lower():
            print(line)


def change(table, name, field, text):
    path, rows = load(table)
    row = next((row for row in rows if row["Name"] == name), None)
    if row is None:
        sys.exit(f"{name} gibt es in {table} nicht.")
    if field not in row or field == "Name":
        sys.exit(f"Feld {field} gibt es nicht oder ist nicht aenderbar. Vorhanden: {', '.join(k for k in row if k != 'Name')}")
    old = row[field]
    if isinstance(old, str):
        value = text
    else:
        try:
            value = json.loads(text)
        except ValueError:
            sys.exit(f"'{text}' passt nicht. Bisheriger Wert: {json.dumps(old, ensure_ascii=False)}")
        if isinstance(old, float) and type(value) is int:
            value = float(value)
        if type(value) is not type(old):
            sys.exit(f"'{text}' hat die falsche Art. Bisheriger Wert: {json.dumps(old, ensure_ascii=False)}")
    before = path.read_text("utf-8")
    row[field] = value
    path.write_text(render(rows), "utf-8")
    check = subprocess.run([sys.executable, str(ROOT / "Scripts/validate-data.py")], capture_output=True, text=True)
    if check.returncode:
        path.write_text(before, "utf-8")
        sys.exit(f"Nicht geaendert, das wuerde nicht passen:\n{check.stdout.strip() or check.stderr.strip()}")
    print(f"{table}/{name}.{field}: {old} -> {value}")


def main(args):
    if not args or args[0] in ("-h", "--help"):
        print(__doc__)
        for path in sorted(DATA.glob("*.json")):
            print(f"  {path.stem:15} {len(json.loads(path.read_text('utf-8')))} Eintraege")
    elif args[0] == "setze":
        if len(args) == 4 and args[1] == "Settings":
            args.insert(3, "Value")
        if len(args) != 5:
            sys.exit("Aufruf: data.py setze TABELLE NAME FELD WERT")
        change(*args[1:])
    else:
        show(args[0], args[1:])


main(sys.argv[1:])
