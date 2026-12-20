# SideFilter (VST3) – Filter mit Sidechain für FL Studio

Ein Filter-Plugin, das von einem **anderen Kanal** gesteuert wird (Sidechain), zum Beispiel: die Kick öffnet den Filter vom Bass
oder duckt ihn.

## So benutzt du es in FL Studio (zwei Kanäle)
1. **Kick-Kanal** (Sender): SideFilter laden -> oben **SEND** wählen -> Sidechain-Kanal z. B. **Kanal 1**.
   Der Ton der Kick läuft ganz normal weiter, das Plugin schickt nur eine Kopie an Kanal 1.
2. **Bass-Kanal** (Empfänger): SideFilter laden -> **FILTER** wählen, Quelle **KANAL**, Sidechain-Kanal **Kanal 1**.
   Oben im Display steht "VERBUNDEN MIT KANAL 1", sobald der Sender Signal schickt.
3. Regler: **Cutoff** (Grundstellung), **Filter Amount** (wie weit die Kick den Filter öffnet; negativ = schließt),
   **Duck** (zusätzlich Lautstärke absenken), **Threshold/Attack/Release/Curve** formen die Reaktion,
   **Det. HPF** filtert Bässe aus dem Auslöser.
- Quelle **HOST** nutzt den normalen Sidechain-Eingang des Plugins (in FL: Mixer-Kanal -> "Sidechain to this track" und im Plugin-Wrapper den Sidechain-Eingang wählen).
- Quelle **INTERN** nutzt das eigene Eingangssignal.
- Sender und Empfänger müssen in FL im selben Prozess laufen (Standard, nicht "Make bridged").
- Reihenfolge im Mixer egal; bei ungünstiger Reihenfolge reagiert der Empfänger höchstens einen Audio-Block (wenige ms) später.
- Filter-Typen: LP 12/24, HP 12/24, Bandpass, Notch.
- Automation: Rechtsklick auf einen Regler öffnet das FL-Menü ("Create automation clip").

## Bauen (ohne Visual Studio) – GitHub Actions
1. Neues privates Repository auf github.com, ALLE Dateien dieses Ordners hochladen (auch den versteckten Ordner `.github`).
2. Reiter **Actions** -> Build abwarten (ca. 10 Minuten) -> Artifact `SideFilter-VST3-Windows` herunterladen.
3. `SideFilter.vst3` nach `C:\Program Files\Common Files\VST3` kopieren, in FL: Plugins neu suchen.
