#!/usr/bin/env python3
"""Prueft Content/OWG/Data/*.json: Felder passend zu den C++-Structs, IDs eindeutig, Verweise gueltig."""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STRUCTS = {"Biomes": "FOWGBiomeRow", "Items": "FOWGItemRow", "Animals": "FOWGAnimalRow",
           "Epochs": "FOWGEpochRow", "ResourceNodes": "FOWGResourceNodeRow"}
# Tabelle, Feld -> Zieltabelle
REFERENCES = [("Items", "Biomes", "Biomes"), ("Animals", "Biomes", "Biomes"), ("Animals", "Products", "Items"),
              ("Epochs", "StarterItems", "Items"), ("ResourceNodes", "DropItem", "Items")]

errors = []
tables = {name: json.loads((ROOT / f"Content/OWG/Data/{name}.json").read_text("utf-8")) for name in STRUCTS}
header = (ROOT / "Source/OWGData/Public/OWGDataRows.h").read_text("utf-8")

for name, struct in STRUCTS.items():
    body = re.search(rf"struct \w+ {struct} .*?\n}};", header, re.S).group(0)
    fields = set(re.findall(r"UPROPERTY\([^\n]*\)\s+[\w<>]+ (\w+)", body)) | {"Name"}
    ids = [row["Name"] for row in tables[name]]
    errors += [f"{name}: ID doppelt: {i}" for i in set(ids) if ids.count(i) > 1]
    errors += [f"{name}/{row['Name']}: Felder abweichend: {set(row) ^ fields}"
               for row in tables[name] if set(row) != fields]

for table, field, target in REFERENCES:
    known = {row["Name"] for row in tables[target]}
    for row in tables[table]:
        values = row[field] if isinstance(row[field], list) else [row[field]]
        errors += [f"{table}/{row['Name']}.{field}: unbekannt: {v}" for v in values if v not in known]

tools = {row["ToolType"] for row in tables["Items"]}
errors += [f"ResourceNodes/{row['Name']}: kein Werkzeug vom Typ {row['RequiredTool']}"
           for row in tables["ResourceNodes"] if row["RequiredTool"] not in tools]

print("\n".join(errors) or "Daten in Ordnung: " + ", ".join(f"{len(rows)} {n}" for n, rows in tables.items()))
sys.exit(bool(errors))
