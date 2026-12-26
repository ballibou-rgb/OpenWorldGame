"""Webseiten der Zentrale: /verwaltung fuer uns, /konto fuer Spieler und Mieter. Reines HTML ohne JavaScript."""
import base64
import hashlib
import hmac
import json
import secrets
import struct
import time
from html import escape
from urllib.parse import quote

from regeln import SETTINGS, Problem, clean_text, digest
from zentrale_kern import HOST_SECONDS, NOBODY, check_password, now
from zentrale_seite import FIELDS, VERSION, Site, html, scene

HOST_FIELDS = ("name", "address", "firstPort", "lastPort", "maxServers")
STATES = {"new": "wird angelegt", "starting": "startet", "ready": "bereit", "stopping": "fährt herunter", "stopped": "aus", "crashed": "abgestürzt", "deleted": "gelöscht",
          "refused": "abgelehnt"}


SECTIONS = {"uebersicht": "Übersicht", "spielserver": "Spielserver", "systemserver": "Systemserver", "serverliste": "Serverliste", "spieler": "Spieler",
            "keys": "Keys", "sperren": "Sperren", "webseite": "Webseite", "ereignisse": "Ereignisse"}


def note(message, good):
    return f'<div class="meldung {"good" if good else "bad"}" role="status">{escape(message)}</div>' if message else ""


def page(title, body, message="", good=False):
    """Seite fuer Spieler und Anmeldung, mit Hintergrund aus dem Spiel"""
    return html(title, scene("medieval") + '<header class="kopf"><a class="name" href="/">Zur Webseite</a></header>'
                + f'<main class="inhalt schmal"><h1>{escape(title)}</h1>{note(message, good)}{body}</main>', hidden=True)


def box(title, body):
    return f'<section class="box breit"><h2>{escape(title)}</h2>{body}</section>'


def table(head, rows):
    if not rows:
        return '<p class="matt">Noch nichts da.</p>'
    return '<div class="rollen"><table><tr>' + "".join(f"<th>{escape(h)}</th>" for h in head) + "</tr>" + "".join(
        "<tr>" + "".join(f'<td{f" data-l=\"{escape(h)}\"" if h else ""}>{cell}</td>' for h, cell in zip(head, row)) + "</tr>" for row in rows) + "</table></div>"


def when(seconds):
    return time.strftime("%d.%m.%Y %H:%M", time.localtime(seconds)) if seconds else "-"


def totp_code(secret, step):
    mac = hmac.new(base64.b32decode(secret), struct.pack(">Q", step), hashlib.sha1).digest()
    offset = mac[-1] & 15
    return f"{(struct.unpack('>I', mac[offset:offset + 4])[0] & 0x7FFFFFFF) % 10**6:06d}"


DEV_CODE = "123123"  # nur wenn eingeschaltet, siehe zentrale.py devcode


class Web:
    def __init__(self, kern, site=None):
        self.kern = kern
        self.site = site or Site(kern, "bilder")

    # Jedes Formular traegt ein Kennzeichen der eigenen Sitzung. Fremde Seiten koennen damit nichts ausloesen.
    @staticmethod
    def csrf(token):
        return digest(f"formular:{token}")

    def form(self, token, action, button, fields="", **hidden):
        inputs = "".join(f'<input type="hidden" name="{escape(k)}" value="{escape(str(v))}">' for k, v in hidden.items())
        return (f'<form method="post"><input type="hidden" name="csrf" value="{self.csrf(token)}"><input type="hidden" name="action" value="{action}">'
                f"{inputs}{fields}<button>{escape(button)}</button></form>")

    # ------------------------------------------------------------ Anmeldung

    def staff_login(self, form):
        entry = self.kern.row("SELECT * FROM staff WHERE name = ?", form.get("name", ""))
        valid = check_password(form.get("password", "")[:200], entry["password"] if entry else NOBODY)
        step = int(time.time()) // 30
        used = next((s for s in (step - 1, step, step + 1) if entry and s > entry["last_code"]
                     and hmac.compare_digest(totp_code(entry["totp"], s), form.get("code", "").strip().rjust(6, "0")[:6])), None)
        if entry and valid and used is None and self.kern.setting("devcode") == "an" and form.get("code", "").strip() == DEV_CODE:
            self.kern.log("anmeldung", f"{entry['name']} mit dem Entwickler-Code")
            return self.kern.open_web_session(staff=entry["name"])
        if not entry or not valid or used is None:
            self.kern.log("fehler", "Anmeldung an der Verwaltung fehlgeschlagen")
            raise Problem("Name, Passwort oder Code stimmt nicht")
        with self.kern.transaction() as db:  # jeder Code gilt nur einmal
            db.execute("UPDATE staff SET last_code = ? WHERE name = ?", (used, entry["name"]))
        return self.kern.open_web_session(staff=entry["name"])

    def login_page(self, kind, message=""):
        if kind == "verwaltung":
            fields = '<label>Name <input name="name" autocomplete="username"></label><label>Passwort <input name="password" type="password"></label><label>Code <input name="code" inputmode="numeric" autocomplete="one-time-code"></label>'
            return page("Verwaltung", f'<form method="post" class="box breit">{fields}<button name="action" value="login">Anmelden</button></form>', message)
        mail = '<label>E-Mail <input name="email" type="email" autocomplete="username"></label>'
        password = '<label>Passwort (mindestens 10 Zeichen) <input name="password" type="password"></label>'
        body = (f'<form method="post" class="box breit"><h2>Anmelden</h2>{mail}{password}<button name="action" value="login">Anmelden</button></form>'
                f'<form method="post" class="box breit"><h2>Neues Konto</h2>{mail}{password}<label>Key, falls du schon damit gespielt hast <input name="key" size="36" placeholder="OWG-..."></label><button name="action" value="register">Konto anlegen</button></form>'
                f'<form method="post" class="box breit"><h2>Code aus der Mail</h2>{mail}<label>Code <input name="code"></label>'
                '<label>Neues Passwort, nur wenn du es vergessen hast <input name="password" type="password"></label>'
                '<button name="action" value="code">Bestätigen</button> <button name="action" value="send">Code neu schicken</button></form>')
        return page("Dein Konto", body, message)

    # ------------------------------------------------------------ Verwaltung

    def staff_page(self, token, message="", good=False, section="uebersicht", search=""):
        section = section if section in SECTIONS else "uebersicht"
        problems = self.problems()
        counts = {"uebersicht": len(problems)}
        links = "".join(f'<a href="/verwaltung?seite={key}"{" aria-current=page" if key == section else ""}>{label}{f"<span class=zahl>{counts[key]}</span>" if counts.get(key) else ""}</a>'
                        for key, label in SECTIONS.items())
        warning = ""
        if self.kern.setting("devcode") == "an":
            warning = ('<div class="meldung bad">Der Entwickler-Code 123123 ist eingeschaltet: Nur das Passwort schützt diese Seite. ' + self.form(token, "devcode_off", "Ausschalten") + "</div>")
        content = self.players_section(token, search) if section == "spieler" else getattr(self, f"{section}_section")(token)
        menu = (f'<nav class="menue"><div class="marke"><img src="/web/{VERSION}/wappen-norse.webp" alt="">{escape(self.site.values()["name"])}</div>{links}'
                + self.form(token, "logout", "Abmelden") + "</nav>")
        return html(f"{SECTIONS[section]} | Verwaltung", f'<div class="verwaltung">{menu}<main class="arbeit"><h1>{SECTIONS[section]}</h1>{warning}{note(message, good)}{content}</main></div>', hidden=True)

    def host_rows(self):
        return self.kern.rows("SELECT * FROM host ORDER BY name")

    def server_rows(self):
        return self.kern.rows("SELECT server.*, host.name AS host_name, host.address, host.seen_at, account.email FROM server JOIN host ON host.id = server.host "
                              "LEFT JOIN account ON account.id = server.owner WHERE server.state <> 'deleted' ORDER BY host.name, server.created_at")

    def problems(self):
        """Wo es gerade klemmt: (Text, Bereich)"""
        found = [(f'Systemserver {row["name"]} ist aus' if row["seen_at"] else f'Systemserver {row["name"]} wurde noch nie gestartet', "systemserver")
                 for row in self.host_rows() if not row["disabled"] and row["seen_at"] <= now() - HOST_SECONDS]
        for row in self.server_rows():
            spec, error = json.loads(row["spec"]), json.loads(row["status"]).get("error", "")
            if error or row["state"] in ("crashed", "refused"):
                found.append((f'Spielserver {spec["name"]}: {error or STATES[row["state"]]}', "spielserver"))
        return found

    def uebersicht_section(self, token):
        kern = self.kern
        hosts, servers = self.host_rows(), self.server_rows()
        alive = [row for row in hosts if row["seen_at"] > now() - HOST_SECONDS]
        ready = [row for row in servers if row["state"] == "ready" and row["seen_at"] > now() - HOST_SECONDS]
        values = (("Spieler online", kern.row("SELECT count(*) FROM session")[0]), ("Konten", kern.row("SELECT count(*) FROM account")[0]),
                  ("Spielserver bereit", f"{len(ready)} / {len(servers)}"), ("Systemserver an", f"{len(alive)} / {len(hosts)}"),
                  ("Freie Keys", kern.row("SELECT count(*) FROM game_key WHERE state = 'free'")[0]))
        problems = "".join(f'<li class="bad"><a href="/verwaltung?seite={section}">{escape(str(text))}</a></li>' for text, section in self.problems())
        return ('<div class="werte">' + "".join(f'<div class="box"><b>{value}</b>{label}</div>' for label, value in values) + "</div>"
                + box("Wo es klemmt", f"<ul>{problems}</ul>" if problems else '<p class="good">Alles läuft.</p>')
                + box("Rechner", table(["Name", "Adresse", "Zustand", "Frei"], [self.host_cells(row) for row in hosts])) + box("Zuletzt passiert", self.event_table(8)))

    @staticmethod
    def host_cells(row):
        info = json.loads(row["info"])
        alive = row["seen_at"] > now() - HOST_SECONDS
        state = "gesperrt" if row["disabled"] else "läuft" if alive else "aus seit " + when(row["seen_at"]) if row["seen_at"] else "noch nie gestartet"
        free = f'{info["freeRamMb"]} MB RAM, {info.get("freeDiskGb", "?")} GB Platte' if "freeRamMb" in info else "-"
        return [escape(row["name"]), escape(row["address"]), f'<span class="{"good" if alive and not row["disabled"] else "bad"}">{state}</span>', escape(free)]

    def systemserver_section(self, token):
        rows = [self.host_cells(row) + [f'<details><summary>Bearbeiten</summary>{self.form(token, "host_save", "Speichern", self.host_fields(row), id=row["id"])}'
                                        + self.form(token, "host_key", "Neuen Key erzeugen, der alte wird ungültig", id=row["id"]) + "</details>"
                                        + self.form(token, "host_toggle", "Freigeben" if row["disabled"] else "Sperren", id=row["id"])] for row in self.host_rows()]
        return (box("Rechner, auf denen Spielserver laufen", "<p>Beim Starten will jeder seinen Key und fragt hier um Erlaubnis.</p>" + table(["Name", "Adresse", "Zustand", "Frei", ""], rows))
                + box("Neuer Systemserver", self.form(token, "host_add", "Anlegen und Key erzeugen", self.host_fields())))

    def spielserver_section(self, token):
        options = "".join(f'<option value="{row["id"]}">{escape(row["name"])}</option>' for row in self.host_rows())
        fields = (f'<label>Name <input name="name"></label><label>Plätze <input name="maxPlayers" size="4" value="16"></label>'
                  f'<label>Rechner <select name="host"><option value="0">automatisch wählen</option>{options}</select></label>')
        return (box("Alle Spielserver", table(["Name", "Adresse", "Zustand", "Spieler", "Mieter", ""], [self.server_row(token, row, staff=True) for row in self.server_rows()]))
                + box("Neuer Spielserver", self.form(token, "server_add", "Spielserver erstellen", fields)))

    def players_section(self, token, search):
        kern = self.kern
        wanted = clean_text(search, 200)
        digits = wanted.replace("-", "").upper()
        rows = kern.rows("SELECT account.*, session.server AS playing FROM account LEFT JOIN session ON session.account = account.id "
                         "WHERE ? = '' OR instr(lower(coalesce(email, '')), lower(?)) > 0 OR (? <> '' AND instr(public, ?) = 1) "
                         "ORDER BY session.started_at IS NULL, account.created_at DESC LIMIT 100", wanted, wanted, digits, digits)
        cells = []
        for row in rows:
            ban = kern.find_ban(row["id"])
            number = "-".join(row["public"][i:i + 4] for i in range(0, 20, 4))
            state = '<span class="bad">gesperrt</span>' if ban else '<span class="good">spielt gerade</span>' if row["playing"] else "Spiel freigeschaltet" if kern.has_game(row["id"]) else "ohne Spiel"
            action = (self.form(token, "unban", "Sperre aufheben", account=row["id"]) if ban else
                      f'<details><summary>Sperren</summary>{self.form(token, "ban", "Überall sperren", self.ban_fields(), who=row["public"])}</details>')
            cells.append([escape(row["email"] or "-"), f'<span class="mono">{number}</span>', state, when(row["created_at"]), action])
        return (f'<form method="get" class="reihe box"><input type="hidden" name="seite" value="spieler"><label style="margin:0">E-Mail oder Kontonummer <input name="suche" value="{escape(wanted)}"></label><button>Suchen</button></form>'
                + box("Konten", table(["E-Mail", "Kontonummer", "Zustand", "Seit", ""], cells) + '<p class="matt">Höchstens 100 Einträge, die Suche findet alle.</p>'))

    @staticmethod
    def ban_fields():
        return '<label>Stunden, leer = dauerhaft <input name="hours" size="5"></label><label>Grund, den der Spieler sieht <input name="reason"></label>'

    def keys_section(self, token):
        names = {"free": "frei", "used": "eingelöst", "revoked": "zurückgezogen"}
        return (box("Neue Keys", self.form(token, "keys_add", "Keys erzeugen", '<label>Anzahl <input name="count" size="4" value="1"></label><label>Notiz <input name="note"></label>'))
                + box("Die letzten 100", table(["Ende", "Zustand", "Notiz", "Bestellung", "Konto", ""], [
                    ["…" + escape(row["hint"]), names[row["state"]], escape(row["note"]), escape(row["order_id"] or ""), escape(row["email"] or ""),
                     "" if row["state"] == "revoked" else self.form(token, "key_revoke", "Zurückziehen", hash=row["hash"])]
                    for row in self.kern.rows("SELECT game_key.*, email FROM game_key LEFT JOIN account ON account.id = account ORDER BY game_key.created_at DESC LIMIT 100")])))

    def sperren_section(self, token):
        banned = self.kern.rows("SELECT ban.*, email, public FROM ban JOIN account ON account.id = ban.account WHERE lifted_at = 0 AND (ends_at = 0 OR ends_at > ?) ORDER BY ban.created_at DESC", now())
        return (box("Überall gesperrt", table(["Konto", "Grund", "Von", "Bis", ""], [
            [escape(row["email"] or row["public"][:20]), escape(row["reason"]), escape(row["issuer"]), when(row["ends_at"]) if row["ends_at"] else "dauerhaft",
             self.form(token, "unban", "Aufheben", account=row["account"])] for row in banned]))
                + box("Neue Sperre", "<p>Gilt sofort auf allen Servern.</p>" + self.form(token, "ban", "Sperren", '<label>E-Mail oder Kontonummer <input name="who"></label>' + self.ban_fields())))

    def serverliste_section(self, token):
        return self.listed_box(token)

    def ereignisse_section(self, _token):
        return box("Die letzten 200", self.event_table(200))

    def event_table(self, limit):
        return table(["Zeit", "Art", "Was"], [[when(row["at"]), escape(row["kind"]), escape(row["text"])] for row in self.kern.rows("SELECT * FROM event ORDER BY id DESC LIMIT ?", limit)])

    def webseite_section(self, token):
        site = self.site
        values, missing = site.values(), site.missing()
        if site.is_public():
            state = '<p class="good">Die Webseite ist für alle sichtbar.</p>' + self.form(token, "site_close", "Wieder verstecken")
        else:
            state = ("<p>Besucher sehen nur eine Ankündigung. Du siehst schon alles: <a href=\"/\">Vorschau öffnen</a></p>"
                     + (f'<p class="bad">Vor dem Freigeben fehlt noch: {" und ".join(missing)}</p>' if missing else self.form(token, "site_open", "Webseite freigeben")))
        fields = "".join(f"<label>{escape(label)} " + (f'<textarea name="{name}" rows="6">{escape(values[name])}</textarea>' if many else f'<input name="{name}" value="{escape(values[name])}">') + "</label>"
                         for name, (label, _, many) in FIELDS.items())

        def news_form(row=None):
            shown = '<label><input type="checkbox" name="visible" value="1"' + (" checked" if not row or row["visible"] else "") + "> sichtbar</label>"
            return self.form(token, "news_save", "Speichern", f'<label>Überschrift <input name="title" value="{escape(row["title"]) if row else ""}"></label>'
                             f'<label>Text <textarea name="text" rows="6">{escape(row["text"]) if row else ""}</textarea></label>{shown}', id=row["id"] if row else "")
        news = [[when(row["at"]), escape(row["title"]), "ja" if row["visible"] else "nein", f'<details><summary>Bearbeiten</summary><div class="breit">{news_form(row)}</div></details>'
                 + self.form(token, "news_delete", "Löschen", id=row["id"])] for row in self.kern.rows("SELECT * FROM news ORDER BY at DESC, id DESC LIMIT 50")]
        pictures = ", ".join(map(escape, site.picture_names())) or "noch keine"
        return (box("Zustand", state) + box("Neuigkeiten", table(["Zeit", "Überschrift", "Sichtbar", ""], news) + f'<details><summary>Neue Nachricht</summary><div class="breit">{news_form()}</div></details>')
                + box("Bilder", f'<p>JPG, PNG oder WebP in diesen Ordner auf dem Webserver legen, der Dateiname wird zur Bildunterschrift:</p><p class="mono">{escape(str(site.pictures))}</p><p>Darin liegt: {pictures}</p>')
                + box("Name und Texte", f'<div class="breit">{self.form(token, "site_save", "Speichern", fields)}</div>'))

    @staticmethod
    def host_fields(row=None):
        config = json.loads(row["config"]) if row else {"firstPort": 7777, "lastPort": 7876, "maxServers": 10}
        name, address = (row["name"], row["address"]) if row else ("", "")
        return (f'<label>Name <input name="name" value="{escape(name)}"></label><label>IP oder Adresse für Spieler <input name="address" value="{escape(address)}"></label>'
                f'<label>Ports von <input name="firstPort" size="6" value="{config["firstPort"]}"> bis <input name="lastPort" size="6" value="{config["lastPort"]}"></label>'
                f'<label>Höchstens <input name="maxServers" size="4" value="{config["maxServers"]}"> Spielserver</label>')

    def listed_box(self, token):
        """Serverliste ansehen, einlesen und Eintraege von Hand bearbeiten"""
        rows = []
        for row in self.kern.rows("SELECT * FROM listed ORDER BY id"):
            entry = json.loads(row["entry"])
            rows.append([escape(entry["name"]), escape(f'{entry["address"]}:{entry["port"]}'), "ja" if row["visible"] else "nein",
                         f'<details><summary>Bearbeiten</summary>{self.listed_form(token, entry, row["visible"], row["id"])}</details>' + self.form(token, "listed_delete", "Entfernen", id=row["id"])])
        current = json.dumps(self.kern.server_list(), ensure_ascii=False, indent=1)
        return ('<div class="box breit"><h2>Serverliste (servers.json)</h2><p>Spielserver von oben stehen von selbst darin, sobald sie bereit sind. Hier kommen Einträge von Hand dazu.</p>'
                + table(["Name", "Adresse", "Sichtbar", ""], rows)
                + f'<details><summary>Neuer Eintrag</summary>{self.listed_form(token, {}, True)}</details>'
                + "<details><summary>Vorhandene servers.json einlesen</summary>"
                + self.form(token, "listed_import", "Einlesen", '<textarea name="text" rows="12" cols="80" placeholder="Inhalt der Datei hier einfügen"></textarea><br>') + "</details>"
                + f'<details><summary>So sieht die Datei gerade aus</summary><div class="mono">{escape(current)}</div></details></div>')

    def listed_form(self, token, entry, visible, listed_id=""):
        def text(name, label, size=30, default=""):
            return f'<label>{label} <input name="{name}" size="{size}" value="{escape(str(entry.get(name, default)))}"></label>'

        def choice(name, label, values, default):
            return f'<label>{label} <select name="{name}">' + "".join(
                f'<option{" selected" if value == entry.get(name, default) else ""}>{value}</option>' for value in values) + "</select></label>"
        fields = (text("name", "Name") + text("description", "Beschreibung", 60) + text("address", "Adresse") + text("port", "Port", 6, 7777)
                  + choice("mode", "Modus", SETTINGS["pvp"][2], "War") + text("warDelayMinutes", "Vorlauf bei Krieg in Minuten", 6, 30)
                  + choice("epochs", "Epochen", ("Mixed", *SETTINGS["epoch"][2]), "Mixed") + text("maxPlayers", "Plätze", 6, 16)
                  + text("resourceMultiplier", "Rohstoff-Faktor", 6, 1.0) + text("region", "Region", 6, "DE")
                  + f'<label><input type="checkbox" name="visible" value="1"{" checked" if visible else ""}> in der Liste zeigen</label>')
        return self.form(token, "listed_save", "Speichern", fields, id=listed_id)

    def server_row(self, token, row, staff):
        spec = json.loads(row["spec"])
        server = {"id": row["id"]}
        state = STATES.get(row["state"], row["state"]) if row["seen_at"] > now() - HOST_SECONDS else "Systemserver ist aus"
        error = json.loads(row["status"]).get("error", "")
        buttons = ""
        if not spec["locked"]:
            buttons += self.form(token, "server_stop" if spec["desired"] == "running" else "server_start", "Stoppen" if spec["desired"] == "running" else "Starten", **server)
            if spec["desired"] == "running":
                buttons += self.form(token, "server_restart", "Neu starten", **server)
        buttons += f'<details><summary>Regeln</summary>{self.settings_form(token, spec)}</details>'
        if staff:
            buttons += self.form(token, "server_unlock" if spec["locked"] else "server_lock", "Freigeben" if spec["locked"] else "Sperren", **server)
            buttons += ("<details><summary>Mieter, Löschen</summary>" + self.form(token, "server_owner", "Setzen", f'<input name="email" placeholder="E-Mail des Mieters" value="{escape(row["email"] or "")}"> <input name="days" size="4" placeholder="Tage"> ', **server)
                        + self.form(token, "server_delete", "Löschen", '<input name="confirm" placeholder="Name zur Bestätigung"> ', **server) + "</details>")
        paid = f'<br>bis {when(row["paid_until"])}' if row["paid_until"] else ""
        cells = [escape(spec["name"]), escape(f'{row["address"]}:{row["port"] or "?"}'), escape(state) + (" (gesperrt)" if spec["locked"] else "") + (f'<br><span class="bad">{escape(str(error))}</span>' if error else ""),
                 f'{row["players"]} / {spec["settings"]["maxPlayers"]}']
        return cells + ([escape(row["email"] or "-") + paid] if staff else [paid.removeprefix("<br>")]) + [buttons]

    def settings_form(self, token, spec):
        fields = f'<label>Name <input name="name" value="{escape(spec["name"])}"></label><label>Beschreibung <input name="description" size="50" value="{escape(spec["description"])}"></label>'
        for name, (_, kind, allowed, _) in SETTINGS.items():
            value = spec["settings"][name]
            if kind is str:
                control = f'<select name="{name}">' + "".join(f'<option{" selected" if v == value else ""}>{v}</option>' for v in allowed) + "</select>"
            else:
                control = f'<input name="{name}" size="6" value="{value}"> ({allowed[0]} bis {allowed[1]})'
            fields += f"<label>{name} {control}</label>"
        fields += f'<label><input type="checkbox" name="public" value="1"{" checked" if spec["public"] else ""}> in der Serverliste zeigen</label>'
        return self.form(token, "server_settings", "Speichern und neu starten", fields, id=spec["id"])

    def staff_action(self, token, staff, form):
        """Fuehrt aus und liefert die Meldung fuer die naechste Seite."""
        kern, action, actor = self.kern, form.get("action"), f"Verwaltung ({staff})"
        server = form.get("id", "")
        if action == "host_add":
            return "Key des Systemservers, wird nur jetzt angezeigt: " + kern.add_host(*(form.get(name, "") for name in HOST_FIELDS))
        if action == "host_key":
            return "Neuer Key des Systemservers, wird nur jetzt angezeigt: " + kern.renew_host_key(int(server))
        if action == "host_save":
            kern.change_host(int(server), *(form.get(name, "") for name in HOST_FIELDS))
            return "Erledigt."
        if action == "devcode_off":
            kern.set_setting("devcode", "aus")
            return "Der Entwickler-Code gilt nicht mehr."
        if action == "site_save":
            self.site.save(form)
            return "Gespeichert."
        if action in ("site_open", "site_close"):
            self.site.set_public(action == "site_open")
            kern.log("webseite", f"{actor}: {'freigegeben' if action == 'site_open' else 'versteckt'}")
            return "Erledigt."
        if action == "news_save":
            self.site.save_news(form)
            return "Gespeichert."
        if action == "news_delete":
            self.site.delete_news(int(server))
            return "Gelöscht."
        if action == "host_toggle":
            with kern.transaction() as db:
                db.execute("UPDATE host SET disabled = 1 - disabled WHERE id = ?", (server,))
        elif action == "server_add":
            kern.create_server(int(form.get("host") or 0) or kern.choose_host(), form.get("name", ""), {"maxPlayers": form.get("maxPlayers", 16)})
        elif action in ("server_lock", "server_unlock"):
            kern.change_server(server, actor, locked=action == "server_lock")
        elif action == "server_owner":
            days = int(form.get("days") or 0)
            kern.assign_owner(server, form.get("email", ""), now() + days * 86400 if days > 0 else 0)
        elif action == "server_delete":
            row = kern.row("SELECT spec FROM server WHERE id = ?", server)
            if not row or json.loads(row["spec"])["name"] != form.get("confirm"):
                raise Problem("Zum Löschen bitte den genauen Namen eingeben")
            kern.change_server(server, actor, desired="deleted")
        elif action == "listed_save":
            kern.save_listed(form, int(server) if server else None, form.get("visible") == "1")
        elif action == "listed_delete":
            kern.delete_listed(int(server))
        elif action == "listed_import":
            return f"{kern.import_list(form.get('text', ''))} neue Einträge übernommen."
        elif action == "keys_add":
            count = int(form.get("count") or 0)
            if not 1 <= count <= 1000:
                raise Problem("1 bis 1000 Keys auf einmal")
            return "Neue Keys, werden nur jetzt angezeigt:\n" + "\n".join(kern.create_keys(count, form.get("note", "")))
        elif action == "key_revoke":
            kern.revoke_key(form.get("hash", ""), actor)
        elif action == "ban":
            who = clean_text(form.get("who", ""), 200)
            digits = who.replace("-", "").upper()
            matches = kern.rows("SELECT id FROM account WHERE email = ? OR (length(?) >= 20 AND substr(public, 1, length(?)) = ?)", who, digits, digits, digits)
            if len(matches) != 1:
                raise Problem("Dieses Konto gibt es nicht")
            hours = form.get("hours", "").replace(",", ".").strip()
            kern.ban(matches[0]["id"], max(1, round(float(hours) * 60)) if hours else 0, form.get("reason", ""), actor)
        elif action == "unban":
            kern.lift_ban(int(form.get("account") or 0), actor)
        else:
            return self.server_action(actor, server, form)
        return "Erledigt."

    def server_action(self, actor, server, form):
        """Was auch ein Mieter mit seinem Server darf"""
        kern, action = self.kern, form.get("action")
        if action in ("server_start", "server_stop"):
            kern.change_server(server, actor, desired="running" if action == "server_start" else "stopped")
        elif action == "server_restart":
            kern.change_server(server, actor, restart=True)
        elif action == "server_settings":
            kern.update_settings(server, actor, {name: form[name] for name in SETTINGS if name in form}, form.get("name"), form.get("description"), form.get("public") == "1")
        else:
            raise Problem("Unbekannte Aktion")
        return "Erledigt. Der Server übernimmt es in wenigen Sekunden."

    # ------------------------------------------------------------ Konto

    def account_page(self, token, account, message="", good=False):
        state = self.kern.describe_account(account)
        number = "-".join(account["public"][i:i + 4] for i in range(0, 20, 4))
        parts = [f'<div class="box breit"><p>{escape(account["email"] or "")}<br>Kontonummer: {number}</p>']
        if state["ban"]:
            parts.append(f'<p class="bad">{escape(state["ban"])}</p>')
        if state["hasGame"]:
            parts.append('<p class="good">Das Spiel ist freigeschaltet.</p>')
        else:
            parts.append(self.form(token, "redeem", "Key einlösen", '<input name="key" size="36" placeholder="OWG-..."> '))
        parts.append(self.form(token, "logout", "Abmelden") + "</div>")
        servers = self.kern.rows("SELECT server.*, host.address, host.seen_at, NULL AS email FROM server JOIN host ON host.id = server.host WHERE owner = ? AND server.state <> 'deleted'", account["id"])
        if servers:
            parts.append('<div class="box breit"><h2>Deine Server</h2>' + table(["Name", "Adresse", "Zustand", "Spieler", "Bezahlt", ""], [self.server_row(token, row, staff=False) for row in servers]) + "</div>")
        devices = self.kern.rows("SELECT * FROM device WHERE account = ? ORDER BY used_at DESC", account["id"])
        parts.append('<div class="box breit"><h2>Angemeldete Geräte</h2>' + table(["Name", "Zuletzt", ""], [
            [escape(row["name"]), when(row["used_at"]), self.form(token, "device_remove", "Abmelden", hash=row["hash"])] for row in devices]) + "</div>")
        return page("Dein Konto", "".join(parts), message, good)

    def account_action(self, account, form):
        kern, action = self.kern, form.get("action")
        if action == "redeem":
            kern.redeem(account["id"], form.get("key", ""))
            return "Viel Spaß! Du kannst dich jetzt im Spiel anmelden."
        if action == "device_remove":
            with kern.transaction() as db:
                db.execute("DELETE FROM device WHERE hash = ? AND account = ?", (form.get("hash", ""), account["id"]))
            return "Das Gerät ist abgemeldet."
        if not kern.row("SELECT 1 FROM server WHERE id = ? AND owner = ?", form.get("id", ""), account["id"]):
            raise Problem("Dieser Server gehört dir nicht")
        # Name, Regeln, Start und Stopp. Plaetze sind Teil des Pakets und bleiben, wie sie sind.
        spec = json.loads(kern.row("SELECT spec FROM server WHERE id = ?", form["id"])["spec"])
        if spec["locked"]:
            raise Problem("Dieser Server ist gesperrt. Bitte wende dich an den Betreiber.")
        return self.server_action("Mieter", form["id"], {**form, "maxPlayers": str(spec["settings"]["maxPlayers"])})


def new_totp():
    return base64.b32encode(secrets.token_bytes(20)).decode()


def totp_uri(name, secret):
    return f"otpauth://totp/OpenWorldGame:{quote(name)}?secret={secret}&issuer=OpenWorldGame"
