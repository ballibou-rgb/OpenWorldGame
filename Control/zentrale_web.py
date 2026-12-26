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

STYLE = """body{background:#1b1510;color:#eadfc8;font:16px/1.5 system-ui,sans-serif;margin:0 auto;max-width:1150px;padding:16px}
a{color:#e8b85c}h1,h2{color:#e8b85c;font-weight:600}table{border-collapse:collapse;width:100%}td,th{border-bottom:1px solid #4a3a26;padding:6px;text-align:left;vertical-align:top}
input,select,button,textarea{background:#2a2018;color:inherit;border:1px solid #7a5c2e;border-radius:4px;padding:6px;font:inherit}button{cursor:pointer}form{display:inline-block;margin:3px}
.box{background:#241b14;border:1px solid #4a3a26;border-radius:6px;padding:12px;margin:12px 0}.bad{color:#ff8f7a}.good{color:#9fd68a}.mono{font-family:monospace;white-space:pre-wrap}label{display:block;margin:6px 0}"""
HOST_FIELDS = ("name", "address", "firstPort", "lastPort", "maxServers")
STATES = {"new": "wird angelegt", "starting": "startet", "ready": "bereit", "stopping": "fährt herunter", "stopped": "aus", "crashed": "abgestürzt", "deleted": "gelöscht",
          "refused": "abgelehnt"}


def page(title, body, message="", good=False):
    note = f'<p class="{"good" if good else "bad"}">{escape(message)}</p>' if message else ""
    return (f'<!DOCTYPE html><html lang="de"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>{escape(title)}</title>'
            f"<style>{STYLE}</style><h1>{escape(title)}</h1>{note}{body}</html>")


def table(head, rows):
    return "<table><tr>" + "".join(f"<th>{escape(h)}</th>" for h in head) + "</tr>" + "".join(
        "<tr>" + "".join(f"<td>{cell}</td>" for cell in row) + "</tr>" for row in rows) + "</table>"


def when(seconds):
    return time.strftime("%d.%m.%Y %H:%M", time.localtime(seconds)) if seconds else "-"


def totp_code(secret, step):
    mac = hmac.new(base64.b32decode(secret), struct.pack(">Q", step), hashlib.sha1).digest()
    offset = mac[-1] & 15
    return f"{(struct.unpack('>I', mac[offset:offset + 4])[0] & 0x7FFFFFFF) % 10**6:06d}"


DEV_CODE = "123123"  # nur wenn eingeschaltet, siehe zentrale.py devcode


class Web:
    def __init__(self, kern):
        self.kern = kern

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
            return page("Verwaltung", f'<form method="post" class="box">{fields}<button name="action" value="login">Anmelden</button></form>', message)
        mail = '<label>E-Mail <input name="email" type="email" autocomplete="username"></label>'
        password = '<label>Passwort (mindestens 10 Zeichen) <input name="password" type="password"></label>'
        body = (f'<form method="post" class="box"><h2>Anmelden</h2>{mail}{password}<button name="action" value="login">Anmelden</button></form>'
                f'<form method="post" class="box"><h2>Neues Konto</h2>{mail}{password}<label>Key, falls du schon damit gespielt hast <input name="key" size="36" placeholder="OWG-..."></label><button name="action" value="register">Konto anlegen</button></form>'
                f'<form method="post" class="box"><h2>Code aus der Mail</h2>{mail}<label>Code <input name="code"></label>'
                '<label>Neues Passwort, nur wenn du es vergessen hast <input name="password" type="password"></label>'
                '<button name="action" value="code">Bestätigen</button> <button name="action" value="send">Code neu schicken</button></form>')
        return page("Dein Konto", body, message)

    # ------------------------------------------------------------ Verwaltung

    def staff_page(self, token, message="", good=False):
        kern = self.kern
        hosts = kern.rows("SELECT * FROM host ORDER BY name")
        servers = kern.rows("SELECT server.*, host.name AS host_name, host.address, host.seen_at, account.email FROM server JOIN host ON host.id = server.host "
                            "LEFT JOIN account ON account.id = server.owner WHERE server.state <> 'deleted' ORDER BY host.name, server.created_at")
        playing = kern.row("SELECT count(*) FROM session")[0]
        accounts = kern.row("SELECT count(*) FROM account")[0]
        parts = [f'<p>Spieler online: {playing}. Konten: {accounts}. {self.form(token, "logout", "Abmelden")}</p>']

        if kern.setting("devcode") == "an":
            parts.append('<div class="box bad">Der Entwickler-Code 123123 ist eingeschaltet: Nur das Passwort schützt diese Seite. '
                         + self.form(token, "devcode_off", "Ausschalten") + "</div>")

        rows = []
        for row in hosts:
            info = json.loads(row["info"])
            alive = row["seen_at"] > now() - HOST_SECONDS
            rows.append([escape(row["name"]), escape(row["address"]), f'<span class="{"good" if alive else "bad"}">{"läuft" if alive else "aus seit " + when(row["seen_at"]) if row["seen_at"] else "noch nie gestartet"}</span>',
                         escape(f'{info.get("freeRamMb", "?")} MB RAM frei, {info.get("freeDiskGb", "?")} GB Platte frei'),
                         f'<details><summary>Bearbeiten</summary>{self.form(token, "host_save", "Speichern", self.host_fields(row), id=row["id"])}'
                         + self.form(token, "host_key", "Neuen Key erzeugen, der alte wird ungültig", id=row["id"]) + "</details>"
                         + self.form(token, "host_toggle", "Freigeben" if row["disabled"] else "Sperren", id=row["id"])])
        parts.append('<div class="box"><h2>Systemserver</h2><p>Ein Rechner, auf dem Spielserver laufen. Beim Starten will er seinen Key und fragt hier um Erlaubnis.</p>'
                     + table(["Name", "Adresse", "Zustand", "Frei", ""], rows)
                     + f'<details><summary>Systemserver anlegen</summary>{self.form(token, "host_add", "Anlegen und Key erzeugen", self.host_fields())}</details></div>')

        rows = [self.server_row(token, row, staff=True) for row in servers]
        options = "".join(f'<option value="{row["id"]}">{escape(row["name"])}</option>' for row in hosts)
        parts.append('<div class="box"><h2>Spielserver</h2>' + table(["Name", "Adresse", "Zustand", "Spieler", "Mieter", ""], rows)
                     + self.form(token, "server_add", "Spielserver erstellen", f'<select name="host"><option value="0">Systemserver automatisch wählen</option>{options}</select> <input name="name" placeholder="Name"> <input name="maxPlayers" size="4" value="16"> Plätze ') + "</div>")

        parts.append(self.listed_box(token))
        parts.append('<div class="box"><h2>Keys</h2>' + self.form(token, "keys_add", "Keys erzeugen", '<input name="count" size="4" value="1"> <input name="note" placeholder="Notiz"> ')
                     + table(["Ende", "Zustand", "Notiz", "Bestellung", "Konto", ""], [
                         ["…" + row["hint"], {"free": "frei", "used": "eingelöst", "revoked": "zurückgezogen"}[row["state"]], escape(row["note"]), escape(row["order_id"] or ""),
                          escape(row["email"] or ""), "" if row["state"] == "revoked" else self.form(token, "key_revoke", "Zurückziehen", hash=row["hash"])]
                         for row in kern.rows("SELECT game_key.*, email FROM game_key LEFT JOIN account ON account.id = account ORDER BY game_key.created_at DESC LIMIT 50")]) + "</div>")

        banned = kern.rows("SELECT ban.*, email, public FROM ban JOIN account ON account.id = ban.account WHERE lifted_at = 0 AND (ends_at = 0 OR ends_at > ?) ORDER BY ban.created_at DESC", now())
        parts.append('<div class="box"><h2>Überall gesperrt</h2>'
                     + self.form(token, "ban", "Sperren", '<input name="who" placeholder="E-Mail oder Kontonummer"> <input name="hours" size="5" placeholder="Stunden"> (leer = dauerhaft) <input name="reason" placeholder="Grund"> ')
                     + table(["Konto", "Grund", "Von", "Bis", ""], [[escape(row["email"] or row["public"][:20]), escape(row["reason"]), escape(row["issuer"]), when(row["ends_at"]) if row["ends_at"] else "dauerhaft",
                                                                    self.form(token, "unban", "Aufheben", account=row["account"])] for row in banned]) + "</div>")
        parts.append('<div class="box"><h2>Ereignisse</h2>' + table(["Zeit", "Art", "Was"], [
            [when(row["at"]), escape(row["kind"]), escape(row["text"])] for row in kern.rows("SELECT * FROM event ORDER BY id DESC LIMIT 100")]) + "</div>")
        return page("Verwaltung", "".join(parts), message, good)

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
        return ('<div class="box"><h2>Serverliste (servers.json)</h2><p>Spielserver von oben stehen von selbst darin, sobald sie bereit sind. Hier kommen Einträge von Hand dazu.</p>'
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
        parts = [f'<div class="box"><p>{escape(account["email"] or "")}<br>Kontonummer: {number}</p>']
        if state["ban"]:
            parts.append(f'<p class="bad">{escape(state["ban"])}</p>')
        if state["hasGame"]:
            parts.append('<p class="good">Das Spiel ist freigeschaltet.</p>')
        else:
            parts.append(self.form(token, "redeem", "Key einlösen", '<input name="key" size="36" placeholder="OWG-..."> '))
        parts.append(self.form(token, "logout", "Abmelden") + "</div>")
        servers = self.kern.rows("SELECT server.*, host.address, host.seen_at, NULL AS email FROM server JOIN host ON host.id = server.host WHERE owner = ? AND server.state <> 'deleted'", account["id"])
        if servers:
            parts.append('<div class="box"><h2>Deine Server</h2>' + table(["Name", "Adresse", "Zustand", "Spieler", "Bezahlt", ""], [self.server_row(token, row, staff=False) for row in servers]) + "</div>")
        devices = self.kern.rows("SELECT * FROM device WHERE account = ? ORDER BY used_at DESC", account["id"])
        parts.append('<div class="box"><h2>Angemeldete Geräte</h2>' + table(["Name", "Zuletzt", ""], [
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
