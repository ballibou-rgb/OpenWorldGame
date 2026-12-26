"""Zentrale ohne Netzwerk: Konten, Keys, Sperren, Sitzungen, Server. Alles SQL der Zentrale steht hier."""
import hashlib
import hmac
import json
import os
import re
import secrets
import sqlite3
import threading
import time
from contextlib import contextmanager
from pathlib import Path

from regeln import Final, Problem, check_listed, check_settings, check_spec, clean_text, digest, make_pass

SCHEMA = """
CREATE TABLE account (id INTEGER PRIMARY KEY, public TEXT NOT NULL UNIQUE, email TEXT UNIQUE COLLATE NOCASE, password TEXT,
    verified INTEGER NOT NULL, operator INTEGER NOT NULL DEFAULT 0, created_at INTEGER NOT NULL);
CREATE TABLE device (hash TEXT PRIMARY KEY, account INTEGER NOT NULL REFERENCES account (id), name TEXT NOT NULL, created_at INTEGER NOT NULL, used_at INTEGER NOT NULL);
CREATE TABLE code (account INTEGER PRIMARY KEY REFERENCES account (id), hash TEXT NOT NULL, tries INTEGER NOT NULL, expires_at INTEGER NOT NULL);
CREATE TABLE game_key (hash TEXT PRIMARY KEY, hint TEXT NOT NULL, state TEXT NOT NULL CHECK (state IN ('free', 'used', 'revoked')),
    account INTEGER UNIQUE REFERENCES account (id), order_id TEXT UNIQUE, note TEXT NOT NULL, created_at INTEGER NOT NULL, redeemed_at INTEGER);
CREATE TABLE ban (id INTEGER PRIMARY KEY, account INTEGER NOT NULL REFERENCES account (id), reason TEXT NOT NULL, issuer TEXT NOT NULL,
    created_at INTEGER NOT NULL, ends_at INTEGER NOT NULL, lifted_at INTEGER NOT NULL DEFAULT 0);
CREATE TABLE host (id INTEGER PRIMARY KEY, name TEXT NOT NULL UNIQUE, address TEXT NOT NULL, hash TEXT NOT NULL UNIQUE, disabled INTEGER NOT NULL DEFAULT 0,
    seen_at INTEGER NOT NULL DEFAULT 0, info TEXT NOT NULL DEFAULT '{}');
CREATE TABLE server (id TEXT PRIMARY KEY, host INTEGER NOT NULL REFERENCES host (id), spec TEXT NOT NULL, owner INTEGER REFERENCES account (id),
    order_id TEXT UNIQUE, contact TEXT NOT NULL DEFAULT '', announced INTEGER NOT NULL DEFAULT 1, paid_until INTEGER NOT NULL DEFAULT 0, state TEXT NOT NULL DEFAULT 'new', port INTEGER NOT NULL DEFAULT 0, players INTEGER NOT NULL DEFAULT 0,
    status TEXT NOT NULL DEFAULT '{}', created_at INTEGER NOT NULL);
CREATE TABLE session (account INTEGER PRIMARY KEY REFERENCES account (id), id TEXT NOT NULL UNIQUE, server TEXT NOT NULL REFERENCES server (id),
    started_at INTEGER NOT NULL, seen_at INTEGER NOT NULL);
CREATE TABLE ticket (hash TEXT PRIMARY KEY, account INTEGER NOT NULL REFERENCES account (id), server TEXT NOT NULL REFERENCES server (id), expires_at INTEGER NOT NULL);
CREATE TABLE event (id INTEGER PRIMARY KEY, at INTEGER NOT NULL, host INTEGER, server TEXT, kind TEXT NOT NULL, text TEXT NOT NULL);
CREATE TABLE seen_event (host INTEGER NOT NULL, id TEXT NOT NULL, at INTEGER NOT NULL, PRIMARY KEY (host, id));
CREATE TABLE staff (name TEXT PRIMARY KEY, password TEXT NOT NULL, totp TEXT NOT NULL, last_code INTEGER NOT NULL DEFAULT 0);
CREATE TABLE web_session (hash TEXT PRIMARY KEY, staff TEXT, account INTEGER, expires_at INTEGER NOT NULL);
CREATE INDEX event_at ON event (at);
CREATE INDEX ban_account ON ban (account);
PRAGMA user_version = 1;
"""
# Je Eintrag ein Schritt auf die naechste Version. Vorhandene Daten bleiben erhalten.
UPGRADES = ["CREATE TABLE listed (id INTEGER PRIMARY KEY, entry TEXT NOT NULL, visible INTEGER NOT NULL DEFAULT 1)",
            # host ist ein Systemserver. key_hash gehoert zu seinem Key, hash nur zu dem Lauf, der gerade die Erlaubnis hat.
            "ALTER TABLE host ADD COLUMN key_hash TEXT",
            "ALTER TABLE host ADD COLUMN run_id TEXT NOT NULL DEFAULT ''",
            "ALTER TABLE host ADD COLUMN config TEXT NOT NULL DEFAULT '{\"firstPort\": 7777, \"lastPort\": 7876, \"maxServers\": 10}'",
            "UPDATE host SET hash = hex(randomblob(32))",
            "CREATE TABLE setting (name TEXT PRIMARY KEY, value TEXT NOT NULL)",
            "CREATE TABLE news (id INTEGER PRIMARY KEY, at INTEGER NOT NULL, title TEXT NOT NULL, text TEXT NOT NULL, visible INTEGER NOT NULL)"]

TICKET_SECONDS = 120
SESSION_SECONDS = 90   # ohne Lebenszeichen gilt eine Sitzung danach als beendet
JOIN_SECONDS = 60      # so lange darf ein neuer Spieler in den Meldungen des Servers noch fehlen
HOST_SECONDS = 90
RUN_SECONDS = 30       # so lange nach dem letzten Lebenszeichen sperrt ein laufender Systemserver seinen Key fuer andere Rechner
CODE_SECONDS = 30 * 60
RENT_FREE_RAM_MB = 5000  # so viel muss ein Rechner frei haben, damit ein gemieteter Server dorthin kommt
KEEP_EVENTS_SECONDS = 90 * 24 * 3600
KEY_LETTERS = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"  # ohne I, L, O, U
ACCOUNT_ID = re.compile(r"[0-9A-F]{40}")


def now():
    return int(time.time())


def hash_password(password):
    salt = secrets.token_bytes(16)
    return salt.hex() + "$" + hashlib.scrypt(password.encode(), salt=salt, n=2**14, r=8, p=5, maxmem=2**26).hex()


def check_password(password, stored):
    salt, wanted = stored.split("$")
    found = hashlib.scrypt(password.encode(), salt=bytes.fromhex(salt), n=2**14, r=8, p=5, maxmem=2**26).hex()
    return hmac.compare_digest(found, wanted)


NOBODY = hash_password(secrets.token_hex())  # gleiche Rechenzeit, auch wenn es das Konto nicht gibt


def key_check(letters):
    """Fuenf Pruefzeichen: Tippfehler fallen sofort auf, ohne dass jemand die Datenbank fragt."""
    value = int.from_bytes(hashlib.sha256(letters.encode()).digest()[:4], "big")
    return "".join(KEY_LETTERS[value >> (5 * i) & 31] for i in range(5))


def normalize_key(text):
    letters = re.sub(r"[\s-]", "", text.upper()) if isinstance(text, str) else ""
    letters = letters.removeprefix("OWG").translate(str.maketrans("ILO", "110"))
    if len(letters) != 25 or set(letters) - set(KEY_LETTERS) or key_check(letters[:20]) != letters[20:]:
        raise Problem("Dieser Key ist nicht richtig geschrieben")
    return letters


class Kern:
    def __init__(self, folder, pepper, list_file=None, mailer=None):
        Path(folder).mkdir(parents=True, exist_ok=True)
        path = Path(folder) / "zentrale.db"
        self.lock = threading.RLock()
        self.db = sqlite3.connect(path, check_same_thread=False, isolation_level=None)
        os.chmod(path, 0o600)
        self.db.row_factory = sqlite3.Row
        self.db.execute("PRAGMA foreign_keys = ON")
        self.db.execute("PRAGMA journal_mode = WAL")
        self.pepper = pepper.encode()
        self.list_file = Path(list_file) if list_file else None
        self.mailer = mailer
        self.list_written = None
        if self.db.execute("PRAGMA user_version").fetchone()[0] == 0:
            self.db.executescript(SCHEMA)
        for version, step in enumerate(UPGRADES, 2):
            with self.transaction() as db:
                if db.execute("PRAGMA user_version").fetchone()[0] < version:
                    db.execute(step)
                    db.execute(f"PRAGMA user_version = {version}")

    @contextmanager
    def transaction(self):
        with self.lock:
            if self.db.in_transaction:  # schon in einer: die aeussere entscheidet
                yield self.db
                return
            self.db.execute("BEGIN IMMEDIATE")
            try:
                yield self.db
            except BaseException:
                self.db.execute("ROLLBACK")
                raise
            self.db.execute("COMMIT")

    def rows(self, sql, *args):
        with self.lock:
            return self.db.execute(sql, args).fetchall()

    def row(self, sql, *args):
        with self.lock:
            return self.db.execute(sql, args).fetchone()

    def log(self, kind, text, host=None, server=None, at=None):
        with self.transaction() as db:
            db.execute("INSERT INTO event (at, host, server, kind, text) VALUES (?, ?, ?, ?, ?)", (at or now(), host, server, kind, clean_text(text, 500)))

    def setting(self, name):
        row = self.row("SELECT value FROM setting WHERE name = ?", name)
        return row["value"] if row else ""

    def set_setting(self, name, value):
        with self.transaction() as db:
            db.execute("INSERT OR REPLACE INTO setting VALUES (?, ?)", (name, value))

    # ------------------------------------------------------------ Konten

    def register(self, email, password, key=""):
        """Mit key bekommt das vorhandene Konto dieses Keys eine E-Mail-Adresse. Danach zaehlt nur noch das Passwort, nicht mehr der Key."""
        email = clean_text(email, 200)
        if not re.fullmatch(r"[^@\s]+@[^@\s]+\.[^@\s]+", email):
            raise Problem("Das ist keine E-Mail-Adresse")
        self.check_new_password(password)
        stored = hash_password(password)
        try:
            with self.transaction() as db:
                if key:
                    account = self.activate_account(key)
                    db.execute("UPDATE account SET email = ?, password = ?, verified = ? WHERE id = ?", (email, stored, int(self.mailer is None), account))
                else:
                    account = db.execute("INSERT INTO account (public, email, password, verified, created_at) VALUES (?, ?, ?, ?, ?)",
                                         (secrets.token_hex(20).upper(), email, stored, int(self.mailer is None), now())).lastrowid
                self.claim_servers(account)
        except sqlite3.IntegrityError:
            raise Problem("Mit dieser E-Mail-Adresse geht das nicht. Hast du schon ein Konto?") from None
        if self.mailer:
            self.send_code(email)
        return account

    def activate_account(self, text):
        """Konto zu einem Key. Beim ersten Mal entsteht es, spaeter ist der Key der Ausweis dafuer."""
        hashed = self.hash_key(normalize_key(text))
        with self.transaction() as db:
            entry = db.execute("SELECT * FROM game_key WHERE hash = ?", (hashed,)).fetchone()
            if not entry or entry["state"] == "revoked":
                raise Final("Dieser Key ist ungültig")
            if entry["state"] == "used":
                if self.row("SELECT 1 FROM account WHERE id = ? AND email IS NOT NULL AND verified = 1", entry["account"]):
                    raise Problem("Dieser Key gehört zu einem Konto mit E-Mail-Adresse. Bitte melde dich damit an.")
                return entry["account"]
            account = db.execute("INSERT INTO account (public, verified, created_at) VALUES (?, 1, ?)", (secrets.token_hex(20).upper(), now())).lastrowid
            db.execute("UPDATE game_key SET state = 'used', account = ?, redeemed_at = ? WHERE hash = ?", (account, now(), hashed))
            return account

    def claim_servers(self, account):
        """Wer erst mietet und danach sein Konto anlegt, bekommt den Server, sobald die Adresse bestaetigt ist."""
        with self.transaction() as db:
            db.execute("UPDATE server SET owner = ?1 WHERE owner IS NULL AND contact <> '' AND contact = (SELECT email FROM account WHERE id = ?1 AND verified = 1) COLLATE NOCASE", (account,))

    @staticmethod
    def check_new_password(password):
        if not isinstance(password, str) or not 10 <= len(password) <= 200:
            raise Problem("Das Passwort braucht mindestens 10 Zeichen")

    def send_code(self, email):
        """Fuer Bestaetigung und vergessenes Passwort. Verraet nicht, ob es das Konto gibt."""
        if not self.mailer:
            raise Problem("E-Mail ist hier nicht eingerichtet. Bitte wende dich an den Betreiber.")
        account = self.row("SELECT id, email FROM account WHERE email = ?", clean_text(email, 200))
        if not account:
            return
        code = f"{secrets.randbelow(10**8):08d}"
        with self.transaction() as db:
            db.execute("INSERT OR REPLACE INTO code VALUES (?, ?, 0, ?)", (account["id"], digest(f"{account['id']}:{code}"), now() + CODE_SECONDS))
        self.mailer(account["email"], "Dein Code", f"Dein Code lautet {code}. Er gilt 30 Minuten.\n\nHast du ihn nicht angefordert, ignoriere diese Mail.")

    def use_code(self, email, code, new_password=None):
        if new_password is not None:
            self.check_new_password(new_password)
        account = self.row("SELECT id FROM account WHERE email = ?", clean_text(email, 200))
        valid = False
        with self.transaction() as db:
            entry = account and db.execute("SELECT * FROM code WHERE account = ?", (account["id"],)).fetchone()
            if entry and entry["tries"] < 5 and entry["expires_at"] > now():
                db.execute("UPDATE code SET tries = tries + 1 WHERE account = ?", (account["id"],))
                valid = hmac.compare_digest(entry["hash"], digest(f"{account['id']}:{clean_text(code, 20)}"))
            if valid:
                db.execute("DELETE FROM code WHERE account = ?", (account["id"],))
                db.execute("UPDATE account SET verified = 1 WHERE id = ?", (account["id"],))
                self.claim_servers(account["id"])
        if not valid:  # erst nach dem Speichern, sonst zaehlt der Fehlversuch nicht
            raise Problem("Der Code stimmt nicht oder ist abgelaufen")
        if new_password is not None:
            self.set_password(account["id"], new_password)

    def set_password(self, account, password):
        self.check_new_password(password)
        stored = hash_password(password)
        with self.transaction() as db:
            db.execute("UPDATE account SET password = ? WHERE id = ?", (stored, account))
            db.execute("DELETE FROM device WHERE account = ?", (account,))
            db.execute("DELETE FROM web_session WHERE account = ?", (account,))

    def check_login(self, email, password):
        account = self.row("SELECT * FROM account WHERE email = ?", clean_text(email, 200))
        password = password if isinstance(password, str) else ""
        if not check_password(password[:200], (account["password"] if account else None) or NOBODY) or not account:
            raise Problem("E-Mail oder Passwort stimmt nicht")
        if not account["verified"]:
            raise Problem("Bitte bestätige zuerst deine E-Mail-Adresse")
        return account

    def login_device(self, email, password, name):
        return self.add_device(self.check_login(email, password)["id"], name)

    def add_device(self, account, name):
        token = secrets.token_urlsafe(32)
        with self.transaction() as db:
            db.execute("INSERT INTO device VALUES (?, ?, ?, ?, ?)", (digest(token), account, clean_text(name or "Rechner", 60), now(), now()))
        return token

    def account_by_token(self, token):
        account = self.row("SELECT account.* FROM device JOIN account ON account.id = device.account WHERE hash = ?", digest(token or ""))
        if not account:
            raise PermissionError
        with self.transaction() as db:
            db.execute("UPDATE device SET used_at = ? WHERE hash = ?", (now(), digest(token)))
        return account

    def logout_device(self, token):
        with self.transaction() as db:
            db.execute("DELETE FROM device WHERE hash = ?", (digest(token or ""),))

    def describe_account(self, account):
        ban = self.find_ban(account["id"])
        return {"account": account["public"], "email": account["email"] or "", "hasGame": self.has_game(account["id"]),
                "ban": self.describe_ban(ban) if ban else ""}

    def has_game(self, account):
        return self.row("SELECT 1 FROM game_key WHERE account = ? AND state = 'used'", account) is not None

    # ------------------------------------------------------------ Keys

    def hash_key(self, letters):
        return hmac.new(self.pepper, letters.encode(), hashlib.sha256).hexdigest()

    def create_keys(self, count, note):
        with self.transaction():
            return [self.store_key(secrets.token_bytes(20), note) for _ in range(count)]

    def store_key(self, source, note, order=None):
        letters = "".join(KEY_LETTERS[byte & 31] for byte in source[:20])
        letters += key_check(letters)
        with self.transaction() as db:
            db.execute("INSERT OR IGNORE INTO game_key (hash, hint, state, order_id, note, created_at) VALUES (?, ?, 'free', ?, ?, ?)",
                       (self.hash_key(letters), letters[-5:], order, clean_text(note, 200), now()))
        return "OWG-" + "-".join(letters[i:i + 5] for i in range(0, 25, 5))

    def redeem(self, account, text):
        hashed = self.hash_key(normalize_key(text))
        with self.transaction() as db:
            if self.has_game(account):
                raise Problem("Dein Konto hat das Spiel schon")
            entry = db.execute("SELECT state FROM game_key WHERE hash = ?", (hashed,)).fetchone()
            if not entry or entry["state"] == "revoked":
                raise Problem("Diesen Key gibt es nicht")
            if entry["state"] == "used":
                raise Problem("Dieser Key wurde schon eingelöst")
            # Ein zurueckgezogener Key darf dem Konto nicht mehr im Weg stehen.
            db.execute("UPDATE game_key SET account = NULL WHERE account = ? AND state = 'revoked'", (account,))
            db.execute("UPDATE game_key SET state = 'used', account = ?, redeemed_at = ? WHERE hash = ?", (account, now(), hashed))

    def revoke_key(self, hashed, reason):
        """Wer gerade damit spielt, fliegt bei der naechsten Meldung seines Servers."""
        with self.transaction() as db:
            db.execute("UPDATE game_key SET state = 'revoked' WHERE hash = ?", (hashed,))
            self.log("key", f"Key zurückgezogen: {reason}")

    # ------------------------------------------------------------ Shop
    # Zahlungsseiten melden dasselbe Ereignis oft mehrmals. Jede Bestellnummer wirkt deshalb nur einmal, liefert aber immer dieselbe Antwort.

    @staticmethod
    def check_order(order):
        order = clean_text(order, 100)
        if not order:
            raise Problem("Bestellnummer fehlt")
        return order

    def shop_key(self, order, note, email=""):
        order = self.check_order(order)
        known = self.row("SELECT state FROM game_key WHERE order_id = ?", order)
        if known and known["state"] == "revoked":
            raise Problem("Diese Bestellung wurde erstattet")
        # Aus der Bestellnummer berechnet: So kommt bei einer Wiederholung derselbe Key heraus, obwohl er nirgends gespeichert ist.
        key = self.store_key(hmac.new(self.pepper, f"bestellung:{order}".encode(), hashlib.sha256).digest(), note or "Shop", order)
        if email and not known:
            self.mail(email, "Dein Key für OpenWorldGame", f"Danke für deinen Kauf!\n\nDein Key: {key}\n\nDas Spiel fragt beim ersten Start danach. Bewahre ihn gut auf.")
        return key

    def mail(self, recipient, subject, text):
        recipient = clean_text(recipient, 200)
        if self.mailer and re.fullmatch(r"[^@\s]+@[^@\s]+\.[^@\s]+", recipient):
            self.mailer(recipient, subject, text)

    def shop_server(self, order, email, name, settings, days, account=""):
        """Legt einen gemieteten Server an. Der Agent startet ihn, danach geht die Adresse per Mail an den Mieter."""
        order = self.check_order(order)
        if not self.row("SELECT 1 FROM server WHERE order_id = ?", order):
            if not isinstance(days, int) or not 1 <= days <= 3660:
                raise Problem("Ungültige Mietdauer")
            email = clean_text(email, 200)
            digits = clean_text(account, 60).replace("-", "").upper()
            owner = self.row("SELECT id FROM account WHERE (email = ? AND verified = 1) OR (length(?) >= 20 AND substr(public, 1, length(?)) = ?)", email, digits, digits, digits)
            if not owner and "@" not in email:
                raise Problem("E-Mail-Adresse oder gültige Kontonummer fehlt")
            with self.transaction() as db:
                server = self.create_server(self.choose_host(), name, settings, owner=owner["id"] if owner else None)
                db.execute("UPDATE server SET order_id = ?, contact = ?, announced = 0, paid_until = ? WHERE id = ?", (order, email, now() + days * 86400, server))
        return self.shop_status(order)

    def choose_host(self):
        """Der verbundene Systemserver mit dem meisten freien RAM. Lieber ablehnen als einen vollen ueberladen."""
        best = (-1, 0)
        for row in self.rows("SELECT host.*, (SELECT count(*) FROM server WHERE host = host.id AND state <> 'deleted') AS used, "
                             "(SELECT count(*) FROM server WHERE host = host.id AND state IN ('new', 'starting')) AS waiting FROM host WHERE disabled = 0 AND seen_at > ?", now() - HOST_SECONDS):
            # Was gerade erst startet, belegt seinen RAM noch nicht, wird ihn aber brauchen.
            free = json.loads(row["info"]).get("freeRamMb", 0) - row["waiting"] * RENT_FREE_RAM_MB
            if row["used"] < json.loads(row["config"])["maxServers"] and free >= RENT_FREE_RAM_MB:
                best = max(best, (free, row["id"]))
        if not best[1]:
            raise Problem("Zurzeit hat kein verbundener Systemserver Platz für einen weiteren Spielserver")
        return best[1]

    def shop_status(self, order):
        row = self.row("SELECT server.*, host.address FROM server JOIN host ON host.id = server.host WHERE order_id = ?", self.check_order(order))
        if not row:
            raise Problem("Diese Bestellung gibt es nicht")
        spec = json.loads(row["spec"])
        return {"server": row["id"], "name": spec["name"], "state": "locked" if spec["locked"] else row["state"], "ready": row["state"] == "ready",
                "address": f"{row['address']}:{row['port']}" if row["port"] else "", "paidUntil": row["paid_until"]}

    def shop_renew(self, order, payment, days):
        """Verlaengert. payment ist die Nummer der neuen Zahlung, auch sie wirkt nur einmal."""
        status = self.shop_status(order)
        if not isinstance(days, int) or not 1 <= days <= 3660:
            raise Problem("Ungültige Mietdauer")
        with self.transaction() as db:
            if db.execute("INSERT OR IGNORE INTO seen_event VALUES (0, ?, ?)", (f"zahlung:{self.check_order(payment)}", now() + 10 * 365 * 86400)).rowcount:
                db.execute("UPDATE server SET paid_until = ? WHERE id = ?", (max(now(), status["paidUntil"]) + days * 86400, status["server"]))
                self.log("miete", f"{status['name']}: {days} Tage verlängert", server=status["server"])
                self.change_server(status["server"], "Shop", locked=False)
        return self.shop_status(order)

    def shop_cancel(self, order):
        """Gekuendigt oder erstattet: Der Server geht aus. Geloescht wird er nur von uns, der Spielstand bleibt so lange liegen."""
        self.change_server(self.shop_status(order)["server"], "Shop", locked=True)
        return self.shop_status(order)

    def announce_servers(self):
        for row in self.rows("SELECT order_id, contact, id FROM server WHERE announced = 0 AND state = 'ready'"):
            status = self.shop_status(row["order_id"])
            with self.transaction() as db:
                db.execute("UPDATE server SET announced = 1 WHERE id = ?", (row["id"],))
            self.mail(row["contact"], "Dein Server ist bereit", f"Dein Server \"{status['name']}\" läuft.\n\nAdresse: {status['address']}\n"
                      f"Bezahlt bis {time.strftime('%d.%m.%Y', time.localtime(status['paidUntil']))}.\n\n"
                      "Einstellen kannst du ihn auf der Kontoseite, wenn du dich dort mit dieser E-Mail-Adresse anmeldest.")

    def shop_refund(self, order):
        entry = self.row("SELECT hash FROM game_key WHERE order_id = ?", self.check_order(order))
        if not entry:
            raise Problem("Diese Bestellung gibt es nicht")
        self.revoke_key(entry["hash"], f"Bestellung {self.check_order(order)} erstattet")

    # ------------------------------------------------------------ Globale Sperren

    def find_ban(self, account):
        return self.row("SELECT * FROM ban WHERE account = ? AND lifted_at = 0 AND (ends_at = 0 OR ends_at > ?) ORDER BY ends_at = 0 DESC, ends_at DESC LIMIT 1",
                        account, now())

    @staticmethod
    def describe_ban(ban):
        end = time.strftime("bis %d.%m.%Y %H:%M", time.localtime(ban["ends_at"])) if ban["ends_at"] else "dauerhaft"
        return f"Dein Konto ist gesperrt: {end}. Grund: {ban['reason']}"

    def ban(self, account, minutes, reason, issuer):
        reason = clean_text(reason, 200)
        if len(reason) < 3:
            raise Problem("Bitte einen Grund angeben")
        if not isinstance(minutes, int) or not 0 <= minutes <= 10 * 365 * 24 * 60:
            raise Problem("Ungültige Dauer")
        target = self.row("SELECT * FROM account WHERE id = ?", account)
        if not target or target["operator"]:
            raise Problem("Dieses Konto lässt sich nicht sperren")
        with self.transaction() as db:
            db.execute("INSERT INTO ban (account, reason, issuer, created_at, ends_at) VALUES (?, ?, ?, ?, ?)",
                       (account, reason, clean_text(issuer, 60), now(), now() + minutes * 60 if minutes else 0))
            self.log("sperre", f"{target['public'][:8]} von {issuer} überall gesperrt, {f'{minutes} Minuten' if minutes else 'dauerhaft'}: {reason}")

    def lift_ban(self, account, issuer):
        with self.transaction() as db:
            changed = db.execute("UPDATE ban SET lifted_at = ? WHERE account = ? AND lifted_at = 0", (now(), account)).rowcount
            if changed:
                self.log("sperre", f"Sperre von Konto {account} aufgehoben durch {issuer}")

    # ------------------------------------------------------------ Betreten eines Servers

    def role_of(self, account, server):
        return "operator" if account["operator"] else "owner" if server["owner"] == account["id"] else "none"

    def make_ticket(self, account, address, port):
        """Eintrittskarte fuer genau einen Server, dazu ein Notpass fuer Ausfaelle der Zentrale"""
        ban = self.find_ban(account["id"])
        if ban and not account["operator"]:
            raise Problem(self.describe_ban(ban))
        if not self.has_game(account["id"]) and not account["operator"]:
            raise Problem("Dein Key ist nicht mehr gültig oder noch nicht eingelöst.")
        server = self.row("SELECT server.*, host.hash AS host_hash FROM server JOIN host ON host.id = server.host "
                          "WHERE host.address = ? COLLATE NOCASE AND server.port = ? AND host.disabled = 0 AND server.state <> 'deleted'", address, port)
        if not server:
            raise Problem("Dieser Server ist nicht angemeldet")
        if json.loads(server["spec"])["locked"]:
            raise Problem("Dieser Server ist zurzeit gesperrt")
        ticket = secrets.token_urlsafe(24)
        with self.transaction() as db:
            db.execute("DELETE FROM ticket WHERE expires_at < ? OR account = ?", (now(), account["id"]))
            db.execute("INSERT INTO ticket VALUES (?, ?, ?, ?)", (digest(ticket), account["id"], server["id"], now() + TICKET_SECONDS))
        return {"ticket": ticket, "pass": make_pass(server["host_hash"], account["public"], server["id"], self.role_of(account, server))}

    def join(self, host, server_id, ticket):
        """Loest eine Eintrittskarte ein und macht die neue Verbindung zur einzigen dieses Kontos."""
        with self.transaction() as db:
            entry = db.execute("SELECT * FROM ticket WHERE hash = ?", (digest(ticket),)).fetchone()
            server = db.execute("SELECT * FROM server WHERE id = ? AND host = ?", (server_id, host["id"])).fetchone()
            if not entry or not server or entry["server"] != server["id"] or entry["expires_at"] < now():
                raise Problem("Deine Anmeldung ist abgelaufen. Bitte verbinde dich noch einmal.")
            db.execute("DELETE FROM ticket WHERE hash = ?", (entry["hash"],))
            account = db.execute("SELECT * FROM account WHERE id = ?", (entry["account"],)).fetchone()
            reason = self.refusal(account)
            if reason:
                return {"ok": False, "reason": reason}
            session = secrets.token_hex(16)
            # Das Konto ist der Schluessel der Tabelle: Mehr als eine Sitzung kann es gar nicht geben.
            db.execute("INSERT OR REPLACE INTO session VALUES (?, ?, ?, ?, ?)", (account["id"], session, server["id"], now(), now()))
        return {"ok": True, "account": account["public"], "session": session, "role": self.role_of(account, server)}

    def refusal(self, account):
        """Warum ein Konto nicht spielen darf, sonst leer"""
        if account["operator"]:
            return ""
        ban = self.find_ban(account["id"])
        if ban:
            return self.describe_ban(ban)
        return "" if self.has_game(account["id"]) else "Dein Key wurde zurückgezogen."

    # ------------------------------------------------------------ Rechner und Server

    @staticmethod
    def check_host(name, address, first_port, last_port, max_servers):
        name, address = clean_text(name, 60), clean_text(address, 100)
        if not name or not re.fullmatch(r"[A-Za-z0-9.-]+", address):
            raise Problem("Name oder Adresse ungültig")
        config = {"firstPort": int(first_port), "lastPort": int(last_port), "maxServers": int(max_servers)}
        if not 1024 <= config["firstPort"] <= config["lastPort"] <= 65535 or not 1 <= config["maxServers"] <= 1000:
            raise Problem("Ports oder Anzahl der Spielserver ungültig")
        return name, address, json.dumps(config)

    def make_host_key(self):
        letters = "".join(secrets.choice(KEY_LETTERS) for _ in range(20))
        letters += key_check(letters)
        return "SYSTEM-" + "-".join(letters[i:i + 5] for i in range(0, 25, 5)), self.hash_key("system:" + letters)

    def add_host(self, name, address, first_port=7777, last_port=7876, max_servers=10):
        """Neuer Systemserver. Liefert seinen Key, der nur jetzt zu sehen ist. Gespeichert wird nur der Hash."""
        values = self.check_host(name, address, first_port, last_port, max_servers)
        key, hashed = self.make_host_key()
        try:
            with self.transaction() as db:
                db.execute("INSERT INTO host (name, address, config, hash, key_hash) VALUES (?, ?, ?, ?, ?)", (*values, secrets.token_hex(32), hashed))
                self.log("system", f"Systemserver {values[0]} angelegt")
        except sqlite3.IntegrityError:
            raise Problem("Einen Systemserver mit diesem Namen gibt es schon") from None
        return key

    def change_host(self, host_id, *values):
        values = self.check_host(*values)
        try:
            with self.transaction() as db:
                db.execute("UPDATE host SET name = ?, address = ?, config = ? WHERE id = ?", (*values, host_id))
        except sqlite3.IntegrityError:
            raise Problem("Einen Systemserver mit diesem Namen gibt es schon") from None
        self.write_list()

    def renew_host_key(self, host_id):
        """Der alte Key und der laufende Zugang gelten sofort nicht mehr."""
        key, hashed = self.make_host_key()
        with self.transaction() as db:
            if not db.execute("UPDATE host SET key_hash = ?, hash = ?, run_id = '', seen_at = 0 WHERE id = ?", (hashed, secrets.token_hex(32), host_id)).rowcount:
                raise Problem("Diesen Systemserver gibt es nicht")
            self.log("system", "Neuer Key für einen Systemserver", host_id)
        return key

    def start_host(self, key, run_id):
        """"Hallo, ich bin ein Systemserver, darf ich starten?" Bei Ja gibt es einen Zugang, der nur fuer diesen Lauf gilt."""
        letters = re.sub(r"[\s-]", "", key.upper()).removeprefix("SYSTEM")
        try:
            letters = normalize_key(letters)
        except Problem:
            raise Problem("Dieser Key ist nicht richtig geschrieben") from None
        run_id = clean_text(run_id, 64)
        token = secrets.token_urlsafe(32)
        with self.transaction() as db:
            host = db.execute("SELECT * FROM host WHERE key_hash = ?", (self.hash_key("system:" + letters),)).fetchone()
            if not host:
                raise Problem("Dieser Key ist ungültig")
            reason = "Dieser Systemserver ist gesperrt" if host["disabled"] else ""
            if not reason and host["run_id"] != run_id and host["seen_at"] > now() - RUN_SECONDS:
                reason = f"Dieser Systemserver läuft schon auf einem anderen Rechner. Ist der gerade ausgefallen, warte {RUN_SECONDS} Sekunden."
            if not reason:
                db.execute("UPDATE host SET hash = ?, run_id = ?, seen_at = ? WHERE id = ?", (digest(token), run_id, now(), host["id"]))
            self.log("system", f"{host['name']}: Start " + (f"abgelehnt. {reason}" if reason else "erlaubt"), host["id"])
        if reason:
            raise Problem(reason)
        return {"token": token, "name": host["name"], **self.host_config(host)}

    @staticmethod
    def host_config(host):
        config = json.loads(host["config"])
        return {"address": host["address"], "ports": [config["firstPort"], config["lastPort"]]}

    def host_by_token(self, token):
        host = self.row("SELECT * FROM host WHERE hash = ? AND disabled = 0", digest(token or ""))
        if not host:
            raise PermissionError
        return host

    def create_server(self, host, name, settings, description="", owner=None, public=True):
        spec = check_spec({"id": secrets.token_hex(6), "rev": 1, "name": name, "description": description, "desired": "running",
                           "public": public, "settings": settings})
        with self.transaction() as db:
            if not db.execute("SELECT 1 FROM host WHERE id = ? AND disabled = 0", (host,)).fetchone():
                raise Problem("Diesen Systemserver gibt es nicht")
            db.execute("INSERT INTO server (id, host, spec, owner, created_at) VALUES (?, ?, ?, ?, ?)", (spec["id"], host, json.dumps(spec), owner, now()))
            self.log("server", f"{spec['name']} angelegt", host, spec["id"])
        return spec["id"]

    def change_server(self, server_id, actor, **changes):
        """Neuer Sollzustand. Der Agent holt ihn sich bei seiner naechsten Meldung."""
        with self.transaction() as db:
            server = db.execute("SELECT * FROM server WHERE id = ?", (server_id,)).fetchone()
            if not server:
                raise Problem("Diesen Server gibt es nicht")
            spec = json.loads(server["spec"])
            if spec["desired"] == "deleted":
                raise Problem("Dieser Server ist gelöscht")
            if changes.pop("restart", False):
                changes["restarts"] = spec["restarts"] + 1
            spec = check_spec({**spec, **changes, "rev": spec["rev"] + 1})
            db.execute("UPDATE server SET spec = ? WHERE id = ?", (json.dumps(spec), server_id))
            self.log("server", f"{spec['name']}: {actor} ändert {', '.join(sorted(changes))}", server["host"], server_id)
        self.write_list()

    def assign_owner(self, server_id, email, paid_until):
        account = None
        if email:
            entry = self.row("SELECT id FROM account WHERE email = ?", clean_text(email, 200))
            if not entry:
                raise Problem("Dieses Konto gibt es nicht")
            account = entry["id"]
        with self.transaction() as db:
            db.execute("UPDATE server SET owner = ?, paid_until = ? WHERE id = ?", (account, paid_until, server_id))
            self.log("server", f"Mieter gesetzt: {email or 'keiner'}", server=server_id)

    def sync(self, host, report):
        """Regelmaessige Meldung eines Agents. Nimmt den Stand entgegen und antwortet mit allem, was er wissen muss."""
        if not isinstance(report, dict):
            raise Problem("Ungültige Meldung")
        kicks = []
        with self.transaction() as db:
            # Welche Spielserver noch nie irgendwo liefen. Bei allen anderen muss der Systemserver den Spielstand haben.
            fresh = [row["id"] for row in db.execute("SELECT id FROM server WHERE host = ? AND state = 'new'", (host["id"],))]
            info = report.get("host") if isinstance(report.get("host"), dict) else {}
            db.execute("UPDATE host SET seen_at = ?, info = ? WHERE id = ?", (now(), json.dumps(info)[:4000], host["id"]))
            for entry in report.get("servers", [])[:500]:
                kicks += self.take_server(db, host, entry)
            for event in report.get("events", [])[:500]:
                self.take_event(db, host, event)
            specs = [json.loads(row["spec"]) for row in db.execute("SELECT spec FROM server WHERE host = ? AND state <> 'deleted'", (host["id"],))]
            bans = [row["public"] for row in db.execute(
                "SELECT DISTINCT public FROM ban JOIN account ON account.id = ban.account WHERE lifted_at = 0 AND operator = 0 AND (ends_at = 0 OR ends_at > ?)", (now(),))]
        self.write_list()
        self.announce_servers()
        return {"servers": specs, "kicks": kicks, "bans": bans, "fresh": fresh, **self.host_config(host)}

    def take_server(self, db, host, entry):
        spec = check_spec(entry.get("spec"))
        row = db.execute("SELECT * FROM server WHERE id = ?", (spec["id"],)).fetchone()
        if row and row["host"] != host["id"]:
            raise Problem(f"Server {spec['id']} gehört zu einem anderen Systemserver")
        if not row:  # auf dem Rechner selbst mit owgctl angelegt
            db.execute("INSERT INTO server (id, host, spec, created_at) VALUES (?, ?, ?, ?)", (spec["id"], host["id"], json.dumps(spec), now()))
        elif spec["rev"] > json.loads(row["spec"])["rev"]:
            db.execute("UPDATE server SET spec = ? WHERE id = ?", (json.dumps(spec), spec["id"]))
        players = [p for p in entry.get("players", [])[:500] if isinstance(p, dict) and ACCOUNT_ID.fullmatch(str(p.get("account")))]
        port = entry.get("port") if isinstance(entry.get("port"), int) else 0
        db.execute("UPDATE server SET state = ?, port = ?, players = ?, status = ? WHERE id = ?",
                   (clean_text(entry.get("state", ""), 20), port, len(players), json.dumps(entry.get("status") or {})[:4000], spec["id"]))
        return self.take_players(db, spec["id"], players)

    def take_players(self, db, server_id, players):
        kicks, present = [], set()
        for player in players:
            account = db.execute("SELECT * FROM account WHERE public = ?", (player["account"],)).fetchone()
            session = clean_text(player.get("session", ""), 64)
            reason = self.refusal(account) if account else "Dieses Konto gibt es nicht mehr."
            current = account and db.execute("SELECT * FROM session WHERE account = ?", (account["id"],)).fetchone()
            if not reason and current and current["id"] != session and current["seen_at"] > now() - SESSION_SECONDS:
                reason = "Dein Konto hat sich an anderer Stelle angemeldet."
            if reason:
                kicks.append({"server": server_id, "session": session, "reason": reason})
                continue
            if current and current["id"] == session:
                db.execute("UPDATE session SET seen_at = ? WHERE account = ?", (now(), account["id"]))
            else:  # waehrend eines Ausfalls mit Notpass gekommen oder abgelaufen
                db.execute("INSERT OR REPLACE INTO session VALUES (?, ?, ?, ?, ?)", (account["id"], session, server_id, now(), now()))
            present.add(account["id"])
        for row in db.execute("SELECT account, started_at FROM session WHERE server = ?", (server_id,)).fetchall():
            if row["account"] not in present and row["started_at"] < now() - JOIN_SECONDS:
                db.execute("DELETE FROM session WHERE account = ?", (row["account"],))
        return kicks

    def take_event(self, db, host, event):
        """Der Agent wiederholt Meldungen, bis er eine Antwort bekommt. Jede zaehlt trotzdem nur einmal."""
        if not isinstance(event, dict):
            return
        event_id = clean_text(str(event.get("id", "")), 64)
        if not event_id or db.execute("INSERT OR IGNORE INTO seen_event VALUES (?, ?, ?)", (host["id"], event_id, now())).rowcount == 0:
            return
        server = db.execute("SELECT * FROM server WHERE id = ? AND host = ?", (str(event.get("server", "")), host["id"])).fetchone()
        server_id = server["id"] if server else None
        kind, text = clean_text(str(event.get("kind", "")), 30), clean_text(str(event.get("text", "")), 500)
        at = event.get("at") if isinstance(event.get("at"), int) else now()
        self.log(kind, text, host["id"], server_id, min(at, now()))
        if kind in ("ban", "unban"):
            # Sperren des Betreibers gelten ueberall. Ob er es wirklich ist, sagt unser eigener Kontostand, nicht der Spielserver.
            issuer = db.execute("SELECT * FROM account WHERE public = ? AND operator = 1", (str(event.get("issuer")),)).fetchone()
            target = db.execute("SELECT * FROM account WHERE public = ?", (str(event.get("account")),)).fetchone()
            playing = issuer and db.execute("SELECT 1 FROM session WHERE account = ? AND server = ?", (issuer["id"], server_id)).fetchone()
            if not issuer or not target or not playing:
                return
            try:
                if kind == "ban":
                    self.ban(target["id"], event.get("minutes"), str(event.get("reason", "")), "Betreiber im Spiel")
                else:
                    self.lift_ban(target["id"], "Betreiber im Spiel")
            except Problem as problem:
                self.log("fehler", str(problem), host["id"], server_id)

    # ------------------------------------------------------------ Serverliste und Aufraeumen

    def server_list(self):
        servers = []
        for row in self.rows("SELECT server.*, host.address, host.seen_at FROM server JOIN host ON host.id = server.host "
                             "WHERE server.state = 'ready' AND host.disabled = 0 AND port > 0 ORDER BY server.created_at"):
            spec = json.loads(row["spec"])
            if spec["locked"] or not spec["public"] or spec["desired"] != "running" or row["seen_at"] < now() - HOST_SECONDS:
                continue
            values = spec["settings"]
            servers.append({
                "name": spec["name"], "description": spec["description"], "address": row["address"], "port": row["port"], "mode": values["pvp"],
                "warDelayMinutes": values["warDelayMinutes"], "epochs": "Mixed" if values["epochMode"] == "Mixed" else values["epoch"],
                "players": row["players"], "maxPlayers": values["maxPlayers"], "resourceMultiplier": values["resourceMultiplier"],
            })
        # Dazu die Eintraege von Hand. Laeuft unter derselben Adresse ein Server mit Agent, zaehlt nur der.
        taken = {(row["address"].lower(), row["port"]) for row in self.rows("SELECT address, port FROM server JOIN host ON host.id = server.host WHERE state <> 'deleted'")}
        for row in self.rows("SELECT entry FROM listed WHERE visible = 1 ORDER BY id"):
            entry = json.loads(row["entry"])
            if (entry["address"].lower(), entry["port"]) not in taken:
                servers.append(entry)
        return {"version": 1, "servers": servers}

    def save_listed(self, entry, listed_id=None, visible=True):
        """Eintrag von Hand anlegen oder aendern"""
        entry = check_listed(entry)
        with self.transaction() as db:
            for row in db.execute("SELECT id, entry FROM listed").fetchall():
                other = json.loads(row["entry"])
                if row["id"] != listed_id and (other["address"].lower(), other["port"]) == (entry["address"].lower(), entry["port"]):
                    raise Problem(f"{entry['address']}:{entry['port']} steht schon in der Liste")
            if listed_id is None:
                db.execute("INSERT INTO listed (entry, visible) VALUES (?, ?)", (json.dumps(entry), int(visible)))
            elif db.execute("UPDATE listed SET entry = ?, visible = ? WHERE id = ?", (json.dumps(entry), int(visible), listed_id)).rowcount == 0:
                raise Problem("Diesen Eintrag gibt es nicht")
        self.write_list()

    def delete_listed(self, listed_id):
        with self.transaction() as db:
            db.execute("DELETE FROM listed WHERE id = ?", (listed_id,))
        self.write_list()

    def import_list(self, text):
        """Liest eine vorhandene servers.json ein. Was schon da ist, bleibt, wie es ist. Bei einem Fehler wird nichts uebernommen."""
        try:
            entries = json.loads(text)["servers"]
            if not isinstance(entries, list):
                raise ValueError
        except (ValueError, KeyError, TypeError):
            raise Problem("Das ist keine gültige servers.json") from None
        known = {(entry["address"].lower(), entry["port"]) for entry in self.server_list()["servers"]}
        known |= {(e["address"].lower(), e["port"]) for e in (json.loads(row["entry"]) for row in self.rows("SELECT entry FROM listed"))}
        added = 0
        with self.transaction():
            for entry in map(check_listed, entries):
                if (entry["address"].lower(), entry["port"]) not in known:
                    known.add((entry["address"].lower(), entry["port"]))
                    self.save_listed(entry)
                    added += 1
        return added

    def write_list(self):
        if not self.list_file:
            return
        text = json.dumps(self.server_list(), ensure_ascii=False, indent=1) + "\n"
        with self.lock:
            if text == self.list_written:
                return
            # Erst fertig schreiben, dann tauschen: Niemand laedt je eine halbe Liste.
            partial = self.list_file.with_suffix(".neu")
            partial.write_text(text, encoding="utf-8")
            partial.chmod(0o644)
            partial.replace(self.list_file)
            self.list_written = text

    def clean_up(self):
        """Laeuft regelmaessig: Abgelaufenes loeschen, unbezahlte Server sperren, Liste auffrischen."""
        with self.transaction() as db:
            db.execute("DELETE FROM session WHERE seen_at < ?", (now() - SESSION_SECONDS,))
            db.execute("DELETE FROM ticket WHERE expires_at < ?", (now(),))
            db.execute("DELETE FROM code WHERE expires_at < ?", (now(),))
            db.execute("DELETE FROM web_session WHERE expires_at < ?", (now(),))
            db.execute("DELETE FROM event WHERE at < ?", (now() - KEEP_EVENTS_SECONDS,))
            db.execute("DELETE FROM seen_event WHERE at < ?", (now() - KEEP_EVENTS_SECONDS,))
            for row in db.execute("SELECT id, spec FROM server WHERE paid_until > 0 AND paid_until < ? AND state <> 'deleted'", (now(),)).fetchall():
                spec = json.loads(row["spec"])
                if not spec["locked"] and spec["desired"] != "deleted":
                    self.change_server(row["id"], "Miete abgelaufen", locked=True)
        self.write_list()

    # ------------------------------------------------------------ Verwaltung

    def add_staff(self, name, password, totp):
        self.check_new_password(password)
        with self.transaction() as db:
            db.execute("INSERT OR REPLACE INTO staff (name, password, totp) VALUES (?, ?, ?)", (clean_text(name, 40), hash_password(password), totp))
            db.execute("DELETE FROM web_session WHERE staff = ?", (clean_text(name, 40),))

    def set_operator(self, email, value):
        with self.transaction() as db:
            if db.execute("UPDATE account SET operator = ? WHERE email = ?", (int(value), clean_text(email, 200))).rowcount == 0:
                raise Problem("Dieses Konto gibt es nicht")
            self.log("konto", f"Betreiberrecht {'vergeben' if value else 'entzogen'}")

    def open_web_session(self, staff=None, account=None, seconds=12 * 3600):
        token = secrets.token_urlsafe(32)
        with self.transaction() as db:
            db.execute("INSERT INTO web_session VALUES (?, ?, ?, ?)", (digest(token), staff, account, now() + seconds))
        return token

    def web_session(self, token):
        return self.row("SELECT * FROM web_session WHERE hash = ? AND expires_at > ?", digest(token or ""), now())

    def close_web_session(self, token):
        with self.transaction() as db:
            db.execute("DELETE FROM web_session WHERE hash = ?", (digest(token or ""),))

    def update_settings(self, server_id, actor, values, name=None, description=None, public=None):
        changes = {"settings": check_settings(values), "restart": True}
        for key, value in (("name", name), ("description", description), ("public", public)):
            if value is not None:
                changes[key] = value
        self.change_server(server_id, actor, **changes)
