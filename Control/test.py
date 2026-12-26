#!/usr/bin/env python3
"""Prueft Verwaltung und Systemserver zusammen mit einem nachgemachten Spielserver, ohne Engine und ohne systemd. Dauert etwa eine Minute."""
import http.client
import json
import os
import re
import signal
import socket
import sqlite3
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))


def fake_game():
    """Verhaelt sich zum Agent wie der echte Spielserver. Steuerung ueber eine Datei neben dem Spielstand."""
    env = os.environ
    folder = Path(env["DATA_DIR"])
    sqlite3.connect(folder / f"{env['WORLD']}.db").execute("CREATE TABLE IF NOT EXISTS t (x)")
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as port:
        port.bind(("0.0.0.0", int(env["PORT"])))
        signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))
        players, log, events = [], [], []

        def call(path, data):
            request = urllib.request.Request(env["OWG_AGENT_URL"] + path, json.dumps(data).encode(), {"Authorization": "Bearer " + env["OWG_AGENT_TOKEN"]})
            return json.loads(urllib.request.urlopen(request, timeout=15).read())
        while True:
            for order in sorted(folder.glob("auftrag-*")):
                data = json.loads(order.read_text())
                order.unlink()
                if data.get("crash"):
                    os._exit(1)
                if "ticket" in data:
                    answer = call("/game/join", {"ticket": data["ticket"]})
                    if answer["ok"]:
                        players.append(answer)
                    (folder / "antwort").write_text(json.dumps(answer))
                if "event" in data:
                    events.append(data["event"])
            sent, events = events, []
            answer = call("/game/status", {"players": [{"account": p["account"], "session": p["session"]} for p in players], "ticks": 30, "events": sent})
            for kick in answer["kicks"]:
                players = [p for p in players if p["session"] != kick["session"]]
                log.append("kick " + kick["reason"])
            log += ["notiz " + text for text in answer["notices"]]
            (folder / "stand").write_text(json.dumps({"players": players, "log": log, "login": env["OWG_LOGIN"], "max": env["MAX_PLAYERS"]}))
            time.sleep(0.2)


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


def wait(what, condition, seconds=25):
    end = time.time() + seconds
    while time.time() < end:
        try:
            value = condition()
            if value:
                print("ok  ", what)
                return value
        except (OSError, KeyError, ValueError, IndexError):
            pass
        time.sleep(0.1)
    raise SystemExit(f"FEHLER: {what}")


def expect(what, value):
    if not value:
        raise SystemExit(f"FEHLER: {what}")
    print("ok  ", what)


def main():
    import systemserver as agent_module
    import zentrale
    import zentrale_kern
    import zentrale_web
    from regeln import Problem, make_pass, read_pass
    # Schneller als im Betrieb, damit der Test nicht ewig dauert
    agent_module.WARN_SECONDS, agent_module.LOCK_WARN_SECONDS, agent_module.OFFLINE_SECONDS, agent_module.REFUSED_SECONDS = 2, 1, 2, 1
    zentrale_kern.RUN_SECONDS = 3

    with tempfile.TemporaryDirectory() as name:
        folder = Path(name)
        port = free_port()
        base = f"http://127.0.0.1:{port}"
        config = {"ordner": str(folder / "z"), "geheimnis": "x" * 40, "port": port, "serverliste": str(folder / "servers.json"), "shop_kennzeichen": "laden", "ohne_https": True, "hinter_proxy": False, "versuche": 40}
        mails = []
        kern = zentrale.Kern(config["ordner"], config["geheimnis"], config["serverliste"])
        zentrale_kern.RENT_FREE_RAM_MB = 0
        service = zentrale.serve(kern, config)
        threading.Thread(target=service.serve_forever, daemon=True).start()

        def api(path, data, token="", status=200):
            request = urllib.request.Request(base + path, json.dumps(data).encode(), {"Authorization": f"Bearer {token}"})
            try:
                with urllib.request.urlopen(request, timeout=10) as response:
                    code, answer = response.status, json.loads(response.read())
            except urllib.error.HTTPError as error:
                code, answer = error.code, json.loads(error.read())
            if code != status:
                raise SystemExit(f"FEHLER: {path} lieferte {code} {answer}")
            return answer

        def rejected(values):
            try:
                kern.create_server(1, "Drei", values)
            except Problem:
                return True
            return False

        # --- Konten und Keys
        api("/v1/register", {"email": "eins@example.com", "password": "kurz"}, status=400)
        for user in ("eins", "zwei", "chef"):
            api("/v1/register", {"email": f"{user}@example.com", "password": "geheim-geheim"})
        api("/v1/register", {"email": "EINS@example.com", "password": "geheim-geheim"}, status=400)
        api("/v1/login", {"email": "eins@example.com", "password": "falsch-falsch"}, status=400)
        tokens = {user: api("/v1/login", {"email": f"{user}@example.com", "password": "geheim-geheim"})["token"] for user in ("eins", "zwei", "chef")}
        kern.set_operator("chef@example.com", True)
        keys = kern.create_keys(1, "Test")
        shop_key = api("/v1/shop/key", {"order": "B-1"}, "laden")["key"]
        expect("wiederholte Zahlungsmeldung liefert denselben Key", api("/v1/shop/key", {"order": "B-1"}, "laden")["key"] == shop_key and kern.row("SELECT count(*) FROM game_key")[0] == 2)
        api("/v1/shop/key", {"order": "B-2"}, "falsch", 401)
        api("/v1/redeem", {"key": keys[0][:-1] + ("0" if keys[0][-1] != "0" else "1")}, tokens["eins"], 400)
        expect("Key einlösen, auch klein und ohne Striche", api("/v1/redeem", {"key": keys[0].lower().replace("-", "")}, tokens["eins"])["hasGame"])
        api("/v1/redeem", {"key": keys[0]}, tokens["zwei"], 400)
        api("/v1/redeem", {"key": shop_key}, tokens["zwei"])
        dump = "\n".join(kern.db.iterdump())
        expect("Keys, Passwörter und Kennzeichen stehen nie im Klartext in der Datenbank",
               not any(secret in dump for secret in (keys[0], keys[0].replace("-", "")[3:], shop_key, "geheim-geheim", *tokens.values())))
        api("/v1/me", {}, "quatsch", 401)

        # --- Agent mit nachgemachtem Spielserver
        system_key = kern.add_host("test", "127.0.0.1")
        blocker = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        blocker.bind(("0.0.0.0", 0))
        first = blocker.getsockname()[1]
        kern.change_host(1, "test", "127.0.0.1", first, min(first + 20, 65535), 10)
        agent_config = {"ordner": str(folder / "a"), "befehl": [sys.executable, "-B", __file__, "--spiel"], "systemd": "prozess", "min_frei_mb": 0,
                        "zentrale": base, "lausch_port": free_port()}
        agent = agent_module.Agent(agent_config)
        local = agent_module.ThreadingHTTPServer(("127.0.0.1", agent_config["lausch_port"]), agent_module.make_handler(agent))
        local.daemon_threads = True
        threading.Thread(target=local.serve_forever, daemon=True).start()
        stop = threading.Event()
        agent_module.repeat(0.2, agent.tick, stop)
        agent_module.repeat(0.3, agent.sync, stop)

        server_list = lambda: json.loads((folder / "servers.json").read_text())["servers"]
        # --- Systemserver: ohne Key und ohne Ja der Verwaltung passiert nichts
        (folder / "agent.json").write_text(json.dumps(agent_config))
        ctl = lambda *args, **more: subprocess.run([sys.executable, "-B", str(HERE / "owgctl"), *args], env={**os.environ, "OWG_AGENT": str(folder / "agent.json")}, capture_output=True, text=True, check=False, **more)
        one = kern.create_server(1, "Eins", {"maxPlayers": 5})
        time.sleep(1)
        expect("ohne Key startet kein Spielserver", not agent.state["servers"] and "wartet auf seinen Key" in ctl("liste").stdout)
        try:
            kern.choose_host()
            raise SystemExit("FEHLER: ausgeschalteter Systemserver wurde gewählt")
        except Problem:
            print("ok   ein ausgeschalteter Systemserver bekommt keine Spielserver")
        for wrong, reason in ((system_key[:-1] + ("0" if system_key[-1] != "0" else "1"), "richtig geschrieben"), (keys[0], "ungültig")):
            expect(f"falscher Key: {reason}", reason in ctl("key", input=wrong).stderr and not agent.access)
        with kern.transaction() as db:
            db.execute("UPDATE host SET disabled = 1")
        expect("gesperrt: die Verwaltung sagt nein", "NEIN" in ctl("key", input=system_key).stderr)
        with kern.transaction() as db:
            db.execute("UPDATE host SET disabled = 0")
        expect("mit Key sagt sie ja", "JA" in ctl("key", input=system_key).stdout)
        wait("in der Zentrale angelegter Server erscheint in servers.json", lambda: [s for s in server_list() if s["name"] == "Eins"])
        api("/v1/agent/start", {"key": system_key, "run": "anderer"}, status=400)
        print("ok   derselbe Key läuft nicht auf zwei Rechnern zugleich")
        expect("belegter Port wird übersprungen", agent.state["servers"][one]["port"] > first)
        expect("Spielserver legt nur die Verwaltung an", "nur in der Verwaltung" in ctl("erstellen", "Zwei").stderr)
        full = kern.add_host("voll", "127.0.0.2", max_servers=1)
        api("/v1/agent/start", {"key": full, "run": "x"})
        with kern.transaction() as db:
            db.execute("UPDATE host SET info = '{\"freeRamMb\": 999999}' WHERE name = 'voll'")
        expect("die Verwaltung wählt den Systemserver mit dem meisten freien RAM", kern.choose_host() == 2)
        filler = kern.create_server(2, "Füller", {})
        expect("aber keinen, der voll ist", kern.choose_host() == 1)
        two = kern.create_server(kern.choose_host(), "Zwei", {"maxPlayers": 3})
        kern.change_server(filler, "Test", desired="deleted")
        wait("beide Server laufen mit verschiedenen Ports", lambda: len({s["port"] for s in server_list()}) == 2)
        expect("Regeln kommen beim Server an", wait("Spielserver meldet sich", lambda: json.loads((folder / f"a/welten/{two}/stand").read_text()))["max"] == "3")
        expect("ungültige Regel wird abgelehnt", all(rejected(values) for values in ({"maxPlayers": 9999}, {"ld_preload": "x"})))

        counter = iter(range(10**6))
        world = lambda server: folder / "a/welten" / server
        state = lambda server: json.loads((world(server) / "stand").read_text())

        def order(server, **data):
            number = next(counter)
            partial = world(server) / "neu"
            partial.write_text(json.dumps(data))
            partial.rename(world(server) / f"auftrag-{number:06d}")

        def join(server, ticket):
            (world(server) / "antwort").unlink(missing_ok=True)
            order(server, ticket=ticket)
            end = time.time() + 15
            while time.time() < end:
                try:
                    return json.loads((world(server) / "antwort").read_text())
                except (OSError, ValueError):
                    time.sleep(0.05)
            raise SystemExit("FEHLER: keine Antwort beim Betreten")

        def ticket(user, server, status=200):
            return api("/v1/ticket", {"address": "127.0.0.1", "port": agent.state["servers"][server]["port"]}, tokens[user], status)

        # --- Betreten, eine Verbindung je Konto
        first_ticket = ticket("eins", one)
        expect("Karte gilt nicht für einen anderen Server", not join(two, first_ticket["ticket"])["ok"])
        first_ticket = ticket("eins", one)
        expect("Betreten mit Karte", join(one, first_ticket["ticket"])["ok"])
        expect("dieselbe Karte gilt kein zweites Mal", not join(one, first_ticket["ticket"])["ok"])
        wait("Spielerzahl steht in der Liste", lambda: [s for s in server_list() if s["name"] == "Eins"][0]["players"] == 1)
        expect("zweite Anmeldung auf anderem Server", join(two, ticket("eins", two)["ticket"])["ok"])
        wait("die alte Verbindung wird getrennt", lambda: not state(one)["players"] and "anderer Stelle" in state(one)["log"][-1])
        expect("die neue bleibt", len(state(two)["players"]) == 1)
        expect("in der Datenbank steht genau eine Sitzung", kern.row("SELECT count(*) FROM session")[0] == 1)

        # --- Sperren
        expect("Betreiber kommt ohne Key herein", join(two, ticket("chef", two)["ticket"])["role"] == "operator")
        public = {user: kern.row("SELECT public FROM account WHERE email = ?", f"{user}@example.com")[0] for user in tokens}
        expect("zweiter Spieler", join(one, ticket("zwei", one)["ticket"])["ok"])
        wait("Betreiber ist gemeldet", lambda: kern.row("SELECT count(*) FROM session")[0] == 3)
        order(one, event={"kind": "ban", "text": "x", "account": public["eins"], "issuer": public["zwei"], "minutes": 0, "reason": "gemein"})
        time.sleep(1.5)
        expect("ein normaler Spieler kann nicht überall sperren", not kern.row("SELECT 1 FROM ban"))
        order(two, event={"kind": "ban", "text": "x", "account": public["zwei"], "issuer": public["chef"], "minutes": 60, "reason": "Test"})
        wait("Sperre des Betreibers wirkt auch auf einem anderen Server", lambda: not state(one)["players"] and "gesperrt" in state(one)["log"][-1])
        expect("Gesperrter bekommt keine Karte", "gesperrt" in ticket("zwei", one, 400)["error"])
        order(two, event={"kind": "unban", "text": "x", "account": public["zwei"], "issuer": public["chef"]})
        wait("Betreiber hebt auf", lambda: not kern.find_ban(3) and not kern.row("SELECT 1 FROM ban WHERE lifted_at = 0"))
        expect("danach darf er wieder", join(one, ticket("zwei", one)["ticket"])["ok"])
        api("/v1/shop/refund", {"order": "B-1"}, "laden")
        wait("nach einer Erstattung fliegt der Spieler", lambda: not state(one)["players"] and "zurückgezogen" in state(one)["log"][-1])

        # --- Notpass
        secret = agent_module.digest(agent.access)
        good = make_pass(secret, public["eins"], one, "none")
        expect("Notpass: echt, verfälscht, falscher Server", read_pass(secret, good, one) == (public["eins"], "none") and not read_pass(secret, good.replace("none", "operator"), one)
               and not read_pass(secret, good, two) and not read_pass(secret, make_pass(secret, public["eins"], one, "none", time.time() - 10**6), one))
        expect("solange die Zentrale da ist, gilt er nicht", not join(one, good)["ok"])
        agent.central = "http://127.0.0.1:9"
        time.sleep(2.5)
        expect("fällt sie aus, gilt er", join(one, good)["ok"])
        expect("eine normale Karte dann nicht", not join(one, "irgendwas")["ok"])
        agent.central = base
        wait("danach zählt wieder nur eine Verbindung", lambda: len(state(one)["players"]) + len([p for p in state(two)["players"] if p["account"] == public["eins"]]) == 1)

        # --- Sperren, Absturz, Sicherung, Loeschen
        kern.change_server(two, "Test", locked=True)
        wait("gesperrter Server warnt, geht aus und verschwindet aus der Liste", lambda: agent.state["servers"][two]["state"] == "stopped" and len(server_list()) == 1)
        expect("die Spieler wurden gewarnt", any("gesperrt" in line for line in state(two)["log"]))
        ticket("chef", two, 400)
        kern.change_server(two, "Test", locked=False)
        wait("freigegeben startet er wieder", lambda: len(server_list()) == 2)
        order(two, crash=True)
        wait("Absturz wird gemeldet", lambda: kern.row("SELECT state FROM server WHERE id = ?", two)[0] == "crashed")
        kern.change_server(two, "Test", restart=True)
        wait("Neustart in der Verwaltung hilft", lambda: kern.row("SELECT state FROM server WHERE id = ?", two)[0] == "ready")
        backup = ctl("sichern", "Eins").stdout.strip()
        expect("Sicherung bei laufendem Server", (folder / "a/sicherungen" / one / backup).exists())
        expect("Zurückspielen nur bei gestopptem Server", ctl("zurueckspielen", "Eins", backup).returncode != 0)
        expect("Pfade außerhalb sind nicht möglich", ctl("zurueckspielen", "Eins", "../../../z/zentrale.db").returncode != 0)
        kern.change_server(one, "Test", desired="stopped")
        wait("gestoppt", lambda: agent.state["servers"][one]["state"] == "stopped")
        expect("zurückgespielt", ctl("zurueckspielen", "Eins", backup).returncode == 0)
        kern.change_server(one, "Test", desired="deleted")
        wait("gelöscht, der Spielstand liegt im Papierkorb", lambda: one not in agent.state["servers"] and list((folder / "a/papierkorb").glob(f"{one}-*")))
        with kern.transaction() as db:
            db.execute("UPDATE server SET paid_until = 1 WHERE id = ?", (two,))
        kern.clean_up()
        wait("abgelaufene Miete sperrt den Server", lambda: agent.state["servers"][two]["spec"]["locked"] and agent.state["servers"][two]["state"] == "stopped")

        # --- Key beim ersten Start, spaeter mit E-Mail gesichert
        fresh = kern.create_keys(1, "Erststart")[0]
        api("/v1/activate", {"key": "OWG-" + "-".join(["AAAAA"] * 5)}, status=400)
        active = api("/v1/activate", {"key": fresh})
        expect("Key beim ersten Start genügt", active["hasGame"] and active["email"] == "")
        expect("derselbe Key führt auf jedem Rechner zum selben Konto", api("/v1/activate", {"key": fresh})["account"] == active["account"])
        api("/v1/activate", {"key": shop_key}, status=400)
        api("/v1/register", {"email": "neu@example.com", "password": "geheim-geheim", "key": fresh})
        expect("mit E-Mail gesichert ist es noch dasselbe Konto", api("/v1/login", {"email": "neu@example.com", "password": "geheim-geheim"})["account"] == active["account"])
        api("/v1/activate", {"key": fresh}, status=400)

        # --- Server mieten
        kern.mailer = lambda *mail: mails.append(mail)
        rent = {"order": "M-1", "email": "mieter@example.com", "name": "Mietwelt", "days": 30, "settings": {"maxPlayers": 8}}
        api("/v1/shop/server", {**rent, "days": 0}, "laden", 400)
        rented = api("/v1/shop/server", rent, "laden")["server"]
        expect("wiederholte Meldung legt keinen zweiten an", api("/v1/shop/server", rent, "laden")["server"] == rented)
        ready = wait("gemieteter Server startet von selbst", lambda: (lambda s: s["ready"] and s)(api("/v1/shop/server/status", {"order": "M-1"}, "laden")))
        wait("und die Adresse geht per Mail an den Mieter", lambda: [m for m in mails if m[0] == "mieter@example.com" and ready["address"] in m[2]])
        before = ready["paidUntil"]
        for _ in range(2):
            after = api("/v1/shop/server/renew", {"order": "M-1", "payment": "Z-2", "days": 30}, "laden")["paidUntil"]
        expect("eine Verlängerung zählt nur einmal", after == before + 30 * 86400)
        kern.mailer = None
        api("/v1/register", {"email": "mieter@example.com", "password": "geheim-geheim"})
        expect("mit derselben Adresse gehört der Server dem neuen Konto", kern.row("SELECT owner FROM server WHERE id = ?", rented)[0])
        api("/v1/shop/server/cancel", {"order": "M-1"}, "laden")
        wait("gekündigt geht er aus", lambda: agent.state["servers"][rented]["state"] == "stopped")

        # --- Neuer Key, Neustart, Umzug
        everything = "".join(path.read_text(errors="replace") for path in (*(folder / "a").rglob("*"), *(folder / "z").rglob("*")) if path.is_file())
        expect("Key und Zugang sind nirgends gespeichert", not any(secret in everything for secret in (system_key, system_key.replace("-", "")[6:], agent.access)))
        expect("aber die Datenbank kennt den Systemserver", kern.row("SELECT key_hash FROM host WHERE id = 1")[0] in everything)
        kern.assign_owner(two, "", 0)
        kern.change_server(two, "Test", locked=False)
        wait("Spielserver läuft", lambda: agent.state["servers"][two]["state"] == "ready")
        new_key = kern.renew_host_key(1)
        wait("neuer Key: der Zugang endet sofort", lambda: not agent.access)
        expect("der Spielserver läuft trotzdem weiter", agent.backend.state(two)[0] == "active")
        expect("der alte Key gilt nicht mehr, der neue schon", ctl("key", input=system_key).returncode != 0 and ctl("key", input=new_key).returncode == 0)
        restarted = agent_module.Agent(agent_config)
        expect("nach einem Neustart will er den Key wieder", not restarted.access and not restarted.may_run())
        expect("derselbe Rechner darf sofort wieder starten", restarted.sign_in(new_key) == "test")
        wait("der vorige Lauf ist damit beendet", lambda: not agent.access)
        ctl("key", input=new_key)
        moved = agent_module.Agent({**agent_config, "ordner": str(folder / "umzug")})
        stop.set()
        time.sleep(3.5)
        moved.sign_in(new_key)
        moved.sync()
        moved.tick()
        expect("auf einem neuen Rechner entsteht nie unbemerkt eine leere Welt", "Spielstand fehlt" in moved.state["servers"][two]["error"] and not moved.backend.running)

        # --- Weboberflaeche
        secret = zentrale_web.new_totp()
        kern.add_staff("boss", "sehr-geheim-hier", secret)

        def web(path, form=None, cookie=""):
            connection = http.client.HTTPConnection("127.0.0.1", port, timeout=10)
            connection.request("POST" if form is not None else "GET", path, urllib.parse.urlencode(form) if form is not None else None, {"Cookie": f"sitzung={cookie}"})
            response = connection.getresponse()
            return response.status, response.read().decode(), response.getheader("Set-Cookie", "")
        code = zentrale_web.totp_code(secret, int(time.time()) // 30)
        login = {"action": "login", "name": "boss", "password": "sehr-geheim-hier", "code": code}
        expect("Verwaltung ohne Code gibt es nicht", web("/verwaltung", {**login, "code": "000000" if code != "000000" else "111111"})[0] == 200)
        status, _, cookie = web("/verwaltung", login)
        cookie = re.search(r"sitzung=([^;]+)", cookie)[1]
        expect("Anmeldung an der Verwaltung", status == 303 and "Ereignisse" in web("/verwaltung", cookie=cookie)[1])
        expect("derselbe Code gilt nicht zweimal", web("/verwaltung", login)[0] == 200)
        csrf = re.search(r'name="csrf" value="(\w+)"', web("/verwaltung", cookie=cookie)[1])[1]
        expect("Entwickler-Code gilt nicht, solange er aus ist", web("/verwaltung", {**login, "code": "123123"})[0] == 200)
        kern.set_setting("devcode", "an")
        expect("eingeschaltet gilt er immer wieder", all(web("/verwaltung", {**login, "code": "123123"})[0] == 303 for _ in range(2)))
        expect("aber nie ohne richtiges Passwort", web("/verwaltung", {**login, "code": "123123", "password": "falsch-falsch"})[0] == 200)
        expect("die Seite warnt", "123123 ist eingeschaltet" in web("/verwaltung", cookie=cookie)[1])
        web("/verwaltung", {"action": "devcode_off", "csrf": csrf}, cookie)
        expect("und schaltet ihn ab", web("/verwaltung", {**login, "code": "123123"})[0] == 200)
        system = {"csrf": csrf, "name": "System B", "address": "10.0.0.5", "firstPort": "8000", "lastPort": "8010", "maxServers": "3"}
        shown = web("/verwaltung", {**system, "action": "host_add"}, cookie)[1]
        expect("Systemserver im Browser anlegen", re.search(r"SYSTEM(-[0-9A-Z]{5}){5}", shown) and "10.0.0.5" in shown)
        host = str(kern.row("SELECT id FROM host WHERE name = 'System B'")[0])
        web("/verwaltung", {**system, "action": "host_save", "id": host, "address": "10.0.0.6"}, cookie)
        expect("und bearbeiten", kern.row("SELECT address FROM host WHERE id = ?", host)[0] == "10.0.0.6")
        expect("ungültige Ports werden abgelehnt", "ungültig" in web("/verwaltung", {**system, "action": "host_save", "id": host, "lastPort": "7"}, cookie)[1])
        web("/verwaltung", {"action": "server_add", "csrf": csrf, "host": "0", "name": "Automatisch", "maxPlayers": "4"}, cookie)
        expect("Spielserver im Browser anlegen, die Verwaltung sucht den Systemserver aus", kern.row("SELECT 1 FROM server WHERE spec LIKE '%Automatisch%'"))
        expect("ohne Formularkennzeichen passiert nichts", "noch einmal" in web("/verwaltung", {"action": "keys_add", "count": "1"}, cookie)[1])
        expect("Keys erzeugen im Browser", "OWG-" in web("/verwaltung", {"action": "keys_add", "count": "2", "csrf": csrf}, cookie)[1])
        nasty = "<script>alert(1)</script>"
        expect("fremder Text wird entschärft", nasty not in web("/verwaltung", {"action": "keys_add", "count": "1", "note": nasty, "csrf": csrf}, cookie)[1])
        send = lambda **form: web("/verwaltung", {"csrf": csrf, **form}, cookie)[1]
        # --- Bereiche der Verwaltung und oeffentliche Webseite
        kern.create_keys(1, nasty)
        for section in zentrale_web.SECTIONS:
            status, text, _ = web(f"/verwaltung?seite={section}&suche=" + urllib.parse.quote(nasty), cookie=cookie)
            expect(f"Bereich {section}", status == 200 and "Ereignisse" in text and nasty not in text)
        expect("Suche findet ein Konto", "eins@example.com" in web("/verwaltung?seite=spieler&suche=EINS@", cookie=cookie)[1] and "eins@example.com" not in web("/verwaltung?seite=spieler&suche=niemand", cookie=cookie)[1])
        expect("Webseite ist anfangs zu", "Hier entsteht etwas" in web("/epochen")[1] and "Vorschau" in web("/epochen", cookie=cookie)[1])
        expect("ohne Impressum lässt sie sich nicht öffnen", "Impressum" in send(action="site_open") and "Hier entsteht" in web("/")[1])
        texts = {"action": "site_save", "name": nasty, "motto": nasty, "beschreibung": nasty, "kaufen": nasty, "impressum": "Zeile 1\nZeile 2", "datenschutz": nasty}
        expect("Shop nur mit https", "https://" in send(**texts, kaufadresse="javascript:alert(1)"))
        send(**texts, kaufadresse="https://shop.example.com/x")
        send(action="news_save", title=nasty, text=nasty, visible="1")
        send(action="news_save", title="Geheim", text="noch nicht", visible="")
        send(action="site_open")
        for path in ("/", "/epochen", "/bilder", "/server", "/neues", "/kaufen", "/impressum", "/datenschutz"):
            status, text, _ = web(path)
            expect(f"Webseite {path}", status == 200 and "Hier entsteht" not in text and "Vorschau" not in text and nasty not in text and "Geheim" not in text)
        expect("Zeilen im Impressum bleiben", "Zeile 1\nZeile 2" in web("/impressum")[1])
        (folder / "z" / "bilder").mkdir()
        (folder / "z" / "bilder" / "Mein Dorf.png").write_bytes(b"bild")
        expect("eigene Bilder erscheinen", "Mein Dorf" in web("/bilder")[1] and web("/bilder/Mein%20Dorf.png")[1] == "bild")
        expect("andere Dateien bleiben unerreichbar", all(web(path)[0] == 404 for path in ("/bilder/../zentrale.db", "/bilder/..%2Fzentrale.db", "/web/x/../zentrale.py", "/web/x/zentrale.py", "/zentrale.db")))
        expect("Stil wird ausgeliefert", "Verwaltung" in web("/web/alt/stil.css")[1])
        old_list = json.dumps({"version": 1, "servers": [{"name": "Von Hand", "address": "10.10.1.1", "port": 7777, "mode": "War", "region": "DE"}]})
        expect("vorhandene servers.json einlesen", "1 neue" in send(action="listed_import", text=old_list) and "Von Hand" in (folder / "servers.json").read_text())
        expect("noch einmal eingelesen verdoppelt nichts", "0 neue" in send(action="listed_import", text=old_list))
        expect("Unsinn wird abgelehnt", "keine gültige" in send(action="listed_import", text="[1]"))
        entry = {"action": "listed_save", "name": "Umbenannt", "address": "10.10.1.1", "port": "7777", "maxPlayers": "20"}
        send(**entry, id="1", visible="1")
        expect("bearbeiten", [s for s in server_list() if s["address"] == "10.10.1.1"][0]["maxPlayers"] == 20)
        expect("dieselbe Adresse geht nur einmal", "steht schon" in send(**entry))
        send(**entry, id="1")
        expect("ausblenden", "Umbenannt" not in (folder / "servers.json").read_text())
        send(action="listed_delete", id="1")
        expect("entfernen", not kern.row("SELECT 1 FROM listed"))
        status, _, player = web("/konto", {"action": "login", "email": "eins@example.com", "password": "geheim-geheim"})
        player = re.search(r"sitzung=([^;]+)", player)[1]
        expect("Kontoseite", "freigeschaltet" in web("/konto", cookie=player)[1])
        expect("ein Spieler sieht die Verwaltung nicht", "Ereignisse" not in web("/verwaltung", cookie=player)[1])
        csrf = re.search(r'name="csrf" value="(\w+)"', web("/konto", cookie=player)[1])[1]
        expect("und steuert keine fremden Server", "gehört dir nicht" in web("/konto", {"action": "server_stop", "id": two, "csrf": csrf}, player)[1])
        kern.change_server(two, "Test", locked=False)
        kern.assign_owner(two, "eins@example.com", 0)
        expect("Mieter steuert seinen eigenen", "Erledigt" in web("/konto", {"action": "server_settings", "id": two, "csrf": csrf, "name": "Mein Reich", "maxPlayers": "200", "pvp": "Off"}, player)[1])
        spec = json.loads(kern.row("SELECT spec FROM server WHERE id = ?", two)[0])
        expect("aber nicht die bezahlten Plätze", spec["settings"]["maxPlayers"] == 3 and spec["settings"]["pvp"] == "Off" and spec["name"] == "Mein Reich")
        for _ in range(42):
            answer = web("/konto", {"action": "login", "email": "eins@example.com", "password": "falsch-falsch"})[1]
        expect("Passwortraten wird gebremst", "Zu viele Versuche" in answer)
        try:
            kern.redeem(1, "OWG-" + "-".join(["AAAAA"] * 5))
            raise SystemExit("FEHLER: Key mit falschem Prüfzeichen")
        except Problem:
            pass
        stop.set()
        time.sleep(0.5)
        for process in agent.backend.running.values():
            process.kill()
        blocker.close()
    print("Alles in Ordnung")


if __name__ == "__main__":
    fake_game() if "--spiel" in sys.argv else main()
