#!/usr/bin/env python3
"""Zentrale fuer OpenWorldGame: Konten, Keys, Sperren, Server, servers.json. Einrichten: Docs/ZENTRALE.md

zentrale.py start                          Dienst starten
zentrale.py verwalter NAME                 Zugang zur Weboberflaeche anlegen oder Passwort neu setzen
zentrale.py system NAME ADRESSE            Systemserver anlegen, zeigt seinen Key
zentrale.py keys ANZAHL [NOTIZ]            Keys erzeugen
zentrale.py einlesen DATEI                 vorhandene servers.json in die Verwaltung uebernehmen
zentrale.py devcode an|aus                 Entwicklungszeit: 123123 gilt bei der Anmeldung immer als zweiter Faktor
zentrale.py betreiber E-MAIL [--weg]       Konto zum Betreiber machen: kommt immer herein, sperrt ueberall
"""
import argparse
import getpass
import hmac
import json
import os
import smtplib
import sys
import threading
import time
from collections import defaultdict, deque
from email.message import EmailMessage
from http.cookies import SimpleCookie
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qsl, unquote, urlsplit

sys.path.insert(0, str(Path(__file__).resolve().parent))
from regeln import Final, Problem, clean_text, digest  # noqa: E402
from zentrale_kern import Kern  # noqa: E402
from zentrale_seite import FILES, LEGAL, PAGES, VERSION, Site  # noqa: E402
from zentrale_web import Web, new_totp, totp_uri  # noqa: E402

MAX_BODY = 2 * 1024 * 1024


def load_config(path):
    config = json.loads(Path(path).read_text(encoding="utf-8"))
    for name in ("ordner", "geheimnis"):
        if not config.get(name):
            sys.exit(f"In {path} fehlt '{name}'")
    if len(config["geheimnis"]) < 32:
        sys.exit("'geheimnis' braucht mindestens 32 Zeichen, z. B. aus: openssl rand -hex 32")
    return config


def make_mailer(config):
    mail = config.get("mail")
    if not mail:
        return None

    def send(recipient, subject, text):
        message = EmailMessage()
        message["From"], message["To"], message["Subject"] = mail["absender"], recipient, subject
        message.set_content(text)

        def deliver():
            try:
                with smtplib.SMTP_SSL(mail["server"], mail.get("port", 465), timeout=30) as smtp:
                    smtp.login(mail["benutzer"], mail["passwort"])
                    smtp.send_message(message)
            except (OSError, smtplib.SMTPException) as error:
                print(f"E-Mail nicht verschickt: {type(error).__name__}", file=sys.stderr, flush=True)
        # Im Hintergrund: So verraet auch die Antwortzeit nicht, ob es das Konto gibt.
        threading.Thread(target=deliver, daemon=True).start()
    return send


class Limiter:
    """Hoechstens so viele Versuche je Absender in einer Zeitspanne"""

    def __init__(self, count, seconds):
        self.count, self.seconds = count, seconds
        self.lock, self.hits = threading.Lock(), defaultdict(deque)

    def check(self, *names):
        with self.lock:
            border = time.monotonic() - self.seconds
            if len(self.hits) > 50000:
                self.hits = defaultdict(deque, {k: v for k, v in self.hits.items() if v and v[-1] > border})
            for name in names:
                hits = self.hits[name]
                while hits and hits[0] < border:
                    hits.popleft()
                if len(hits) >= self.count:
                    raise Problem("Zu viele Versuche. Bitte warte einige Minuten.")
                hits.append(time.monotonic())


def make_handler(kern, config):
    site = Site(kern, Path(config["ordner"]) / "bilder")
    web = Web(kern, site)
    login_limit, general_limit = Limiter(int(config.get("versuche", 10)), 600), Limiter(120, 60)
    behind_proxy = bool(config.get("hinter_proxy", True))

    class Handler(BaseHTTPRequestHandler):
        server_version, sys_version = "Zentrale", ""
        protocol_version = "HTTP/1.1"
        timeout = 30

        def log_message(self, *args):
            pass  # keine Adressen von Spielern ins Protokoll

        def address(self):
            # Nur der eigene Proxy darf die Adresse nennen. Er haengt sie hinten an.
            forwarded = self.headers.get("X-Forwarded-For", "")
            return forwarded.split(",")[-1].strip() if behind_proxy and forwarded else self.client_address[0]

        def reply(self, status, body, kind="application/json", headers=(), cache="no-store"):
            data = body if isinstance(body, bytes) else body.encode() if isinstance(body, str) else json.dumps(body, ensure_ascii=False).encode()
            self.send_response(status)
            for name, value in (("Content-Type", kind if isinstance(body, bytes) else kind + "; charset=utf-8"), ("Content-Length", str(len(data))), ("Cache-Control", cache),
                                ("X-Content-Type-Options", "nosniff"), ("X-Frame-Options", "DENY"), ("Referrer-Policy", "no-referrer"),
                                ("Content-Security-Policy", "default-src 'none'; style-src 'self' 'unsafe-inline'; img-src 'self'; font-src 'self'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'"), *headers):
                self.send_header(name, value)
            self.end_headers()
            if self.command != "HEAD":
                self.wfile.write(data)

        def read_body(self):
            length = int(self.headers.get("Content-Length") or 0)
            if not 0 <= length <= MAX_BODY:
                self.close_connection = True
                raise Problem("Anfrage zu groß")
            return self.rfile.read(length)

        def bearer(self):
            return self.headers.get("Authorization", "").removeprefix("Bearer ").strip()

        def cookie(self):
            morsel = SimpleCookie(self.headers.get("Cookie", "")).get("sitzung")
            return morsel.value if morsel else ""

        def guard(self, action):
            try:
                action()
            except Problem as problem:
                self.reply(400, {"error": str(problem), "final": isinstance(problem, Final)})
            except PermissionError:
                self.reply(401, {"error": "Bitte melde dich neu an"})
            except (ValueError, TypeError, KeyError, AttributeError):
                self.reply(400, {"error": "Ungültige Anfrage"})
            except (BrokenPipeError, ConnectionResetError, TimeoutError):
                self.close_connection = True

        def do_GET(self):
            self.guard(self.get)

        do_HEAD = do_GET

        def do_POST(self):
            self.guard(self.post)

        def get(self):
            path = urlsplit(self.path).path
            if path == "/servers.json":
                return self.reply(200, kern.server_list())
            if path in ("/verwaltung", "/konto"):
                return self.show(path[1:])
            if path in PAGES or path in LEGAL:
                return self.reply(200, site.render(path, preview=bool(self.visitor("verwaltung"))), "text/html")
            if path.startswith("/web/"):  # Die Nummer im Pfad wechselt mit dem Inhalt, der Browser darf die Datei also behalten.
                name = path.split("/")[-1]
                if name in FILES:
                    fresh = path == f"/web/{VERSION}/{name}"
                    return self.reply(200, *FILES[name], cache="public, max-age=31536000, immutable" if fresh else "no-cache")
            if path.startswith("/bilder/") and (site.is_public() or self.visitor("verwaltung")):
                picture = site.picture(unquote(path.removeprefix("/bilder/")))
                if picture:
                    return self.reply(200, *picture, cache="public, max-age=3600")
            return self.reply(404, {"error": "Gibt es nicht"})

        def post(self):
            path = urlsplit(self.path).path
            body = self.read_body()
            if path in ("/verwaltung", "/konto"):
                return self.submit(path[1:], dict(parse_qsl(body.decode(), keep_blank_values=True)))
            data = json.loads(body or b"{}")
            if not isinstance(data, dict):
                raise Problem("Ungültige Anfrage")
            if path.startswith("/v1/agent/"):
                return self.agent(path.removeprefix("/v1/agent/"), data)
            if path.startswith("/v1/shop/"):
                return self.shop(path.removeprefix("/v1/shop/"), data)
            if path.startswith("/v1/"):
                return self.client(path.removeprefix("/v1/"), data)
            return self.reply(404, {"error": "Gibt es nicht"})

        # -------------------------------------------------------- Schnittstellen

        def agent(self, path, data):
            if path == "start":
                login_limit.check("system:" + self.address())
                return self.reply(200, kern.start_host(str(data.get("key", "")), str(data.get("run", ""))))
            host = kern.host_by_token(self.bearer())
            if path == "sync":
                self.reply(200, kern.sync(host, data))
            elif path == "join":
                self.reply(200, kern.join(host, str(data.get("server", "")), str(data.get("ticket", ""))))
            else:
                self.reply(404, {"error": "Gibt es nicht"})

        def shop(self, path, data):
            wanted = config.get("shop_kennzeichen", "")
            if not wanted or not hmac.compare_digest(digest(self.bearer()), digest(wanted)):
                raise PermissionError
            order = str(data.get("order", ""))
            if path == "key":
                self.reply(200, {"key": kern.shop_key(order, str(data.get("note", "")), str(data.get("email", "")))})
            elif path == "refund":
                kern.shop_refund(order)
                self.reply(200, {"ok": True})
            elif path == "server":
                self.reply(200, kern.shop_server(order, str(data.get("email", "")), data.get("name"), data.get("settings", {}), data.get("days"), str(data.get("account", ""))))
            elif path == "server/status":
                self.reply(200, kern.shop_status(order))
            elif path == "server/renew":
                self.reply(200, kern.shop_renew(order, str(data.get("payment", "")), data.get("days")))
            elif path == "server/cancel":
                self.reply(200, kern.shop_cancel(order))
            else:
                self.reply(404, {"error": "Gibt es nicht"})

        def client(self, path, data):
            general_limit.check(self.address())
            if path == "activate":
                login_limit.check(self.address())
                token = kern.add_device(kern.activate_account(data.get("key", "")), str(data.get("device", "")))
                return self.reply(200, {"token": token, **kern.describe_account(kern.account_by_token(token))})
            if path in ("login", "register", "code", "send"):
                login_limit.check(self.address(), "mail:" + str(data.get("email", "")).lower())
            if path == "register":
                kern.register(data.get("email", ""), data.get("password"), str(data.get("key", "")))
                return self.reply(200, {"ok": True, "needsCode": kern.mailer is not None})
            if path == "code":
                kern.use_code(data.get("email", ""), str(data.get("code", "")), data.get("password") or None)
                return self.reply(200, {"ok": True})
            if path == "send":
                kern.send_code(data.get("email", ""))
                return self.reply(200, {"ok": True})
            if path == "login":
                token = kern.login_device(data.get("email", ""), data.get("password"), str(data.get("device", "")))
                return self.reply(200, {"token": token, **kern.describe_account(kern.account_by_token(token))})
            account = kern.account_by_token(self.bearer())
            if path == "me":
                return self.reply(200, kern.describe_account(account))
            if path == "redeem":
                login_limit.check(f"key:{account['id']}")
                kern.redeem(account["id"], data.get("key", ""))
                return self.reply(200, kern.describe_account(account))
            if path == "ticket":
                return self.reply(200, kern.make_ticket(account, clean_text(data.get("address", ""), 100), int(data.get("port", 0))))
            if path == "logout":
                kern.logout_device(self.bearer())
                return self.reply(200, {"ok": True})
            return self.reply(404, {"error": "Gibt es nicht"})

        # -------------------------------------------------------- Webseiten

        def visitor(self, kind):
            """Name des Verwalters, das Konto oder None"""
            session = kern.web_session(self.cookie())
            if not session:
                return None
            return session["staff"] if kind == "verwaltung" else kern.row("SELECT * FROM account WHERE id = ?", session["account"])

        def show(self, kind, message="", good=False):
            visitor = self.visitor(kind)
            if not visitor:
                body = web.login_page(kind, message)
            elif kind == "verwaltung":
                query = dict(parse_qsl(urlsplit(self.path).query))
                body = web.staff_page(self.cookie(), message, good, query.get("seite", ""), query.get("suche", ""))
            else:
                body = web.account_page(self.cookie(), visitor, message, good)
            self.reply(200, body, "text/html")

        def set_session(self, kind, token):
            secure = "" if config.get("ohne_https") else "; Secure"
            age = 0 if not token else 12 * 3600
            self.reply(303, "", "text/html", [("Location", f"/{kind}"), ("Set-Cookie", f"sitzung={token}; Path=/; HttpOnly; SameSite=Strict; Max-Age={age}{secure}")])

        def submit(self, kind, form):
            visitor = self.visitor(kind)
            action = form.get("action")
            try:
                if visitor:
                    if not hmac.compare_digest(form.get("csrf", "").encode(), web.csrf(self.cookie()).encode()):
                        raise Problem("Bitte noch einmal versuchen")
                    if action == "logout":
                        kern.close_web_session(self.cookie())
                        return self.set_session(kind, "")
                    done = web.staff_action(self.cookie(), visitor, form) if kind == "verwaltung" else web.account_action(visitor, form)
                    return self.show(kind, done, True)
                login_limit.check(self.address(), "mail:" + form.get("email", form.get("name", "")).lower())
                if kind == "verwaltung":
                    return self.set_session(kind, web.staff_login(form))
                email, password = form.get("email", ""), form.get("password", "")
                if action == "login":
                    return self.set_session(kind, kern.open_web_session(account=kern.check_login(email, password)["id"]))
                if action == "register":
                    kern.register(email, password, form.get("key", "").strip())
                    return self.show(kind, "Konto angelegt. " + ("Wir haben dir einen Code geschickt." if kern.mailer else "Du kannst dich jetzt anmelden."), True)
                if action == "code":
                    kern.use_code(email, form.get("code", ""), password or None)
                    return self.show(kind, "Bestätigt. Du kannst dich jetzt anmelden.", True)
                kern.send_code(email)
                return self.show(kind, "Falls es das Konto gibt, ist der Code unterwegs.", True)
            except Problem as problem:
                return self.show(kind, str(problem))
            except (ValueError, OverflowError):
                return self.show(kind, "Bitte Zahlen prüfen")

    return Handler


def serve(kern, config):
    server = ThreadingHTTPServer((config.get("lauschen", "127.0.0.1"), int(config.get("port", 7780))), make_handler(kern, config))
    server.daemon_threads = True

    def housekeeping():
        while True:
            try:
                kern.clean_up()
            except Exception as error:  # Der Dienst laeuft weiter, der Grund steht im Protokoll.
                print(f"Aufräumen: {type(error).__name__}: {error}", file=sys.stderr, flush=True)
            time.sleep(15)
    threading.Thread(target=housekeeping, daemon=True).start()
    return server


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--config", default=os.environ.get("OWG_ZENTRALE", "/etc/owg/zentrale.json"))
    parser.add_argument("befehl", choices=["start", "verwalter", "system", "keys", "betreiber", "einlesen", "devcode"])
    parser.add_argument("werte", nargs="*")
    parser.add_argument("--weg", action="store_true")
    args = parser.parse_args()
    config = load_config(args.config)
    kern = Kern(config["ordner"], config["geheimnis"], config.get("serverliste"), make_mailer(config))
    try:
        if args.befehl == "start":
            server = serve(kern, config)
            print(f"Zentrale bereit auf {server.server_address[0]}:{server.server_address[1]}", flush=True)
            server.serve_forever()
        elif args.befehl == "verwalter":
            password = getpass.getpass("Neues Passwort (mindestens 10 Zeichen): ")
            if getpass.getpass("Noch einmal: ") != password:
                raise Problem("Die Passwörter sind verschieden")
            secret = new_totp()
            kern.add_staff(args.werte[0], password, secret)
            print(f"Angelegt. Trag dieses Geheimnis in eine Authenticator-App ein:\n  {secret}\n  {totp_uri(args.werte[0], secret)}")
        elif args.befehl == "system":
            print(f"Kennzeichen für den Agent, wird nur jetzt angezeigt:\n  {kern.add_host(args.werte[0], args.werte[1])}")
        elif args.befehl == "keys":
            print("\n".join(kern.create_keys(int(args.werte[0]), " ".join(args.werte[1:]))))
        elif args.befehl == "devcode":
            if args.werte[0] not in ("an", "aus"):
                raise Problem("Bitte an oder aus angeben")
            kern.set_setting("devcode", args.werte[0])
            print("123123 gilt jetzt immer. Nur noch das Passwort schützt die Verwaltung." if args.werte[0] == "an" else "123123 gilt nicht mehr.")
        elif args.befehl == "einlesen":
            # "-" = Eingabe, weil der Dienstbenutzer fremde Ordner oft nicht lesen darf
            print(f"{kern.import_list(sys.stdin.read() if args.werte[0] == '-' else Path(args.werte[0]).read_text(encoding='utf-8'))} neue Einträge übernommen.")
        elif args.befehl == "betreiber":
            kern.set_operator(args.werte[0], not args.weg)
            print("Erledigt.")
    except Problem as problem:
        sys.exit(str(problem))
    except (IndexError, ValueError):
        parser.error("Angaben fehlen oder sind falsch, siehe --help")
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
