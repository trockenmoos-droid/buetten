# BÜTTEN – Handbuch (v1.0)

BÜTTEN liest eine Tuschezeichnung wie eine Partitur. Ein Lesekopf fährt von links nach
rechts über das Blatt. Was er dabei sieht, wird zu Klang:

| auf dem Blatt | im Klang |
|---|---|
| Höhe (unten → oben) | Tonhöhe (tief → hoch) |
| Tuschemenge | Lautstärke der Teiltöne |
| feiner, satter Strich | einzelner Ton |
| breiter Pinselstrich | Klangband (viele Teiltöne nebeneinander) |
| lavierte Fläche, verdünnte Tusche | Rauschen um die jeweilige Tonhöhe |
| leeres Papier | Stille, oder mit niedriger *Schwelle* das Knistern der Papierfasern |

Technisch: Das Bild wird in 192 Zeilen × 1024 Spalten zerlegt. Jede Zeile ist ein
Oszillator pro Stimme, also bis zu 1536 Teiltöne bei 8 Stimmen.

## Spielen

Eine MIDI-Note startet eine Stimme. **C3** (MIDI 60, Ableton-Benennung) spielt das Blatt
in der eingestellten Lage, andere Tasten transponieren das ganze Bild. Pitch-Bend: ±2 Halbtöne.

## Oben

- **Presets** mit `<` `>` oder über das Menü: 24 Presets „by trockenmoos“. Die meisten bringen ihr eigenes Blatt mit.
- **Blatt:** alle eingebauten Blätter, also zehn Tuschezeichnungen von Christoph Campregher und acht im Code
  gezeichnete, dazu „Eigenes Bild laden…“.
- **Bild laden:** eigene Zeichnung (PNG, JPG, GIF). Auch per Doppelklick auf das Blatt oder
  per Drag & Drop. Das Bild wird im Projekt gespeichert.
- **fix:** Das aktuelle Blatt bleibt beim Presetwechsel liegen. Damit kann man die Klänge
  aller Presets auf der eigenen Zeichnung ausprobieren.

## Das Blatt

- Die grüne Linie ist der Lesekopf, der helle Schleier um sie herum seine Breite.
- Mit **NEUSTART** hat jede Note ihren eigenen Lesekopf. Dann sieht man mehrere Linien.
- Mit der Maus über das Blatt **ziehen** setzt den Lesebereich (Anfang/Ende). Mit **Alt + Klick**
  wird wieder das ganze Blatt gelesen.
- Links zeigt die Leiste die Oktaven (C1, C2 …), rechts, welche Zeilen gerade klingen.
- Das Blatt wird immer auf die ganze Fläche gezogen, genau so, wie der Lesekopf es liest.

## Regler

**Lesekopf**
- *Lauf*: Sekunden für einen Durchgang (0,25–120 s). Mit **SYNC** stattdessen *Takte* (¼–64);
  läuft der Song, ist der Lesekopf an die Songposition gekoppelt.
- *Breite*: schmal = scharfe Konturen, rhythmisch. Breit = verwischt, flächig.
- *Anfang / Ende*: Lesebereich (siehe oben).
- *Richtung*: vor, zurück, Pendel.

**Tonhöhe**
- *Basis*: Tonhöhe der untersten Bildzeile (bei C3).
- *Umfang*: wie viele Oktaven die Bildhöhe überspannt.
- *Abbildung*: linear (Hz gleichmäßig, klingt oben gedrängt, unten weit), logarithmisch
  (musikalisch gleichmäßig), Skala (jede Zeile rastet auf den nächsten Skalenton ein).
- *Skala*: nur bei Abbildung „Skala“.

**Tusche**
- *Kontrast*: trennt satte Tusche von Grautönen.
- *Schwelle*: wie viel vom Papier mitklingt. Ganz links rauschen Fasern und Körnung mit.
- *Lavierung*: wie stark verdünnte Tusche zu Rauschen wird. Satte Striche bleiben Töne.
- *Stereo*: verteilt benachbarte Zeilen links/rechts.
- *Dynamik*: 0 = volle und leere Stellen fast gleich laut, 1 = die Tuschemenge bestimmt die Lautstärke.

**Hüllkurve** Attack, Decay, Sustain, Release, pro Note.
**Filter** Tiefpass, Bandpass oder Hochpass, mit Frequenz und Resonanz.
**Hall** Raum, Dämpfung, Anteil.
**Blatt – NEGATIV** liest das Papier statt der Tusche: Bei sehr dunklen Blättern
(Nachtblatt, Herzen, Saturn) klingen dann die ausgesparten hellen Stellen.
**Ausgang – Pegel** mit sanftem Schutzbegrenzer.

## Tipps für eigene Zeichnungen

- Querformat liest sich am natürlichsten (Zeit läuft nach rechts). Hochformat geht auch,
  der Durchgang ist dann „dichter“.
- Waagrechte Striche sind gehaltene Töne, senkrechte sind Akkord-Cluster oder Schläge, schräge sind Glissandi.
- Für Melodien: Abbildung „Skala“, Breite niedrig, Kontrast hoch.
- Für Flächen: große Lavierungen, Breite hoch, Lavierung hoch, lange Hüllkurve.
- Fotos vom Handy funktionieren. Der Papierton wird automatisch erkannt. Ein ungleichmäßig
  ausgeleuchtetes Foto lässt eine Ecke rauschen; dann *Schwelle* erhöhen.

## Geplant

- **Ausbluten:** Die Zeichnung verändert sich langsam beim Lesen, die Tusche läuft aus.
