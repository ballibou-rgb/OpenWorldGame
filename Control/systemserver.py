#!/usr/bin/env python3
"""Systemserver fuer OpenWorldGame: erstellt, startet, stoppt, sperrt, sichert und loescht die Spielserver dieses Rechners.

Beim Start will er seinen Key und fragt damit die Verwaltung um Erlaubnis. Der Key wird nirgends gespeichert, nach jedem Neustart ist er wieder noetig.
Alle Auftraege kommen danach von der Verwaltung. Einrichtung: Control/systemserver-einrichten.sh, Key eingeben: Control/owgctl key, Plan: Docs/ZENTRALE.md
"""
import getpass
import hmac
import json
import os
import re
import secrets
import shutil
import signal
import socket
import sqlite3
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from regeln import SETTINGS, Problem, check_settings, check_spec, clean_text, digest, read_pass  # noqa: E402

TICK_SECONDS = 2
SYNC_SECONDS = 5
GAME_SECONDS = 30       # ohne Meldung des Spielservers gilt er danach nicht mehr als bereit
OFFLINE_SECONDS = 30    # so lange ohne Zentrale, dann gelten Notpaesse
WARN_SECONDS = 60       # Vorwarnung an die Spieler vor einem Stopp
LOCK_WARN_SECONDS = 10
REFUSED_SECONDS = 30
BACKUP_SECONDS = 24 * 3600
KEEP_BACKUPS = 7
MAX_EVENTS = 5000
DEFAULTS = {"ports": [7777, 7876], "bind_ip": "", "zentrale": "", "lausch_port": 7790, "systemd": "user", "min_frei_mb": 3000}


def write_private(path, text):
    """Nur fuer den eigenen Benutzer lesbar, und nie halb geschrieben"""
    partial = path.with_name(path.name + ".neu")
    with open(os.open(partial, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), "w", encoding="utf-8") as file:
        file.write(text)
    partial.replace(path)


class Systemd:
    """Je Spielserver eine Instanz von owg-server@.service"""

    def __init__(self, scope):
        self.command = ["systemctl"] + (["--user"] if scope == "user" else [])

    def run(self, *args):
        return subprocess.run([*self.command, *args], capture_output=True, text=True, timeout=30, check=False)

    def state(self, server):
        output = self.run("show", f"owg-server@{server}", "-p", "ActiveState,NRestarts").stdout
        values = dict(line.split("=", 1) for line in output.splitlines() if "=" in line)
        state = values.get("ActiveState", "")
        kind = {"active": "active", "activating": "active", "reloading": "active", "deactivating": "active", "failed": "failed"}.get(state, "inactive")
        return kind, int(values.get("NRestarts") or 0)

    def start(self, server, _environment):
        self.run("reset-failed", f"owg-server@{server}")
        result = self.run("start", "--no-block", f"owg-server@{server}")
        if result.returncode:
            raise Problem(f"systemd: {result.stderr.strip()[:200]}")

    def stop(self, server):
        self.run("stop", "--no-block", f"owg-server@{server}")


class Processes:
    """Ohne systemd, fuer Tests. Endet der Agent, enden auch die Server."""

    def __init__(self, command):
        self.command, self.running = command, {}

    def state(self, server):
        process = self.running.get(server)
        if not process:
            return "inactive", 0
        code = process.poll()
        return ("active" if code is None else "inactive" if code in (0, 130, 143, -signal.SIGTERM) else "failed"), 0

    def start(self, server, environment):
        self.running[server] = subprocess.Popen(self.command, env={**os.environ, **environment})

    def stop(self, server):
        if server in self.running:
            self.running[server].terminate()


class Agent:
    def __init__(self, config):
        self.config = {**DEFAULTS, **config}
        self.folder = Path(self.config["ordner"])
        for name in ("instanzen", "welten", "sicherungen", "papierkorb"):
            (self.folder / name).mkdir(parents=True, exist_ok=True)
        self.folder.chmod(0o700)
        self.central = self.config["zentrale"].rstrip("/")
        if self.central and not re.match(r"https://|http://(127\.0\.0\.1|localhost)[:/]", self.central + "/"):
            raise Problem("Die Verwaltung muss mit https:// erreichbar sein")
        self.backend = Processes(self.config["befehl"]) if self.config["systemd"] == "prozess" else Systemd(self.config["systemd"])
        self.lock = threading.RLock()
        self.state_file = self.folder / "stand.json"
        self.state = json.loads(self.state_file.read_text(encoding="utf-8")) if self.state_file.exists() else {"servers": {}, "events": [], "bans": []}
        self.saved = None
        self.last_contact = 0.0
        self.access = ""  # Zugang fuer diesen Lauf, nur im Speicher
        self.instance = self.state.setdefault("instance", secrets.token_hex(16))  # kein Geheimnis: erkennt denselben Rechner wieder
        self.live = {}  # Kennung -> was nur waehrend des Laufs zaehlt
        control = self.folder / "steuerung.txt"
        if not control.exists():
            write_private(control, secrets.token_urlsafe(32))
        self.control_token = control.read_text(encoding="utf-8").strip()

    # ------------------------------------------------------------ Stand

    def save(self):
        text = json.dumps(self.state, ensure_ascii=False, indent=1)
        if text != self.saved:
            write_private(self.state_file, text)
            self.saved = text

    def get_live(self, server):
        return self.live.setdefault(server, {"seen": 0.0, "players": [], "status": {}, "kicks": {}, "notices": [], "stop_at": None, "refused_at": 0.0, "restarts": None})

    def event(self, server, kind, text, **extra):
        self.state["events"].append({"id": secrets.token_hex(8), "server": server, "kind": kind, "text": text, "at": int(time.time()), **extra})
        del self.state["events"][:-MAX_EVENTS]
        print(f"[{server}] {kind}: {text}", flush=True)

    def add_server(self, spec):
        entry = {"spec": spec, "port": 0, "state": "new", "error": "", "restarts_done": spec["restarts"], "token": secrets.token_urlsafe(32), "failed_rev": 0, "backup_at": 0}
        self.state["servers"][spec["id"]] = entry
        return entry

    def change(self, server, **changes):
        """Aenderung von Hand. Die hoehere Nummer setzt sich auch bei der Zentrale durch."""
        spec = self.state["servers"][server]["spec"]
        self.state["servers"][server]["spec"] = check_spec({**spec, **changes, "rev": spec["rev"] + 1})

    # ------------------------------------------------------------ Ports und Platz

    def port_is_free(self, port):
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            try:
                probe.bind((self.config["bind_ip"] or "0.0.0.0", port))
                return True
            except OSError:
                return False

    def choose_port(self, server):
        """Der bisherige Port bleibt, solange ihn nichts anderes belegt."""
        entry = self.state["servers"][server]
        if entry["port"] and self.port_is_free(entry["port"]):
            return
        taken = {other["port"] for other in self.state["servers"].values()}
        first, last = self.config["ports"]
        port = next((p for p in range(first, last + 1) if p not in taken and self.port_is_free(p)), None)
        if port is None:
            raise Problem(f"Kein freier Port zwischen {first} und {last}")
        if entry["port"]:
            self.event(server, "port", f"Port {entry['port']} ist belegt, jetzt {port}")
        entry["port"] = port

    @staticmethod
    def free_ram_mb():
        try:
            return int(re.search(r"MemAvailable:\s+(\d+)", Path("/proc/meminfo").read_text()).group(1)) // 1024
        except (OSError, AttributeError):
            return 0

    # ------------------------------------------------------------ Soll und Ist

    def may_run(self):
        """Ohne Ja der Verwaltung ruehrt er keinen Spielserver an. Was schon laeuft, laeuft weiter."""
        return not self.central or bool(self.access)

    def sign_in(self, key):
        try:
            answer = self.call_central("start", {"key": key, "run": self.instance})
        except urllib.error.HTTPError as error:
            raise Problem(f"Die Verwaltung sagt NEIN: {read_reason(error)}") from None
        except (OSError, ValueError) as error:
            raise Problem(f"Die Verwaltung ist nicht erreichbar: {error}") from None
        with self.lock:
            self.access = answer["token"]
            self.apply_config(answer)
        print(f"Die Verwaltung sagt JA: {answer['name']}", flush=True)
        return answer["name"]

    def apply_config(self, answer):
        """Adresse und Ports stehen in der Verwaltung, nicht hier."""
        self.config["ports"] = [int(port) for port in answer["ports"]]
        # Haengt der Rechner in mehreren Netzen, muss der Spielserver von genau dieser Adresse antworten.
        self.config["bind_ip"] = answer["address"] if is_own_address(answer["address"]) else ""

    def tick(self):
        with self.lock:
            if not self.may_run():
                return
            for server in list(self.state["servers"]):
                try:
                    self.reconcile(server)
                except Problem as problem:
                    self.refuse(server, str(problem))
                except (OSError, subprocess.SubprocessError, sqlite3.Error) as error:
                    self.refuse(server, f"{type(error).__name__}: {error}")
            self.save()

    def refuse(self, server, reason):
        entry, live = self.state["servers"][server], self.get_live(server)
        live["refused_at"] = time.monotonic()
        if (entry["state"], entry["error"]) != ("refused", reason):
            entry["state"], entry["error"] = "refused", reason
            self.event(server, "fehler", reason)

    def reconcile(self, server):
        entry, live = self.state["servers"][server], self.get_live(server)
        if entry["state"] == "deleted":
            if not self.central:
                del self.state["servers"][server]
            return
        spec = entry["spec"]
        wanted = spec["desired"] == "running" and not spec["locked"]
        actual, restarts = self.backend.state(server)
        if live["restarts"] is not None and restarts > live["restarts"]:
            self.event(server, "absturz", "Der Server ist abgestürzt und startet neu")
        live["restarts"] = restarts

        if actual == "active":
            restart = entry["restarts_done"] != spec["restarts"]
            if not wanted or restart:
                self.stop_gently(server, "Neustart" if wanted else "Der Server wird gesperrt" if spec["locked"] else "Der Server fährt herunter")
            elif live["stop_at"] is not None:
                live["stop_at"] = None
                live["notices"].append("Der Server läuft doch weiter.")
            else:
                ready = time.monotonic() - live["seen"] < GAME_SECONDS and live["seen"] > 0
                self.set_state(server, "ready" if ready else "starting")
            return

        live.update(stop_at=None, players=[], kicks={}, seen=0.0)
        if spec["desired"] == "deleted":
            self.discard(server)
        elif not wanted:
            self.set_state(server, "stopped")
        elif actual == "failed" and entry["failed_rev"] == 0:
            entry["failed_rev"] = spec["rev"]
            self.set_state(server, "crashed", "Mehrmals abgestürzt. Startet erst nach einer Änderung oder einem Neustart wieder.")
        elif entry["failed_rev"] in (0,) or spec["rev"] > entry["failed_rev"]:
            if entry["state"] != "refused" or time.monotonic() - live["refused_at"] > REFUSED_SECONDS:
                self.start(server)

    def set_state(self, server, state, error=""):
        entry = self.state["servers"][server]
        if entry["state"] != state:
            entry["state"], entry["error"] = state, error
            self.event(server, "zustand", f"{entry['spec']['name']}: {state}" + (f" ({error})" if error else ""))

    def start(self, server):
        entry = self.state["servers"][server]
        spec = entry["spec"]
        if entry.get("needs_world") and not self.world_file(server).exists():
            raise Problem("Der Spielstand fehlt auf diesem Rechner. Bitte vom alten Rechner nach welten/ kopieren.")
        free = self.free_ram_mb()
        if free < self.config["min_frei_mb"]:
            raise Problem(f"Zu wenig RAM frei: {free} MB, nötig sind {self.config['min_frei_mb']} MB")
        self.choose_port(server)
        environment = {
            "PORT": str(entry["port"]), "WORLD": server, "DATA_DIR": str(self.folder / "welten" / server), "BIND_IP": self.config["bind_ip"],
            "OWG_AGENT_URL": f"http://127.0.0.1:{self.config['lausch_port']}", "OWG_AGENT_TOKEN": entry["token"], "OWG_LOGIN": "ticket" if self.central else "key",
            **{variable: str(spec["settings"][name]) for name, (variable, *_) in SETTINGS.items()},
        }
        (self.folder / "welten" / server).mkdir(exist_ok=True)
        write_private(self.folder / "instanzen" / f"{server}.env", "".join(f"{name}={value}\n" for name, value in environment.items()))
        entry.update(restarts_done=spec["restarts"], failed_rev=0)
        self.get_live(server)["restarts"] = None
        self.backend.start(server, environment)
        self.set_state(server, "starting")

    def stop_gently(self, server, reason):
        entry, live = self.state["servers"][server], self.get_live(server)
        now = time.monotonic()
        if live["stop_at"] is None:
            wait = (LOCK_WARN_SECONDS if entry["spec"]["locked"] else WARN_SECONDS) if live["players"] else 0
            live["stop_at"] = now + wait
            if wait:
                live["notices"].append(f"{reason} in {wait} Sekunden.")
            self.set_state(server, "stopping")
        if now >= live["stop_at"]:
            self.backend.stop(server)

    # ------------------------------------------------------------ Sicherungen

    def world_file(self, server):
        return self.folder / "welten" / server / f"{server}.db"

    def backup(self, server, label=""):
        """Kopiert ueber SQLite, das klappt auch bei laufendem Server."""
        source = self.world_file(server)
        if not source.exists():
            raise Problem("Diese Welt hat noch keinen Spielstand")
        folder = self.folder / "sicherungen" / server
        folder.mkdir(exist_ok=True)
        target = folder / f"{time.strftime('%Y-%m-%d_%H-%M-%S')}{label}.db"
        copy_database(source, target)
        # Nur die taeglichen werden weniger. Was von Hand oder vor einem Eingriff entstand, bleibt.
        for old in sorted(p for p in folder.glob("*.db") if re.fullmatch(r"[\d_-]+", p.stem))[:-KEEP_BACKUPS]:
            old.unlink()
        self.state["servers"][server]["backup_at"] = int(time.time())
        return target.name

    def backup_due(self):
        with self.lock:
            for server, entry in self.state["servers"].items():
                if entry["state"] == "ready" and time.time() - entry["backup_at"] > BACKUP_SECONDS and self.world_file(server).exists():
                    try:
                        self.event(server, "sicherung", self.backup(server))
                    except (OSError, sqlite3.Error) as error:
                        entry["backup_at"] = int(time.time()) - BACKUP_SECONDS + 3600  # in einer Stunde noch einmal
                        self.event(server, "fehler", f"Sicherung fehlgeschlagen: {error}")

    def restore(self, server, name):
        source = self.folder / "sicherungen" / server / Path(name).name
        if not source.is_file():
            raise Problem("Diese Sicherung gibt es nicht")
        if self.backend.state(server)[0] == "active":
            raise Problem("Bitte den Server vorher stoppen")
        if self.world_file(server).exists():
            self.backup(server, "_vor-dem-zurueckspielen")
        for rest in self.world_file(server).parent.glob(f"{server}.db-*"):
            rest.unlink()
        copy_database(source, self.world_file(server))
        self.event(server, "sicherung", f"{source.name} zurückgespielt")

    def discard(self, server):
        """Geloeschtes wandert in den Papierkorb. Dort raeumt nur ein Mensch auf."""
        world = self.folder / "welten" / server
        if world.exists():
            shutil.move(world, self.folder / "papierkorb" / f"{server}-{time.strftime('%Y%m%d-%H%M%S')}")
        (self.folder / "instanzen" / f"{server}.env").unlink(missing_ok=True)
        self.state["servers"][server]["port"] = 0
        self.set_state(server, "deleted")

    # ------------------------------------------------------------ Zentrale

    def call_central(self, path, data):
        request = urllib.request.Request(f"{self.central}/v1/agent/{path}", json.dumps(data).encode(),
                                         {"Content-Type": "application/json", "Authorization": f"Bearer {self.access}"})
        with urllib.request.urlopen(request, timeout=10) as response:
            return json.loads(response.read(4 * 1024 * 1024))

    def sync(self):
        if not self.access:
            return
        with self.lock:
            sent = [event["id"] for event in self.state["events"][:200]]
            report = {
                "host": {"freeRamMb": self.free_ram_mb(), "freeDiskGb": shutil.disk_usage(self.folder).free // 10**9},
                "servers": [{"spec": entry["spec"], "state": entry["state"], "port": entry["port"], "players": self.get_live(server)["players"],
                             "status": {**self.get_live(server)["status"], "error": entry["error"]}} for server, entry in self.state["servers"].items()],
                "events": self.state["events"][:200],
            }
            reported_deleted = [server for server, entry in self.state["servers"].items() if entry["state"] == "deleted"]
        access = self.access
        try:
            answer = self.call_central("sync", report)
        except urllib.error.HTTPError as error:
            if error.code == 401 and access == self.access:
                self.access = ""
                print("Die Verwaltung hat den Zugang beendet. Neu anmelden mit: owgctl key", flush=True)
            raise
        with self.lock:
            self.last_contact = time.monotonic()
            self.apply_config(answer)
            self.state["events"] = [event for event in self.state["events"] if event["id"] not in sent]
            self.state["bans"] = [str(ban) for ban in answer["bans"]]
            for server in reported_deleted:
                self.state["servers"].pop(server, None)
                self.live.pop(server, None)
            for value in answer["servers"]:
                spec = check_spec(value)
                entry = self.state["servers"].get(spec["id"])
                if spec["id"] in reported_deleted:
                    continue
                if not entry:
                    # Lief er schon einmal woanders, darf hier nicht unbemerkt eine leere Welt entstehen.
                    self.add_server(spec)["needs_world"] = spec["id"] not in answer["fresh"]
                elif spec["rev"] >= entry["spec"]["rev"]:
                    entry["spec"] = spec
            for kick in answer["kicks"]:
                if kick["server"] in self.state["servers"]:
                    self.get_live(kick["server"])["kicks"][kick["session"]] = kick["reason"]
            self.save()

    # ------------------------------------------------------------ Spielserver

    def server_by_token(self, token):
        with self.lock:
            for server, entry in self.state["servers"].items():
                if hmac.compare_digest(entry["token"].encode(), token.encode()):
                    return server
        raise PermissionError

    def game_status(self, server, data):
        with self.lock:
            live = self.get_live(server)
            live["seen"] = time.monotonic()
            live["players"] = [{"account": clean_text(p["account"], 64), "session": clean_text(p["session"], 64)} for p in data.get("players", [])[:500]]
            live["status"] = {"ticks": int(data.get("ticks", 0))}
            for event in data.get("events", [])[:100]:
                extra = {name: event[name] for name in ("account", "issuer", "minutes", "reason") if name in event}
                self.event(server, clean_text(event["kind"], 30), clean_text(event["text"], 500), **extra)
            present = {player["session"] for player in live["players"]}
            live["kicks"] = {session: reason for session, reason in live["kicks"].items() if session in present}
            notices, live["notices"] = live["notices"], []
            return {"kicks": [{"session": s, "reason": r} for s, r in live["kicks"].items()], "notices": notices, "bans": self.state["bans"]}

    def game_join(self, server, data):
        ticket = clean_text(data.get("ticket", ""), 500)
        if not self.central:
            return {"ok": False, "reason": "Dieser Server ist mit keiner Verwaltung verbunden"}
        if not self.access:
            return {"ok": False, "reason": "Der Systemserver ist noch nicht freigeschaltet"}
        if ticket.startswith("P1."):
            return self.join_with_pass(server, ticket)
        try:
            return self.call_central("join", {"server": server, "ticket": ticket})
        except urllib.error.HTTPError as error:
            return {"ok": False, "reason": read_reason(error)}
        except (OSError, ValueError):
            return {"ok": False, "reason": "Die Anmeldung ist gerade nicht erreichbar. Bitte versuche es gleich noch einmal."}

    def join_with_pass(self, server, ticket):
        if self.last_contact and time.monotonic() - self.last_contact < OFFLINE_SECONDS:
            return {"ok": False, "reason": "Bitte verbinde dich noch einmal"}
        try:
            found = read_pass(digest(self.access), ticket, server)
        except ValueError:
            found = None
        if not found or found[0] in self.state["bans"]:
            return {"ok": False, "reason": "Die Anmeldung ist gerade nicht erreichbar"}
        self.event(server, "notpass", "Spieler ohne Verwaltung hereingelassen")
        return {"ok": True, "account": found[0], "session": secrets.token_hex(16), "role": found[1]}

    # ------------------------------------------------------------ Bedienung mit owgctl

    def find(self, text):
        matches = [server for server, entry in self.state["servers"].items() if text in (server, entry["spec"]["name"])]
        if len(matches) != 1:
            raise Problem(f"'{text}' gibt es nicht" if not matches else f"'{text}' ist mehrdeutig, bitte die Kennung nehmen")
        return matches[0]

    def control(self, data):
        command = data.get("command")
        if command == "key":
            if not self.central:
                raise Problem("Dieser Systemserver läuft ohne Verwaltung und braucht keinen Key")
            return {"name": self.sign_in(str(data.get("key", "")))}
        if command == "zustand":
            return {"central": self.central, "allowed": self.may_run()}
        if self.central and command in ("erstellen", "start", "stop", "neustart", "sperren", "freigeben", "regeln", "loeschen"):
            raise Problem(f"Das geht nur in der Verwaltung: {self.central}/verwaltung")
        with self.lock:
            if command == "liste":
                return [{"id": server, "port": entry["port"], "state": entry["state"], "error": entry["error"], "players": len(self.get_live(server)["players"]),
                         "ticks": self.get_live(server)["status"].get("ticks", 0), "spec": entry["spec"]} for server, entry in self.state["servers"].items()]
            if command == "erstellen":
                spec = check_spec({"id": secrets.token_hex(6), "rev": 1, "name": data.get("name"), "description": data.get("description", ""),
                                   "desired": "running", "public": data.get("public", True), "settings": data.get("settings", {})})
                if any(entry["spec"]["name"] == spec["name"] for entry in self.state["servers"].values()):
                    raise Problem("Einen Server mit diesem Namen gibt es schon")
                self.add_server(spec)
                if data.get("world"):
                    source = Path(data["world"])
                    if not source.is_file():
                        del self.state["servers"][spec["id"]]
                        raise Problem(f"Spielstand fehlt: {source}")
                    (self.folder / "welten" / spec["id"]).mkdir()
                    copy_database(source, self.world_file(spec["id"]))
                self.event(spec["id"], "server", f"{spec['name']} angelegt")
                self.save()
                return {"id": spec["id"]}
            server = self.find(str(data.get("server", "")))
            spec = self.state["servers"][server]["spec"]
            if command in ("start", "stop"):
                self.change(server, desired="running" if command == "start" else "stopped")
            elif command == "neustart":
                self.change(server, desired="running", restarts=spec["restarts"] + 1)
            elif command in ("sperren", "freigeben"):
                self.change(server, locked=command == "sperren")
            elif command == "regeln":
                self.change(server, settings=check_settings({**spec["settings"], **data.get("settings", {})}), restarts=spec["restarts"] + 1)
            elif command == "loeschen":
                self.change(server, desired="deleted")
            elif command == "sichern":
                return {"file": self.backup(server, "_von-hand")}
            elif command == "sicherungen":
                return sorted(path.name for path in (self.folder / "sicherungen" / server).glob("*.db"))
            elif command == "zurueckspielen":
                self.restore(server, str(data.get("file", "")))
            else:
                raise Problem("Unbekannter Befehl")
            self.save()
            return {}


def read_reason(error):
    """Begruendung der Verwaltung aus einer Absage"""
    try:
        return str(json.loads(error.read(10000))["error"])
    except (ValueError, KeyError, TypeError, OSError):
        return "Die Anmeldung wurde abgelehnt"


def is_own_address(address):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        try:
            probe.bind((address, 0))
            return True
        except OSError:
            return False


def copy_database(source, target):
    partial = target.with_name(target.name + ".neu")
    partial.unlink(missing_ok=True)
    reader, writer = sqlite3.connect(f"file:{source}?mode=ro", uri=True, timeout=30), sqlite3.connect(partial)
    try:
        reader.backup(writer)
        if writer.execute("PRAGMA quick_check").fetchone()[0] != "ok":
            raise Problem("Der Spielstand ist beschädigt")
    finally:
        reader.close()
        writer.close()
    partial.replace(target)


def make_handler(agent):
    class Handler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"
        timeout = 60

        def log_message(self, *args):
            pass

        def do_POST(self):
            try:
                length = int(self.headers.get("Content-Length") or 0)
                if not 0 <= length <= 1024 * 1024:
                    raise Problem("Anfrage zu groß")
                data = json.loads(self.rfile.read(length) or b"{}")
                token = self.headers.get("Authorization", "").removeprefix("Bearer ").strip()
                if self.path == "/control":
                    if not hmac.compare_digest(token.encode(), agent.control_token.encode()):
                        raise PermissionError
                    status, answer = 200, agent.control(data)
                elif self.path in ("/game/status", "/game/join"):
                    server = agent.server_by_token(token)
                    status, answer = 200, (agent.game_status if self.path.endswith("status") else agent.game_join)(server, data)
                else:
                    status, answer = 404, {"error": "Gibt es nicht"}
            except Problem as problem:
                status, answer = 400, {"error": str(problem)}
            except PermissionError:
                status, answer = 401, {"error": "Kein Zugang"}
            except (ValueError, TypeError, KeyError, AttributeError):
                status, answer = 400, {"error": "Ungültige Anfrage"}
            except (OSError, sqlite3.Error, subprocess.SubprocessError) as error:
                status, answer = 500, {"error": str(error)}
            body = json.dumps(answer, ensure_ascii=False).encode()
            try:
                self.send_response(status)
                self.send_header("Content-Type", "application/json; charset=utf-8")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)
            except OSError:
                self.close_connection = True

    return Handler


def repeat(seconds, action, stop):
    """Wiederholt eine Aufgabe, bis der Agent endet. Ein Fehler steht im Protokoll und beendet sie nicht."""
    def loop():
        last = ""
        while not stop.is_set():
            try:
                action()
                last = ""
            except Exception as error:
                text = f"{action.__name__}: {type(error).__name__}: {error}"
                if text != last:  # bei einem laengeren Ausfall nur einmal melden
                    print(text, file=sys.stderr, flush=True)
                last = text
            stop.wait(seconds)
    thread = threading.Thread(target=loop, daemon=True)
    thread.start()
    return thread


def main():
    path = Path(sys.argv[1] if len(sys.argv) > 1 else os.environ.get("OWG_AGENT", Path.home() / ".config/owg/systemserver.json"))
    try:
        agent = Agent(json.loads(path.read_text(encoding="utf-8")))
    except (OSError, ValueError, KeyError, Problem) as error:
        sys.exit(f"{path}: {error}")
    stop = threading.Event()
    server = ThreadingHTTPServer(("127.0.0.1", agent.config["lausch_port"]), make_handler(agent))
    server.daemon_threads = True
    threads = [repeat(TICK_SECONDS, agent.tick, stop), repeat(60, agent.backup_due, stop)]
    if agent.central:
        threads.append(repeat(SYNC_SECONDS, agent.sync, stop))
    signal.signal(signal.SIGTERM, lambda *_: threading.Thread(target=server.shutdown).start())
    print(f"Systemserver bereit, {len(agent.state['servers'])} Spielserver, Verwaltung: {agent.central or 'keine, nur zum Testen'}", flush=True)
    if agent.central and sys.stdin.isatty():
        try:
            agent.sign_in(getpass.getpass("Key dieses Systemservers (wird nicht angezeigt): "))
        except (Problem, EOFError, KeyboardInterrupt) as problem:
            sys.exit(f"Nicht gestartet. {problem}")
    elif agent.central:
        print("Wartet auf seinen Key: owgctl key", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    stop.set()
    with agent.lock:
        agent.save()


if __name__ == "__main__":
    main()
