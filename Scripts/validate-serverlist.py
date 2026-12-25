#!/usr/bin/env python3
"""Prueft eine Serverliste. Aufruf: validate-serverlist.py DATEI_ODER_URL"""
import json
import re
import sys
import urllib.request
from pathlib import Path

if len(sys.argv) != 2:
    sys.exit(__doc__)
source = sys.argv[1]
if source.startswith(("http://", "https://")):
    with urllib.request.urlopen(source, timeout=10) as response:
        text = response.read().decode("utf-8")
else:
    text = Path(source).read_text("utf-8")

try:
    servers = json.loads(text)["servers"]
except (ValueError, KeyError, TypeError) as error:
    sys.exit(f"Keine gueltige Serverliste: {error!r}")

errors = []
seen = set()
for index, server in enumerate(servers, 1):
    label = f"Server {index} ({server.get('name', 'ohne Namen')})"
    port = server.get("port")
    if not str(server.get("name", "")).strip():
        errors.append(f"{label}: name fehlt")
    if not re.fullmatch(r"[A-Za-z0-9.-]{1,253}", str(server.get("address", ""))):
        errors.append(f"{label}: address fehlt oder enthaelt mehr als einen Rechnernamen")
    if type(port) is not int or not 1 <= port <= 65535:
        errors.append(f"{label}: port muss eine Zahl von 1 bis 65535 sein")
    if server.get("mode", "War") not in ("Always", "War", "Off"):
        errors.append(f"{label}: mode muss Always, War oder Off sein")
    if (server.get("address"), port) in seen:
        errors.append(f"{label}: Adresse und Port doppelt")
    seen.add((server.get("address"), port))

print("\n".join(errors) or f"Serverliste in Ordnung: {len(servers)} Server")
sys.exit(bool(errors))
