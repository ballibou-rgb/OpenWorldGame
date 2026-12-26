"""Gemeinsame Regeln von Zentrale und Agent: welche Einstellungen ein Server hat und welche Werte erlaubt sind."""
import hashlib
import hmac
import re
import time

# Name -> (Umgebungsvariable von run-server.sh, Typ, kleinster und groesster Wert oder erlaubte Werte, Vorgabe)
SETTINGS = {
    "maxPlayers": ("MAX_PLAYERS", int, (1, 200), 16),
    "epochMode": ("EPOCH_MODE", str, ("Mixed", "Fixed"), "Mixed"),
    "epoch": ("EPOCH", str, ("Roman", "Medieval", "Norse"), "Roman"),
    "pvp": ("PVP", str, ("Always", "War", "Off"), "War"),
    "warDelayMinutes": ("WAR_DELAY_MINUTES", int, (0, 10080), 30),
    "resourceMultiplier": ("RESOURCE_MULTIPLIER", float, (0.1, 20.0), 1.0),
    "dayMinutes": ("DAY_MINUTES", float, (5.0, 1440.0), 40.0),
    "daysPerSeason": ("DAYS_PER_SEASON", int, (1, 100), 7),
}
DESIRED = ("running", "stopped", "deleted")
SERVER_ID = re.compile(r"[a-z0-9]{8,16}")
MAX_NAME = 40
MAX_DESCRIPTION = 200


class Problem(Exception):
    """Fehler mit einer Meldung, die der Benutzer sehen darf"""


class Final(Problem):
    """Daran aendert ein neuer Versuch nichts, der Client beendet sich danach."""


def clean_text(value, limit):
    """Eine Zeile ohne Steuerzeichen"""
    if not isinstance(value, str):
        raise Problem("Text erwartet")
    return " ".join("".join(c if c.isprintable() else " " for c in value).split())[:limit]


def check_settings(values):
    """Vollstaendige, gepruefte Einstellungen. Fehlendes bekommt die Vorgabe, Unbekanntes wird abgelehnt."""
    if not isinstance(values, dict):
        raise Problem("Einstellungen fehlen")
    unknown = set(values) - set(SETTINGS)
    if unknown:
        raise Problem(f"Unbekannte Einstellung: {', '.join(sorted(map(str, unknown)))}")
    result = {}
    for name, (_, kind, allowed, default) in SETTINGS.items():
        value = values.get(name, default)
        try:
            value = kind(value)
        except (TypeError, ValueError, OverflowError):
            raise Problem(f"{name}: {value!r} ist kein gueltiger Wert") from None
        # "not (a <= x <= b)" faengt auch NaN ab.
        if value not in allowed if kind is str else not allowed[0] <= value <= allowed[1]:
            raise Problem(f"{name}: erlaubt ist {' bis '.join(map(str, allowed)) if kind is not str else ', '.join(allowed)}")
        result[name] = value
    return result


def check_listed(entry):
    """Von Hand gepflegter Eintrag der Serverliste, fuer Server ohne unseren Agent. Felder wie in Docs/SERVERLISTE.md"""
    if not isinstance(entry, dict):
        raise Problem("Ungültiger Eintrag")
    name, address = clean_text(entry.get("name"), MAX_NAME), clean_text(entry.get("address"), 100)
    if not name:
        raise Problem("Der Name fehlt")
    if not re.fullmatch(r"[A-Za-z0-9.-]+", address):
        raise Problem(f"{name}: Adresse ohne http:// und ohne Port angeben")
    result = {"name": name, "description": clean_text(entry.get("description", ""), MAX_DESCRIPTION), "address": address}
    epochs, mode = entry.get("epochs", "Mixed"), entry.get("mode", "War")
    if epochs not in ("Mixed", *SETTINGS["epoch"][2]) or mode not in SETTINGS["pvp"][2]:
        raise Problem(f"{name}: Modus oder Epoche ist unbekannt")
    try:
        numbers = {"port": int(entry.get("port", 7777)), "warDelayMinutes": int(entry.get("warDelayMinutes", 30)),
                   "maxPlayers": int(entry.get("maxPlayers", 16)), "resourceMultiplier": float(entry.get("resourceMultiplier", 1.0))}
    except (TypeError, ValueError, OverflowError):
        raise Problem(f"{name}: Bitte die Zahlen prüfen") from None
    if not 1 <= numbers["port"] <= 65535 or not 0 <= numbers["warDelayMinutes"] <= 10080 or not 1 <= numbers["maxPlayers"] <= 1000 or not 0 < numbers["resourceMultiplier"] <= 100:
        raise Problem(f"{name}: Bitte die Zahlen prüfen")
    return {**result, **numbers, "mode": mode, "epochs": epochs, "region": clean_text(entry.get("region", ""), 16)}


def check_spec(spec):
    """Sollzustand eines Servers. Beide Seiten pruefen ihn selbst, keine vertraut der anderen blind."""
    if not isinstance(spec, dict) or not isinstance(spec.get("rev"), int) or spec["rev"] < 1:
        raise Problem("Ungueltiger Sollzustand")
    if not isinstance(spec.get("id"), str) or not SERVER_ID.fullmatch(spec["id"]):
        raise Problem("Ungueltige Serverkennung")
    if spec.get("desired") not in DESIRED:
        raise Problem("Ungueltiger Zustand")
    name = clean_text(spec.get("name"), MAX_NAME)
    if len(name) < 3:
        raise Problem("Der Name braucht mindestens 3 Zeichen")
    return {
        "id": spec["id"], "rev": spec["rev"], "name": name,
        "description": clean_text(spec.get("description", ""), MAX_DESCRIPTION),
        "desired": spec["desired"], "locked": bool(spec.get("locked")), "public": bool(spec.get("public", True)),
        "restarts": int(spec.get("restarts", 0)), "settings": check_settings(spec.get("settings", {})),
    }


def digest(token):
    """Zugangskennzeichen stehen nur als Pruefwert in Dateien und Datenbanken. Sie sind lang und zufaellig, ein Salz ist unnoetig."""
    return hashlib.sha256(token.encode()).hexdigest()


# ---------------------------------------------------------------- Notpass
# Faellt die Zentrale aus, kommt ein Spieler damit trotzdem auf einen Server, auf dem er in den letzten Tagen war.
# Nur Zentrale und Agent kennen den Pruefwert des Rechner-Kennzeichens, deshalb kann niemand sonst einen Pass ausstellen.
PASS_SECONDS = 3 * 24 * 3600


def _sign(secret, text):
    return hmac.new(hashlib.sha256(f"pass:{secret}".encode()).digest(), text.encode(), hashlib.sha256).hexdigest()


def make_pass(secret, account, server, role, now=None):
    text = f"P1.{account}.{server}.{role}.{int(now or time.time()) + PASS_SECONDS}"
    return f"{text}.{_sign(secret, text)}"


def read_pass(secret, value, server):
    """(Konto, Rolle) oder None"""
    parts = value.split(".")
    if len(parts) != 6 or parts[0] != "P1" or not hmac.compare_digest(parts[5].encode(), _sign(secret, ".".join(parts[:5])).encode()):
        return None
    if parts[2] != server or int(parts[4]) < time.time():
        return None
    return parts[1], parts[3]
