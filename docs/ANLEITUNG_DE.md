# Installation und Bedienung

Der aktuelle Entwicklungsstand ist auf keiner ESP32-Plattform physisch verifiziert. Die folgenden Schritte beschreiben die vorgesehene Bedienung mit überprüften Firmwaredateien. Details stehen im [Testbericht](TEST_REPORT.md).

## ESP32 installieren und einrichten

1. ESP32-Chip, Flash-Größe und Schnittstelle ermitteln. Die passende Variante für ESP32, ESP32-C3 oder ESP32-S3 und 4, 8 oder 16 MiB auswählen. Das Gerät vor einem Flash-Vorgang eindeutig identifizieren.
2. Die passende Factory-Datei per esptool an Adresse `0x0` schreiben oder aus dem [Quellcode mit PlatformIO](DEVELOPMENT.md) installieren. Die Factory-Datei kann vorhandene Einstellungen und Messwerte überschreiben. Zuerst eine benötigte Sicherung erstellen.
3. Beim ersten Start zwei verschiedene Passphrasen über die UART-Schnittstelle eingeben. Das Hilfsskript zeigt die Eingaben nicht an.

   ```sh
   .venv/bin/python scripts/provision.py /dev/ttyUSB0
   ```

4. Das WLAN `OpenScaleBridge-XXXXXX` auswählen. Im Browser `http://192.168.4.1/` öffnen und als `admin` mit der Admin-Passphrase anmelden. Oben rechts kann die Sprache gewechselt werden.
5. Unter **Netzwerk** das Heim-WLAN einstellen. Versteckte SSIDs können direkt eingetragen werden. DHCP ist der Standard. Bei Bedarf IP, Gateway, Netzmaske und DNS eingeben. Die voreingestellte POSIX-Zeitzone entspricht den Berliner Sommer- und Winterzeitregeln.
6. Sobald sich der Setup-Access-Point schließt, wieder mit dem Heim-WLAN verbinden und `http://openscalebridge.local/` oder die im Router angezeigte IP öffnen. Bei einem Verbindungsverlust schaltet sich der geschützte Access-Point nach etwa 45 Sekunden wieder ein.

## Waage und RUNALYZE

1. In **Waage** die Suche einschalten, die BS 444 durch einen Wiegevorgang wecken und **Geräte aktualisieren** wählen. Die erkannte Adresse übernehmen und speichern. Die Einstellung **Gespeicherte Messungen importieren** holt bei der nächsten Sitzung auch alte Datensätze, soweit die Waage sie anbietet.
2. In **Benutzer und RUNALYZE** Namen und möglichst die Waagenprofil-ID eintragen. Optionale Gewichtsgrenzen und die letzte bekannte Messung können bei der Zuordnung helfen. Gäste bleiben lokal. Uneindeutige Messungen erscheinen in **Messwerte** und lassen sich dort zuordnen.
3. Zuerst einen Wiegevorgang mit deaktiviertem Export prüfen. Anschließend den Personal-API-Token der richtigen Person in der lokalen Oberfläche hinterlegen. **RUNALYZE testen** prüft die Anmeldung über `ping`. Danach den Export und die gewünschten Analysewerte aktivieren.
4. Bei einem unklaren Export zuerst im Zielkonto nachsehen. Eine manuelle Wiederholung kann bei einem bereits angenommenen Request einen doppelten Eintrag erzeugen.

Die Oberfläche verwendet lokales HTTP. Sie sollte nur in einem vertrauenswürdigen Netz erreichbar sein. Der Bereich **System** bietet Diagnose, Sicherung der Einstellungen und Profile sowie signierte Updates, wenn der installierte Build einen Prüfschlüssel enthält. Zugangsdaten gehören nicht in die Sicherung. Ein Werksreset löscht lokale Messwerte und Einstellungen. Weitere Details stehen in [Installation](INSTALLATION.md), [OTA](OTA.md) und [Fehlerbehebung](TROUBLESHOOTING.md).
