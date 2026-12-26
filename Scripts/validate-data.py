#!/usr/bin/env python3
"""Prueft Content/OWG/Data/*.json: Felder passend zu den C++-Structs, IDs eindeutig, Verweise gueltig."""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STRUCTS = {"Biomes": "FOWGBiomeRow", "Items": "FOWGItemRow", "Animals": "FOWGAnimalRow",
           "Epochs": "FOWGEpochRow", "ResourceNodes": "FOWGResourceNodeRow",
           "Recipes": "FOWGRecipeRow", "Buildables": "FOWGBuildableRow", "Quests": "FOWGQuestRow",
           "Settings": "FOWGSettingRow", "Skills": "FOWGSkillRow"}
# Tabelle, Feld -> Zieltabelle
REFERENCES = [("Items", "Biomes", "Biomes"), ("Items", "Group", "Items"), ("Items", "Ammo", "Items"), ("Items", "Skill", "Skills"), ("Biomes", "Rock", "Items"), ("Animals", "Biomes", "Biomes"), ("Animals", "Products", "Items"),
              ("Animals", "Renewables", "Items"), ("Animals", "YoungProducts", "Items"), ("Epochs", "StarterItems", "Items"), ("Epochs", "StartBiome", "Biomes"),
              ("ResourceNodes", "DropItem", "Items"), ("ResourceNodes", "Biomes", "Biomes"),
              ("Recipes", "Output", "Items"), ("Recipes", "Ingredients", "Items"), ("Recipes", "Station", "Buildables"),
              ("Recipes", "Epoch", "Epochs"), ("Buildables", "Cost", "Items"), ("Buildables", "Epoch", "Epochs"),
              ("Buildables", "Ammo", "Items"), ("Buildables", "RearmCost", "Items"),
              ("Quests", "Epoch", "Epochs")]

errors = []
tables = {name: json.loads((ROOT / f"Content/OWG/Data/{name}.json").read_text("utf-8")) for name in STRUCTS}
header = (ROOT / "Source/OWGData/Public/OWGDataRows.h").read_text("utf-8")

for name, struct in STRUCTS.items():
    body = re.search(rf"struct \w+ {struct} .*?\n}};", header, re.S).group(0)
    fields = set(re.findall(r"UPROPERTY\([^\n]*\)\s+[\w<>, ]+? (\w+)(?: =|;)", body)) | {"Name"}
    ids = [row["Name"] for row in tables[name]]
    errors += [f"{name}: ID doppelt: {i}" for i in set(ids) if ids.count(i) > 1]
    errors += [f"{name}/{row['Name']}: Felder abweichend: {set(row) ^ fields}"
               for row in tables[name] if set(row) != fields]

for table, field, target in REFERENCES:
    known = {row["Name"] for row in tables[target]}
    for row in tables[table]:
        values = [row[field]] if isinstance(row[field], str) else row[field]
        errors += [f"{table}/{row['Name']}.{field}: unbekannt: {v}" for v in values if v not in known and v != "None"]

photos = set(re.findall(r'"(\w+)": "', (ROOT / "Tools/textures/fototexturen.py").read_text("utf-8")))
errors += [f"Biomes/{row['Name']}.{field}: keine Vorlage in fototexturen.py: {row[field]}"
           for row in tables["Biomes"] for field in ("Ground", "Shore") if row[field] not in photos | {"None"}]
models = {entry["name"] for entry in json.loads((ROOT / "Tools/models/natur/natur.json").read_text("utf-8"))}
photos = set(re.findall(r'"([A-Z][a-z]+_\w+)": "', (ROOT / "Tools/textures/fototexturen.py").read_text("utf-8")))
errors += [f"Buildables/{row['Name']}.Surface: Textur fehlt in fototexturen.py: {name}" for row in tables["Buildables"] for name in (row["Surface"], *row["EpochSurface"].values()) if name not in photos]
errors += [f"Buildables/{row['Name']}.EpochSurface: Epoche fehlt: {name}" for row in tables["Buildables"] for name in row["EpochSurface"] if name not in {e["Name"] for e in tables["Epochs"]}]
errors += [f"{table}/{row['Name']}.{field}: Modell fehlt in Tools/models/natur: {name}" for table, field in (("ResourceNodes", "Look"), ("Biomes", "Cover"))
           for row in tables[table] for name in row[field] if name not in models]
errors += [f"Biomes/{row['Name']}: Height und bOpenWater passen nicht zusammen" for row in tables["Biomes"]
           if row["bOpenWater"] != (row["Height"] + row["Relief"] <= 0) or (not row["bOpenWater"] and row["Height"] <= 0)]

tools = {row["ToolType"] for row in tables["Items"]}
errors += [f"ResourceNodes/{row['Name']}: kein Werkzeug vom Typ {row['RequiredTool']}"
           for row in tables["ResourceNodes"] if row["RequiredTool"] not in tools]


def check_progression(epoch):
    """Kann ein Solo-Spieler dieser Epoche alle Aufgaben schaffen, ohne je zu handeln?"""
    usable = lambda row, stage: row["Epoch"] in ("None", epoch["Name"]) and row["Stage"] <= stage
    have = set(epoch["StarterItems"])
    built = set()
    for stage in range(1, 4):
        while True:
            # Wer eine Sorte hat, hat auch ihre Gattung.
            have |= {row["Group"] for row in tables["Items"] if row["Name"] in have and row["Group"] != "None"}
            before = (len(have), len(built))
            tool_types = {"None"} | {row["ToolType"] for row in tables["Items"] if row["Name"] in have}
            have |= {row["DropItem"] for row in tables["ResourceNodes"] if row["RequiredTool"] in tool_types}
            have |= {item for row in tables["Animals"] for item in row["Products"]}
            built |= {row["Name"] for row in tables["Buildables"] if usable(row, stage) and set(row["Cost"]) <= have
                      and (row["Function"] != "Field" or "Hoe" in tool_types)}
            have |= {row["Output"] for row in tables["Recipes"] if usable(row, stage)
                     and set(row["Ingredients"]) <= have and row["Station"] in built | {"None"}}
            if before == (len(have), len(built)):
                break
        animals = {row["Name"] for row in tables["Animals"]} | {"Boss"}
        crops = {row["Name"] for row in tables["Items"] if row["GrowMinutes"] > 0}
        tameable = {row["Name"] for row in tables["Animals"] if row["bTameable"]}
        natural = {row["Name"] for row in tables["Items"] if row["Biomes"]}
        own = {row["Output"] for row in tables["Recipes"] if row["Epoch"] in ("None", epoch["Name"])}
        foreign = {row["Output"] for row in tables["Recipes"]} - own - natural
        uses = {item for row in tables["Buildables"] if usable(row, stage) for item in row["Cost"]}
        uses |= {item for row in tables["Recipes"] if usable(row, stage) for item in row["Ingredients"]}
        # Austausch geht nie allein, muss aber moeglich sein: Es gibt fremde Ware, die man verwenden kann.
        possible = {"Exchange": {"None"} if foreign & uses else set(), "Gather": have, "Craft": have, "Build": built, "Harvest": have & crops, "Tame": tameable, "Hunt": animals}
        quests = [row for row in tables["Quests"] if row["Epoch"] == epoch["Name"] and row["Stage"] == stage]
        if not quests:
            errors.append(f"Quests: {epoch['Name']} hat keine Aufgaben fuer Stufe {stage}")
        errors.extend(f"Quests/{row['Name']}: auf Stufe {stage} allein nicht erreichbar"
                      for row in quests if row["Target"] not in possible[row["Type"]])


errors += [f"Buildables/{row['Name']}: Falle ohne Wirkung" for row in tables["Buildables"]
           if row["Function"] == "Trap" and not (row["Damage"] or row["HoldSeconds"] or row["bAlarm"])]
errors += [f"Buildables/{row['Name']}: Geschuetz ohne Schaden, Reichweite oder Pause" for row in tables["Buildables"]
           if row["Function"] in ("Siege", "Ballista") and not (row["Damage"] and row["Range"] and row["CooldownSeconds"])]
errors += [f"Buildables: {name} fehlt, der Server braucht es" for name in ["LootSack", "Grave"]
           if name not in {row["Name"] for row in tables["Buildables"]}]

for epoch_row in tables["Epochs"]:
    check_progression(epoch_row)

water = next(row["Biomes"] for row in tables["ResourceNodes"] if row["DropItem"] == "FreshWater")
errors += [f"Epochs/{row['Name']}: im Startbiom {row['StartBiome']} gibt es kein Suesswasser"
           for row in tables["Epochs"] if row["StartBiome"] not in water]

errors += [f"Items/{row['Name']}: Anlegbares darf nicht stapelbar sein" for row in tables["Items"]
           if row["Slot"] != "None" and row["MaxStack"] != 1]

# Nach dem Tod steht man mit leeren Haenden da: Im Startbiom muss sich neues Werkzeug bauen lassen.
for epoch_row in tables["Epochs"]:
    found = {row["DropItem"] for row in tables["ResourceNodes"]
             if row["RequiredTool"] == "None" and epoch_row["StartBiome"] in row["Biomes"]}
    found |= {row["Group"] for row in tables["Items"] if row["Name"] in found}
    for name in ("StoneAxe", "StonePickaxe"):
        missing = [item for row in tables["Recipes"] if row["Name"] == name for item in row["Ingredients"] if item not in found]
        errors += [f"Epochs/{epoch_row['Name']}: ohne Ausruestung ist {name} im Startbiom nicht baubar, es fehlt {item}" for item in missing]

used = {name for path in (ROOT / "Source").rglob("*.cpp")
        for name in re.findall(r'Get\(TEXT\("(\w+)"\)\)', path.read_text("utf-8"))}
known = {row["Name"] for row in tables["Settings"]}
errors += [f"Settings: {name} fehlt, der Code braucht es" for name in used - known]
errors += [f"Settings: {name} wird nirgends benutzt" for name in known - used]

group_of = {row["Name"]: row["Group"] for row in tables["Items"]}
for table, field in (("Recipes", "Ingredients"), ("Buildables", "Cost"), ("Buildables", "RearmCost")):
    errors += [f"{table}/{row['Name']}: {item} und seine Gattung {group_of[item]} zugleich verlangt"
               for row in tables[table] for item in row[field] if group_of.get(item) in row[field]]

for layout in ("Border", "River", "RiverSource"):
    count = sum(row["Layout"] == layout for row in tables["Biomes"])
    if count != 1:
        errors.append(f"Biomes: genau ein Biom braucht Layout {layout}, gefunden: {count}")

print("\n".join(errors) or "Daten in Ordnung: " + ", ".join(f"{len(rows)} {n}" for n, rows in tables.items()))
sys.exit(bool(errors))
