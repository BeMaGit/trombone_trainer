# Trombone Trainer

![Logo](assets/logo.png)

Firmware für den **M-VAVE FM-1**: Zugtabelle, Etüden, Metronom und Quiz für die B-Tenorposaune, mit deutschen und englischen Notennamen. Sie ersetzt die installierte Firmware; zurück geht es jederzeit über den [FM-1 Firmware Hub](https://thefirmwarehub.com).

**Stand:** am PC-Simulator getestet und für den Chip gebaut, auf einem echten FM-1 noch nicht ausprobiert.

## Bedienung

| Taste | Funktion | Regler | Funktion |
|---|---|---|---|
| ENV | Zugtabelle | SELECT | Tonart (Quintenzirkel), in Listen: Auswahl |
| SEQ | Etüden | ALGORITHM | Tonleiter, in Listen: Kategorie / Wert |
| ARP | Metronom | KNOB 1 | Tempo |
| EDIT | Quiz | KNOB 2 | Notengröße (5 Stufen), im Metronom: Unterteilung |
| GLO | Einstellungen | KNOB 3 | Klick-Lautstärke |
| HOME | Menü | KNOB 4 | Zug-Glissando |
| LFO | Notennamen Deutsch / Englisch | PRESETS | Klang |
| FX | Bordun auf dem Grundton | MASTER | Lautstärke |
| PLAY | Start / Stopp | | |
| REC | Tap-Tempo, in der Etüde: Loop | | |
| SEL | öffnen; Zugtabelle: Tonleiter anhören; Etüde: Modus | | |
| OCT– / OCT+ | Oktave der Tasten | | |

### Zugtabelle
Die Tasten der gewählten Tonart leuchten (abschaltbar oder nur Grundton). Die Zeilen der Tabelle sind die Naturtöne, die Spalten die Züge 1–7. Die gespielte Note ist gold gefüllt, alternative Züge haben einen Goldrahmen. Daneben steht sie im Notensystem mit beiden Namen (z. B. **Es | E♭**, darunter es | E♭3), unten fährt der Zug in die Position. `2↑` heißt: Zug etwas höher nehmen, weil der 7. Naturton tief ist. `V` heißt: mit Quartventil.

10 Skalen: Dur, Moll (natürlich, harmonisch, melodisch), Dorisch, Mixolydisch, Dur- und Moll-Pentatonik, Blues, chromatisch.

### Etüden (38)
| Kategorie | Inhalt |
|---|---|
| Einspielen | Lange Töne, Nachbartöne, Naturton-Bindungen 1–4, tiefe Lage und Pedaltöne |
| Zuglagen | 1.–3. Zug, 1.–4. Zug, weite Wege, 6./7. Zug, Wechsellagen, Glissando, chromatisch |
| Technik | Tonleitern, Terzen, Dreiklänge, Legato, Staccato, punktiert, Synkopen, Triolen- und Doppelzunge, Quinten/Oktaven |
| Stücke | Choral, Marsch, Walzer, Blues, Ode an die Freude, Stille Nacht, Jingle Bells |
| Blattspiel | Zufallsnoten in drei Stufen, SAVE würfelt neu |

Technik, Stücke und Blattspiel folgen der gewählten Tonart. Einspielen und Zuglagen stehen fest, weil es dort um bestimmte Züge geht. Unter jeder Note stehen Name und Zug.

Modi (SEL):
- **Vorspielen**: der FM-1 spielt.
- **Mitspielen**: nur der Klick, du spielst Posaune (oder die Tasten).
- **Warten**: es geht erst weiter, wenn die richtige Taste gedrückt ist; sie leuchtet.

Wer auf den Tasten oder über MIDI mitspielt, bekommt eine Trefferquote. Die echte Posaune hört die Firmware nicht.

### Metronom
30–240 BPM, zehn Taktarten, Unterteilung, Tap-Tempo, Pendel, MIDI-Clock als Master. Mit PLAY läuft es auch auf der Zugtabelle. „Loop: Tempo steigern“ macht eine Etüde bei jedem Durchgang schneller.

### Quiz
Note → Zug (die 7 linken weißen Tasten sind Zug 1–7), Note → Taste, Gehör → Taste. Je drei Stufen, die beste Serie wird gespeichert.

### Einstellungen
Sprache, Bass-/Tenor-/Altschlüssel, Quartventil, Stimmung 430–450 Hz (Vorgabe 442), Klang, Hall, Glissando, Tastenlicht, Lautstärken, Bordun mit Quinte, Tempo-Steigerung, MIDI-Kanal, MIDI-Clock. Alles wird 2,5 s nach der letzten Änderung gespeichert, sobald nichts klingt.

## Installieren

Kennung des Pakets: `FM-1_74244100` (Version 1.0). Projekte, Klänge und Samples anderer Firmwares kann der Trombone Trainer nicht lesen.

Auf eigenes Risiko. Vorher ein Backup des FM-1 machen.

    pip install mido python-rtmidi
    git clone --branch v0.6.1 --depth 1 https://github.com/zvenson/dinghy.git vendor/dinghy   # nur falls vendor/dinghy fehlt
    python3 vendor/dinghy/tools/fm1_install.py dist/trombone-trainer-1.0.fwsc

Rettung: **OCT–** beim Einschalten halten → USB-Update-Modus; dort lässt sich jede Firmware installieren.

## Bauen und testen

    ./build.sh host tests/tour.txt     # am PC: Bildschirme als PNG, Ton als WAV (build/dinghy/build/host/)
    tests/check.sh                     # Etüden: Takte voll, Züge richtig, immer mindestens 3 Noten im Bild
    JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/fw-AC79_AIoT_SDK ./build.sh fw --release 1.0

`tools/gen_assets.py` erzeugt Schriften, Notenzeichen, Logo und Wellenformen neu.

## Lizenz

GPL-3.0-only, gebaut auf [Dinghy 0.6.1](https://github.com/zvenson/dinghy) (zvenson), Felucca (Leo Kuroshita, Hügelton Instruments) und SLOOP (isod89); siehe `vendor/dinghy/LICENSING.md`. Schriften: Barlow und Noto Music (SIL OFL 1.1).
