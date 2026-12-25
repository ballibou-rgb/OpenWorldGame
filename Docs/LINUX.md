# Linux: Debian/Ubuntu und Gentoo

Alle Skripte laufen auf beiden. Epic selbst testet nur Ubuntu 22.04 und Rocky Linux 8.
Voraussetzung ist ein 64-Bit-System (x86_64) mit **glibc**. Mit musl-Profilen von Gentoo läuft Unreal nicht.

## Pakete
Debian/Ubuntu:

```bash
sudo apt install -y git git-lfs curl python3 xz-utils unzip openssh-client tmux util-linux libicu-dev
```

Gentoo (als root):

```bash
emerge --ask --noreplace dev-vcs/git dev-vcs/git-lfs net-misc/curl dev-lang/python app-arch/xz-utils app-arch/unzip net-misc/openssh app-misc/tmux sys-apps/util-linux dev-libs/icu app-admin/sudo
```

Nur für `Scripts/cloud-build.sh`: `docker.io` (Debian/Ubuntu) oder `app-containers/docker` (Gentoo).

Den Compiler bringt Unreal selbst mit. Ein eigenes clang oder gcc ist nicht nötig, `CFLAGS` aus `make.conf` gelten nicht.

## RAM-Grenze beim Build
| System | Weg |
|---|---|
| mit systemd | `systemd-run --user`, einmalig `sudo loginctl enable-linger BENUTZER` |
| mit OpenRC | `Scripts/with-limit.sh` über `sudo` oder `doas`, fragt beim Start nach dem Passwort |

Unter OpenRC muss der Kernel `CONFIG_MEMCG` haben und der Dienst `cgroups` laufen. Empfohlen ist in `/etc/rc.conf`:

```text
rc_cgroup_mode="unified"
```

Greift die Grenze nicht, startet kein Build. `Scripts/engine.sh check` zeigt den Grund.

## Server als Dienst
| System | Datei |
|---|---|
| systemd | `Deploy/owg-server@.service` |
| OpenRC | `Deploy/owg-server.initd` |

Beide lesen `/etc/owg/<name>.env`, Vorlage ist `Deploy/example.env`. Die Anleitung steht oben in der jeweiligen Datei.

## Client starten
`Scripts/build.sh client` legt `spielstart.sh` in den Ordner `Dist/LinuxClient`. Den Ordner auf den Spielrechner kopieren und dort
einmal als normaler Benutzer ausführen:

```bash
./spielstart.sh --einrichten
```

Das legt einen Eintrag im Startmenü und, falls vorhanden, ein Symbol auf dem Desktop an. Beendet wird über `Esc` und "Spiel beenden".
