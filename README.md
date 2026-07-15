## Windsensor Yachta

![Windsnesor Yachta](project/pictures/Yachta_Windsensor.jpg)

Image: Wind Sensor Yachta

The initial idea for the Yachta wind sensor is based on a work by the user Yachta. He presented and published the wind sensor on [Thingiverse](https://www.thingiverse.com/thing:2261719). Udo took up the idea of ​​Yachta and modified the mechanics a little. The arms of the cup wheel have been separated. This makes 3D printing easier to implement. The electronics were completely redesigned by him. The microcontroller was removed and replaced with an ESP8266. A DC/DC converter module was installed so that the wind sensor can also be operated at 12V. The circuit board was created with the Windows software Sprint Layout and converted into Gerber files. Now is a new BCP available from Norbert.

![Windsnesor Yachta](project/pictures/Top_3D_Yachta.png)

Image: PCB board

The PCB project is listed on [Open Source Hardware Lab](https://oshwlab.com/) an can be edited with the webbased online [layout program EasyEDA](https://easyeda.com/norbert-walter/projects).

The board without components can be ordered from [Aisler](https://aisler.net/p/VTNPJWKQ) or direct in EasyEDA.

There are different firmware for the wind sensor. Both Udo and Julian ([Jukolein](https://github.com/jukolein/NMEA0183-Windsensor)) have created their own firmware versions with different functionality. Udo has also designed another wind sensor, which is a further development of the Yachta wind sensor. The functional principle and the electronics are identical. But you need a different board because the wind sensor is slimmer. Julian published the whole thing on [Github](https://github.com/jukolein/NMEA0183-Windsensor) and wrote his own firmware for the wind sensor, which can also be used for this wind sensor. 

The WiFi 1000 firmware is a firmware that can be used universally for various wind sensors and was originally developed by Norbert for the [WiFi 1000 wind sensor](https://gitlab.com/norbertwalter67/Windsensor_WiFi_1000). The current versions of the firmware can be found in the respective own repositories at Github and GitLab.

A lively exchange of experiences takes place in the German-speaking [sailing forum](https://www.segeln-forum.de/board194-boot-technik/board195-open-boat-projects-org/79131-windsensor-ii-iii/). You can also participate in English.

If you like to help or consider this project useful, please donate. Thanks for your support!

[![Donate](project/pictures/Donate.gif)](https://www.paypal.com/cgi-bin/webscr?cmd=_s-xclick&hosted_button_id=5QZJZBM252F2L)

## Technical characteristics

* Measuring wind speed and wind direction
* Robust mechanics
* Without special metal parts
* All parts can be found in the hardware store
* Easy 3D parts
* Weight app. 210g
* Weatherproof and UV stable
* No cabling for sensor signals
* Digital signal transmission with WiFi only
* 12V power supply utilizing top light power cable
* Using a ESP8266 for WiFi and data handling
* Update rate 1 samples per second
* No onboard instrument required
* Visualisation in OpenPlotter via laptop, mobile fone or tablett
* Web interface for operation
* No extra software required (display is the browser)
* Supporting  NMEA 0183 protocol
* Firmware update via Internet

## Create your own code

You have the option of creating your own code using the online [software development environment Gitpod](https://gitpod.io/#https://github.com/norbert-walter/Windsensor_Yachta). Follow this link and a finished development environment similar to PlatformIO will be created that runs in your browser with all code components. To compile the software, enter ***bash run*** in the terminal. In the workspace you will find the compiled binary code under ***.pio/build/d1_mini/firmware.bin***. With a right click you can download the binary file.

## Device flash process

With the [Web Flash Tool](https://norbert-walter.github.io/Windsensor_Yachta/flash_tool/esp_flash_tool.html) you can very easily flash the device with the firmware from the web browser. You need a Chrome or Edge browser and a USB connection cable. If the device is connected to the USB port of the computer, the serial connection can be selected and the flash process can then be started.

## Firmware characteristics

**Wind Sensor Yachta Firmware**
* Web configuration and graphical visualisation
* Webserver port 80
* TCP port 6666
* TCP NMEA0183 telegram MWV, VWR, VPW, INF
* JSON http://192.168.5.1/json
* Firmware update via Internet
* Android App

## This build — Moira V1.0 (AS5600 / "Yachta" type)

This board uses an **AS5600L** magnetic encoder for wind direction, a **DS18B20** for temperature, and an **SS40A** Hall sensor for wind speed. In the firmware this is **Wind Sensor Type = "Yachta"**.

**Important — AS5600L I2C address:** the **AS5600L** variant defaults to I2C address **0x40**, whereas the plain AS5600 uses **0x36**. The firmware now auto-detects both at boot (it probes 0x36, then 0x40) and points the driver at whichever answers, so wind direction works on either variant. If you build with an original AS5600 it still works. (Before this fix the driver was hardcoded to 0x36, so an AS5600L reported zero direction — magnitude 0 even with a magnet on the chip — while speed worked normally.)

**Important — sensor type:** do **not** select **"Yachta 2.0"** — that is the MT6701 variant (I2C address `0x06`), which this board does not have, so wind direction would read zero. The shipped default is now `"Yachta"`; if wind direction ever reads nothing, check this setting first on the **Settings** page, then confirm the boot serial log shows `Scan I2C at address 0x40: ready`.

### Connecting

The firmware runs as a standalone WiFi **access point** — connect your phone, tablet or laptop directly to it (no separate boat network is required):

* **WiFi network (SSID):** `MoiraWind` — change the password from the default on the **Settings** page
* **Web interface / app:** `http://192.168.5.1`
* **JSON data:** `http://192.168.5.1/json`
* **mDNS name:** `windsensor-<SensorID>.local` (e.g. `windsensor-0.local`)

> The access-point IP is `192.168.5.1`, **not** the `192.168.4.1` mentioned elsewhere in this document. This is deliberate, to avoid clashing with other ESP32 devices that default to `192.168.4.1`.

### Display & calibration

The web instrument shows a full **0–360° compass** with a clean readout on the gauge face (3-digit direction with a superscript degree symbol, and speed), red/green port/starboard bow markers that meet at 0°, and a yellow dead-downwind marker. Temperature has a **Temperature Offset** field on the **Settings** page (default 10.5 °C) to null out the self-heating of the sealed masthead enclosure. The connection-quality (CQ) readout and the copyright/version and device-name headers were removed for a clean display.

A full record of the firmware and UI changes — reliability fixes, the AS5600L address fix, WiFi/AP tuning, sensor-health telemetry, and the display pass — is in [`CODE_REVIEW.md`](CODE_REVIEW.md).

### Firmware update (OTA)

Firmware can be updated **over WiFi** — no USB needed once the unit is installed at the masthead:

1. Build in PlatformIO. Alongside `firmware.bin`, the build writes a version-stamped copy **`Windsensor_Vx.x.bin`** into `.pio/build/d1_mini/` (the version comes from `fversion` in `Configuration.h`). Upload that one so the filename matches the version shown on the Device Info page. Bump `fversion` in `Configuration.h` for each release and the filename follows automatically.
2. From a **laptop** joined to the sensor's access point (`MoiraWind`), open `http://192.168.5.1/firmware`.
3. Choose the `.bin` file and press **Update Firmware**. The unit flashes and reboots, and a message confirms success.

Notes:

* **Do the upload from a laptop, not a phone.** Phone browsers routinely refuse the file-upload POST to the bare AP address — the page loads fine, but pressing *Update Firmware* fails instantly with "can't be reached" and nothing transfers. A laptop on `MoiraWind` uploads reliably. (Phones are fine for viewing the instrument/values pages; it's only the firmware upload that trips them up.)
* The upload is MD5-verified before it is applied, so an interrupted or corrupt transfer simply leaves the current firmware running.
* The ESP8266 has **no automatic rollback** to the previous version (its bootloader copies the new image over the old one). So **bench-test each build over USB before flashing an installed unit over the air**, and keep the USB port reachable as a fallback.
* This build is **local upload only** — the older "update from GitHub online" option has been removed.

## How can I use it?

I use the windsensor in combination with [OpenPlotter](http://www.sailoog.com/openplotter) on a Raspberry Pi 3B. OpenPlotter serves as access point for WiFi devices. The windsensor connects to OpenPlotter via WiFi and transmits the NMEA0183 data telegrams every second. The windsensor sends NMEA0183 telegrams. Check here [link](http://www.nmea.de/nmea0183datensaetze.html) for more information. 

![Connectivity](project/pictures/Windsensor_Raspi_Handy_Laptop_M5Stack.png)

Img: Connection options

Now also available as Android App. It is is a WebApp connecting directly to the windsensor to display all data.

![Android App](project/pictures/AppStart.png)
![Android App](project/pictures/AppInstrument1.png)
![Android App](project/pictures/AppInstrument2.png)

Img: Android App for Wifi 1000 firmware

## What is the current status?

I have completed many tasks but still not everything is perfect so far.

- [x] Technical recherche
- [x] Evaluation of function
    - [x] Hall sensors and rotation sensor
    - [x] Magnets
    - [x] Prototype circuit
    - [x] Test software
    - [x] Web display technologies
    - [x] 3D material test
    - [x] Coating tests
- [x] Mechanical design
    - [x] 3D parts
- [x] Electronic design
    - [x] Circuit design
    - [x] Board design
    - [x] Customer sample circuit
- [ ] Software
    - [x] Basic functionality
    - [x] NMEA0183 WiFi
    - [x] NMEA0183 Serial
    - [x] mDNS Service
    - [x] JSON
    - [ ] MQTT
    - [ ] Wind History Diagram
    - [x] Sensor Data Diagram for diagnostic and mechanical adjustment
    - [x] Web-Updater
    - [x] Web-Configurator
    - [x] Web server as data display
    - [x] Andoid App
    - [x] External Diagnostic Tool
	- [x] Support for other wind sensor types
- [x] Components ordering
    - [x] Electronic board
    - [x] Mechanical parts
    - [x] Fittings
- [x] Prototyp creation
    - [x] Yachta prototype
    - [x] Modifyed Yachta prototype
- [x] Production Zero series
    - [x] DIY Kits
    - [x] Assembled windsensor
- [x] Shipping Zero Series
- [x] Documentation
    - [x] Technical description
	- [x] Description Web frontend
    - [x] Construction manual
    - [x] Part list
    - [x] User manual
    - [x] Data sheet
- [ ] Application tests
    - [x] Temperature 20...80°C
    - [x] Vibration test by strong wind (8bft)
    - [x] WiFi stability test
    - [x] Connection test
    - [x] Rain test
    - [ ] IPX6 Water resistance test
    - [x] UV radiation test
    - [x] Long time test
    - [x] Test with auto pilot
    - [x] User experiences
- [ ] Extensions
    - [x] Multi function display with M5Stack
    - [ ] NMEA2000 Gateway
    - [x] Weather data sensor with BME280
- [ ] Certification
    - [ ] CE Certification


## Questions?

For questions or suggestions please get in contact via email at norbert-walter(at)web.de.
