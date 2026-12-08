# ESP32-Steuerung für den Mitsubishi Movemaster EX RV-M1

PlatformIO-Projekt, das einen Mitsubishi Movemaster EX RV-M1 über die RS232-Schnittstelle
seiner Drive Unit von einem ESP32 aus steuert.

Das Hauptprogramm [src/main.cpp](./src/main.cpp) verbindet sich testweise mit dem Roboter,
liest die aktuelle Position aus und fährt den Arm anschließend auf seine Origin-Position.

---

## 1. Hardware-Voraussetzung: Waveshare RS232 Board

> **Wichtig:** Der ESP32 darf **niemals direkt** an die RS232-Buchse des Roboters angeschlossen
> werden. RS232 arbeitet mit Pegeln von ca. ±12 V, der ESP32 verträgt nur 3,3 V. Ohne
> Pegelwandler wird der ESP32 sofort zerstört.

Verwendet wird das [Waveshare RS232 Board](https://www.waveshare.com/rs232-board.htm) mit
SP3232 und DB9-Buchse. Laut Waveshare unterstützt es Hardware-Flusskontrolle und führt UART,
RTS und CTS über den 6-poligen Anschluss heraus. Damit kann der ESP32 die RTS/CTS-Leitungen
des Roboters direkt bedienen; eine Brücke zwischen DB25-Pin 4 und 5 ist nicht erforderlich.

Das Board kann mit 3–5,5 V versorgt werden. Für ESP32-kompatible 3,3-V-TTL-Pegel `VCC` mit
**3,3 V** und `GND` mit `GND` des ESP32 verbinden. Die Versorgung mit 5 V würde auch höhere
TTL-Pegel erzeugen und darf nicht direkt mit den ESP32-GPIOs verbunden werden.

---

## 2. Anschlüsse am Roboter

Die Drive Unit des RV-M1 besitzt eine mit **`RS232C`** beschriftete **25-polige D-Sub-Buchse
(DB25, female)**. Das Kabel braucht daher einen **DB25-Stecker (male)**.

Belegung der Roboterseite:

| DB25-Pin | Signal | Richtung (aus Sicht des Roboters)        |
| -------: | ------ | ---------------------------------------- |
|        2 | TXD    | Ausgang – Roboter sendet                 |
|        3 | RXD    | Eingang – Roboter empfängt               |
|        4 | RTS    | Ausgang – Roboter ist empfangsbereit     |
|        5 | CTS    | Eingang – Gegenstelle ist empfangsbereit |
|        6 | DSR    | –                                        |
|        7 | GND    | Signalmasse                              |
|        8 | DCD    | –                                        |
|       20 | DTR    | –                                        |

---

## 3. ESP32 ↔ Waveshare RS232 Board (TTL-Seite)

| ESP32-Pin | Waveshare 6-pin UART-Signal | Bedeutung                                      |
| --------- | --------------------------- | ---------------------------------------------- |
| GPIO 17   | `T1IN`                      | ESP32-TX zum Roboter                           |
| GPIO 16   | `R1OUT`                     | ESP32-RX vom Roboter                           |
| GPIO 5    | `MCU-RTS`                   | ESP32-RTS zum Roboter-CTS (DB25-Pin 5)         |
| GPIO 18   | `MCU-CTS`                   | ESP32-CTS vom Roboter-RTS (DB25-Pin 4)          |
| 3V3       | `VCC`                       | Versorgung, ergibt 3,3-V-TTL-Pegel             |
| GND       | `GND`                       | Gemeinsame Masse                              |

Die Signalnamen `T1IN` und `R1OUT` entsprechen der Richtung am SP3232: ESP32-TX geht auf
`T1IN`, und `R1OUT` geht auf ESP32-RX. Die übrigen UART-Signale `MCU-RTS` und `MCU-CTS`
werden ebenfalls angeschlossen, damit die Hardware-Flusskontrolle funktioniert.

**Pull-up-Widerstand an der Sendeleitung (empfohlen):** Während der ESP32 bootet (Einschalten,
Reset, Flashen), ist GPIO 17 noch nicht konfiguriert und „floatet“. Das RS232 Board kann dieses
Rauschen als Zeichen an den Roboter weitergeben, der daraufhin einen Fehler piepst. Ein
**10-kΩ-Widerstand von GPIO 17 nach 3,3 V** hält die Leitung im Ruhepegel.
Die Software setzt den Pin zusätzlich gleich zu Beginn von `setup()` auf HIGH und schickt in
`begin()` vorsorglich zweimal `RS`, um einen evtl. Fehlerzustand zu löschen.

---

## 4. Waveshare RS232 Board ↔ Roboter (RS232-Seite)

Das DB9 des Waveshare Boards stellt die Daten- und Handshake-Signale bereit. Beim selbst
konfektionierten Kabel DB9 → DB25 werden sie wie folgt verbunden:

| Waveshare DB9-Pin | Signal | DB25-Pin am Roboter |
| ----------------- | ------ | ------------------- |
| 2                 | RXD    | 2 (TXD)             |
| 3                 | TXD    | 3 (RXD)             |
| 5                 | GND    | 7 (GND)             |
| 7                 | RTS    | 5 (CTS)             |
| 8                 | CTS    | 4 (RTS)             |

Die RTS/CTS-Leitungen werden gekreuzt, nicht miteinander gebrückt: Der ESP32 gibt über RTS
die Sendefreigabe an den Roboter, und empfängt über CTS dessen RTS-Signal. Die Modemleitungen
werden im DB25-Stecker verbunden:

```
DB25 Pin 6 (DSR) ── Pin 8 (DCD) ── Pin 20 (DTR) Modem-Steuerleitungen
```

### Fertiges RV-M1-Kabel mit DB9-Anschluss

Wenn du bereits das originale RV-M1-Kabel besitzt (siehe
[RV-M1 RS232 Cable details.pdf](../RV-M1%20Documentation/RV-M1%20RS232%20Cable%20details.pdf)),
ist es so belegt:

| DB9 (female, PC-Seite) | Aderfarbe | DB25 (male, RV-M1)              |
| ---------------------- | --------- | ------------------------------- |
| 2 RXD                  | rot       | 2 TXD                           |
| 3 TXD                  | blau      | 3 RXD                           |
| 8 CTS                  | gelb      | 4 RTS                           |
| 7 RTS                  | grün      | 5 CTS                           |
| 5 GND                  | Schirm    | 7 GND                           |
| 4 DTR + 6 DSR gebrückt | –         | 6 DSR + 8 DCD + 20 DTR gebrückt |

Die RTS/CTS-Adern des Kabels müssen mit den entsprechenden RTS/CTS-Signalen des Waveshare
Boards verbunden sein. Nicht zusätzlich DB25-Pin 4 und 5 brücken.

### Schirmung

Bei einem geschirmten Kabel den Schirm auf das Metallgehäuse des DB25-Steckers legen und
dort mit Pin 7 (GND) verbinden. Den Schirm nur **an einem Ende** auflegen, um Brummschleifen
zu vermeiden.

---

## 5. Schnittstellenparameter

Die Drive Unit des RV-M1 ist ab Werk so eingestellt:

| Parameter  | Wert                     |
| ---------- | ------------------------ |
| Baudrate   | 9600                     |
| Datenbits  | 7                        |
| Parität    | gerade (even)            |
| Stoppbits  | 2                        |
| Handshake  | RTS/CTS **und** XON/XOFF |
| Zeilenende | LF (`\n`) beim Senden    |

Die Baudrate wird an der Drive Unit per DIP-Schalter eingestellt – falls die Kommunikation
nicht funktioniert, dort die Einstellung prüfen und ggf. den Parameter `baudRate` in
`MovemasterRvM1::begin()` anpassen.

Der ESP32 nutzt dafür UART2 mit der Konfiguration `SERIAL_7E2`. Das Waveshare Board unterstützt
Hardware-Flusskontrolle; im Sketch wird `begin(rx, tx, rtsPin, ctsPin)` mit GPIO 5 (RTS) und
GPIO 18 (CTS) aufgerufen. XON/XOFF wertet die Klasse zusätzlich in Software aus.

### Write-only-Modus (ohne Rückkanal)

Der Write-only-Modus ist nur für eine Verbindung ohne funktionierenden Rückkanal gedacht.
Im Normalbetrieb mit dem Waveshare Board müssen TX/RX und RTS/CTS angeschlossen und
`WriteOnly` auf `false` gesetzt sein, damit Antworten gelesen und Fehler erkannt werden.

Für diesen Fall gibt es `robot.setWriteOnly(true)` (vor `begin()` aufrufen, in
[src/main.cpp](./src/main.cpp) über die Konstante `WriteOnly`):

* Befehle werden nur gesendet, Antworten werden nie angefordert.
* Statt auf `ER` zu warten, wartet die Klasse feste Zeiten (`setCommandWaitTime()`,
  `setMoveWaitTime()`, `setGripperWaitTime()`, `setNestWaitTime()`).
* Fehler des Roboters werden **nicht** erkannt, `readPosition()` liefert immer `false`.

Falls RTS/CTS absichtlich nicht verbunden werden kann, lässt sich `WriteOnly` auf `true`
setzen. Dann kann das Programm weder Antworten noch Roboterfehler auslesen.

---

## 6. Projekt bauen und flashen

```powershell
pio run                 # Firmware bauen
pio run --target upload # auf den ESP32 flashen
pio device monitor      # serielle Ausgabe ansehen (115200 Baud)
```

---

## 7. Die Klasse `MovemasterRvM1`

Deklaration: [include/MovemasterRvM1.h](./include/MovemasterRvM1.h),
Implementierung: [src/MovemasterRvM1.cpp](./src/MovemasterRvM1.cpp)

```cpp
MovemasterRvM1 robot(Serial2, UART_NUM_2);

robot.setDebugOutput(&Serial);
robot.begin(/*rx*/ 16, /*tx*/ 17, /*rts*/ 5, /*cts*/ 18);

robot.setSpeed(3);
robot.moveToOrigin();                       // "OG"
robot.moveTo(0.0f, 420.0f, 290.0f, -30.0f, 0.0f); // "MP"

MovemasterPosition position;
robot.readPosition(position);               // "WH"
```

Wichtige Methoden:

| Methode                    | Befehl      | Bedeutung                                      |
| -------------------------- | ----------- | ---------------------------------------------- |
| `begin()`                  | `WH`        | Port öffnen und Verbindung prüfen              |
| `reset()`                  | `RS`        | Drive Unit zurücksetzen                        |
| `nest()`                   | `NT`        | Mechanischer Nullpunktabgleich (Referenzfahrt) |
| `moveToOrigin()`           | `OG`        | Auf die Origin-Position fahren                 |
| `setSpeed()`               | `SP`        | Geschwindigkeit 0 (langsam) … 9 (schnell)      |
| `setToolLength()`          | `TL`        | Werkzeuglänge in mm                            |
| `setGripperClosed()`       | `GC` / `GO` | Greifer schließen / öffnen                     |
| `setGripPressure()`        | `GP`        | Greifkraft                                     |
| `moveTo()` / `moveDelta()` | `MP`        | Absolut / relativ verfahren                    |
| `rotateAxes()`             | `MJ`        | Achsen relativ drehen                          |
| `readPosition()`           | `WH`        | Aktuelle Position lesen                        |

Nach jedem Befehl fragt die Klasse mit `ER` den Fehlerstatus ab. Da die Drive Unit ihren
Befehlspuffer sequentiell abarbeitet, dient diese Antwort gleichzeitig als Bestätigung,
dass eine Bewegung abgeschlossen ist. Tritt ein Fehler auf, liefert die Methode `false`
und der Code ist über `lastErrorCode()` abrufbar; die Klasse sendet dann automatisch `RS`.

---

## 8. Sicherheitshinweise

* Vor dem ersten Test den Arbeitsbereich des Arms freiräumen.
* Den Not-Aus der Drive Unit in Reichweite haben.
* `nest()` (`NT`) fährt **alle Achsen gegen ihre Endschalter** – nur ausführen, wenn der Arm
  frei beweglich ist. Im Testprogramm ist das über die Konstante
  `RunMechanicalOriginSetting` standardmäßig aktiviert; nach dem Start fährt der Sketch daher
  automatisch `NT` und anschließend `OG`.
* `NT` ist nach **jedem Einschalten** der Drive Unit Pflicht: Positionierbefehle wie `OG`,
  `MP` oder `MJ` ohne vorheriges `NT` schalten den Roboter in den Fehlermodus II
  (Error-LED + Piepton). Wenn du zunächst nur den Greifer (`GO`/`GC`) testen möchtest, setze
  `RunMechanicalOriginSetting` auf `false`.
* Bei den ersten Versuchen eine niedrige Geschwindigkeit verwenden (`setSpeed(1)` … `setSpeed(3)`).
