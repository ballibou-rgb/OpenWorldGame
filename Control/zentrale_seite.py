"""Oeffentliche Webseite: Start, Epochen, Bilder, Server, Neuigkeiten, Kaufen. Texte und Name kommen aus der Verwaltung.
Alle Verweise sind ohne Domain geschrieben, die Seite laeuft deshalb unter jeder Adresse ohne Aenderung."""
import hashlib
import json
import re
import time
from html import escape
from pathlib import Path

from regeln import Problem, clean_text

STATIC = Path(__file__).resolve().parent / "web"
KINDS = {".css": "text/css", ".webp": "image/webp", ".ttf": "font/ttf", ".jpg": "image/jpeg", ".jpeg": "image/jpeg", ".png": "image/png"}
PAGES = {"/": "Start", "/epochen": "Epochen", "/bilder": "Bilder", "/server": "Server", "/neues": "Neuigkeiten", "/kaufen": "Kaufen"}
LEGAL = {"/impressum": "Impressum", "/datenschutz": "Datenschutz"}
# Name -> (Beschriftung, Vorgabe, mehrzeilig)
FIELDS = {
    "name": ("Name des Spiels", "OpenWorldGame", False),
    "motto": ("Ein Satz unter dem Namen", "Drei Epochen. Eine Welt. Deine Geschichte.", False),
    "beschreibung": ("Einleitung auf der Startseite", "Baue, jage, handle und kämpfe in einer gemeinsamen Welt. Grabe Tunnel, zähme Tiere und errichte mit deiner Gruppe "
                     "Burg, Langhaus oder Therme. Was du baust, bleibt stehen, solange du es schützt.", True),
    "preis": ("Preis, z. B. 24,99 €", "", False),
    "kaufen": ("Text auf der Kaufseite", "Das Spiel ist noch in Entwicklung und noch nicht zu kaufen.", True),
    "kaufadresse": ("Adresse des Shops (https://...), leer = kein Kaufknopf", "", False),
    "impressum": ("Impressum", "", True),
    "datenschutz": ("Datenschutz", "", True),
}
EPOCHS = (("roman", "Römische Antike", "Straßen, Aquädukte und Legionen. Rom baut für die Ewigkeit: mit Ziegeln, Beton und eiserner Disziplin.", "Kolonist, Siedler, Baumeister, Imperator"),
          ("medieval", "Mittelalter", "Burgen, Zünfte und Ritter. Hinter dicken Mauern wächst aus einem Bauernhof ein Fürstentum.", "Landmann, Handwerker, Ritter, König"),
          ("norse", "Wikinger", "Gestrandet am Fjord, die Axt in der Hand. Das Meer ist deine Straße, das Langhaus deine Burg.", "Gestrandeter, Seefahrer, Jarl, Seekönig"))
MODES = {"Always": "Jederzeit Kampf", "War": "Krieg nur nach Ansage", "Off": "Friedlich"}
EPOCH_NAMES = {"Mixed": "Alle Epochen", "Roman": "Rom", "Medieval": "Mittelalter", "Norse": "Wikinger"}
PICTURE = re.compile(r"[\w .()-]{1,100}\.(?:jpg|jpeg|png|webp)", re.I)


def load_static():
    """Name -> (Inhalt, Art). Nur diese Dateien sind je erreichbar, der Pfad aus der Adresse beruehrt nie die Platte."""
    return {path.name: (path.read_bytes(), KINDS[path.suffix]) for path in STATIC.iterdir() if path.suffix in KINDS}


FILES = load_static()
VERSION = hashlib.sha256(b"".join(FILES[name][0] for name in sorted(FILES))).hexdigest()[:10]


def scene(epoch, calm=False):
    return f'<div class="szene {epoch}{" ruhig" if calm else ""}" aria-hidden="true"><i></i><i></i><i></i></div>'


def html(title, body, hidden=False):
    robots = '<meta name="robots" content="noindex">' if hidden else ""
    return (f'<!DOCTYPE html><html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">{robots}<title>{escape(title)}</title>'
            f'<link rel="icon" href="/web/{VERSION}/wappen-norse.webp"><link rel="stylesheet" href="/web/{VERSION}/stil.css"></head><body>{body}</body></html>')


def long_text(value, limit):
    """Mehrzeiliger Text ohne Steuerzeichen"""
    lines = value.replace("\r", "")[:limit * 2].split("\n")
    return "\n".join(clean_text(line, 2000) for line in lines).strip()[:limit]


class Site:
    def __init__(self, kern, pictures):
        self.kern, self.pictures = kern, Path(pictures)

    # ------------------------------------------------------------ Einstellungen

    def values(self):
        stored = json.loads(self.kern.setting("webseite") or "{}")
        return {name: stored.get(name, default) for name, (_, default, _) in FIELDS.items()}

    def is_public(self):
        return self.kern.setting("webseite_offen") == "an"

    def missing(self):
        """Was vor dem Freigeben noch fehlt"""
        values = self.values()
        return [LEGAL[f"/{name}"] for name in ("impressum", "datenschutz") if not values[name]]

    def save(self, form):
        values = {name: long_text(form.get(name, ""), 20000) if many else clean_text(form.get(name, ""), 300) for name, (_, _, many) in FIELDS.items()}
        if not values["name"]:
            raise Problem("Der Name fehlt")
        if values["kaufadresse"] and not re.fullmatch(r"https://[^\s\"'<>]+", values["kaufadresse"]):
            raise Problem("Die Adresse des Shops muss mit https:// beginnen")
        self.kern.set_setting("webseite", json.dumps(values, ensure_ascii=False))

    def set_public(self, public):
        if public and self.missing():
            raise Problem("Vor dem Freigeben fehlt noch: " + " und ".join(self.missing()))
        self.kern.set_setting("webseite_offen", "an" if public else "aus")

    def save_news(self, form):
        title, text = clean_text(form.get("title", ""), 120), long_text(form.get("text", ""), 10000)
        if not title or not text:
            raise Problem("Überschrift und Text fehlen")
        with self.kern.transaction() as db:
            if form.get("id"):
                db.execute("UPDATE news SET title = ?, text = ?, visible = ? WHERE id = ?", (title, text, int(form.get("visible") == "1"), int(form["id"])))
            else:
                db.execute("INSERT INTO news (at, title, text, visible) VALUES (?, ?, ?, ?)", (int(time.time()), title, text, int(form.get("visible") == "1")))

    def delete_news(self, news_id):
        with self.kern.transaction() as db:
            db.execute("DELETE FROM news WHERE id = ?", (news_id,))

    def picture_names(self):
        if not self.pictures.is_dir():
            return []
        return sorted((path.name for path in self.pictures.iterdir() if path.is_file() and PICTURE.fullmatch(path.name)), key=str.lower)

    def picture(self, name):
        """(Inhalt, Art) oder None. Erlaubt ist nur, was wirklich im Bilderordner liegt."""
        if name not in self.picture_names():
            return None
        path = self.pictures / name
        return path.read_bytes(), KINDS[path.suffix.lower()]

    # ------------------------------------------------------------ Seiten

    def render(self, path, preview):
        """HTML oder None, wenn es die Seite nicht gibt. preview: ein Verwalter sieht die Seite, bevor sie offen ist."""
        values = self.values()
        if path not in PAGES and path not in LEGAL:
            return None
        if not self.is_public() and not preview:
            return html(values["name"], scene("norse") + f'<main class="held"><h1>{escape(values["name"])}</h1><div class="linie"></div><p>Hier entsteht etwas.</p>'
                        '<div class="reihe"><a class="knopf" href="/konto">Dein Konto</a></div></main>', hidden=True)
        content = {"/": self.start, "/epochen": self.epochs, "/bilder": self.gallery, "/server": self.servers, "/neues": self.news, "/kaufen": self.shop,
                   "/impressum": lambda v: self.legal(v, "impressum"), "/datenschutz": lambda v: self.legal(v, "datenschutz")}[path](values)
        links = "".join(f'<a href="{link}"{" aria-current=page" if link == path else ""}>{label}</a>' for link, label in PAGES.items() if link != "/")
        note = "" if self.is_public() else '<div class="meldung bad">Vorschau: Nur du als Verwalter siehst diese Seite. Freigeben kannst du sie in der Verwaltung unter Webseite.</div>'
        epoch = {"/epochen": "medieval", "/bilder": "roman", "/server": "medieval", "/kaufen": "roman"}.get(path, "norse")
        title = values["name"] if path == "/" else f"{PAGES.get(path) or LEGAL[path]} | {values['name']}"
        return html(title, '<a class="sprung" href="#inhalt">Zum Inhalt</a>' + scene(epoch, calm=path != "/")
                    + f'<header class="kopf"><a class="name" href="/">{escape(values["name"])}</a><nav style="display:contents">{links}</nav><a class="knopf" href="/konto">Konto</a></header>'
                    + f'<main id="inhalt">{note}{content}</main><footer class="fuss">' + "".join(f'<a href="{link}">{label}</a>' for link, label in LEGAL.items()) + "</footer>",
                    hidden=not self.is_public())

    def start(self, values):
        latest = self.news_boxes(2)
        news = f'<h2>Neuigkeiten</h2>{latest}<p><a href="/neues">Alle Neuigkeiten</a></p>' if latest else ""
        return (f'<section class="held"><h1>{escape(values["name"])}</h1><div class="linie"></div><p>{escape(values["motto"])}</p>'
                '<div class="reihe"><a class="knopf gross" href="/kaufen">Spiel holen</a><a class="knopf gross" href="/server">Server ansehen</a></div></section>'
                f'<div class="inhalt"><div class="box"><p class="text">{escape(values["beschreibung"])}</p></div>{self.epoch_cards()}{news}</div>')

    def epoch_cards(self):
        return '<div class="karten">' + "".join(f'<section class="box epoche"><img src="/web/{VERSION}/wappen-{key}.webp" alt="" width="130" height="130"><h2>{name}</h2><p>{text}</p></section>'
                                                 for key, name, text, _ in EPOCHS) + "</div>"

    def epochs(self, _values):
        return '<div class="inhalt"><h1>Drei Epochen, eine Welt</h1><p>Jede Epoche startet in einer anderen Landschaft und kann etwas, das den anderen fehlt. Wer ganz nach oben will, muss mit ihnen tauschen.</p>' + "".join(
            f'<section class="box"><h2>{name}</h2><div class="karten"><figure class="bilder"><img src="/web/{VERSION}/bild-{key}.webp" alt="{name}" width="960" height="540"></figure>'
            f'<div><p>{text}</p><p class="matt">Dein Weg: {ranks}</p></div></div></section>' for key, name, text, ranks in EPOCHS) + "</div>"

    def gallery(self, _values):
        shown = [(f"/bilder/{name}", re.sub(r"\.\w+$", "", name).replace("_", " ")) for name in self.picture_names()]
        shown = shown or [(f"/web/{VERSION}/bild-{key}.webp", f"{name} (gemalt)") for key, name, _, _ in EPOCHS]
        return '<div class="inhalt"><h1>Bilder</h1><div class="karten bilder">' + "".join(
            f'<figure><a href="{escape(link)}"><img src="{escape(link)}" alt="{escape(label)}" loading="lazy"></a><figcaption>{escape(label)}</figcaption></figure>' for link, label in shown) + "</div></div>"

    def servers(self, _values):
        servers = self.kern.server_list()["servers"]
        cards = "".join(
            f'<section class="box"><h2>{escape(entry["name"])}</h2><p>{escape(entry["description"])}</p><p>'
            + (f'<b class="good">{entry["players"]} von {entry["maxPlayers"]} Spielern online</b>' if "players" in entry else f'{entry["maxPlayers"]} Plätze')
            + f'<br><span class="matt">{MODES[entry["mode"]]}, {EPOCH_NAMES[entry["epochs"]]}</span></p><p class="mono">{escape(entry["address"])}:{entry["port"]}</p></section>' for entry in servers)
        return f'<div class="inhalt"><h1>Server</h1>{f"<div class=karten>{cards}</div>" if cards else "<div class=box><p>Zurzeit ist kein Server eingetragen.</p></div>"}</div>'

    def news_boxes(self, limit):
        return "".join(f'<article class="box"><h2>{escape(row["title"])}</h2><p class="matt">{time.strftime("%d.%m.%Y", time.localtime(row["at"]))}</p><p class="text">{escape(row["text"])}</p></article>'
                       for row in self.kern.rows("SELECT * FROM news WHERE visible = 1 ORDER BY at DESC, id DESC LIMIT ?", limit))

    def news(self, _values):
        return f'<div class="inhalt schmal"><h1>Neuigkeiten</h1>{self.news_boxes(50) or "<div class=box><p>Noch keine Neuigkeiten.</p></div>"}</div>'

    def shop(self, values):
        price = f'<p class="matt">Preis</p><h2>{escape(values["preis"])}</h2>' if values["preis"] else ""
        button = f'<a class="knopf gross" href="{escape(values["kaufadresse"])}" rel="noopener">Jetzt kaufen</a>' if values["kaufadresse"] else ""
        return (f'<div class="inhalt schmal"><h1>Kaufen</h1><section class="box">{price}<p class="text">{escape(values["kaufen"])}</p>{button}</section>'
                '<section class="box"><h2>Du hast schon einen Key?</h2><p>Gib ihn beim ersten Start im Spiel ein oder löse ihn in deinem Konto ein.</p><a class="knopf" href="/konto">Zum Konto</a></section></div>')

    @staticmethod
    def legal(values, name):
        return f'<div class="inhalt schmal"><h1>{LEGAL["/" + name]}</h1><div class="box"><p class="text">{escape(values[name]) or "Noch nicht eingetragen."}</p></div></div>'
