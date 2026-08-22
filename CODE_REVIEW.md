# Windsensor Yachta — Firmware Reliability & Functionality Review

ESP8266 (Wemos D1 mini) wind sensor firmware. Focus: reliability for continuous (24/7) marine operation, and correctness of the measurement path. Findings are prioritized; each has a concrete fix.

**Status (updated 9 July 2026): all Critical, High, and actioned Medium items are implemented, plus a use-case tuning pass (U1–U6), a schematic/board cross-check, and a display/UI pass (D1–D7).** The AS5600L I2C-address fix (Board cross-check) is what finally got wind direction working; temperature now reads correctly via the Settings offset. Fixes are marked ✅ below with the actual change made (which sometimes differs from the originally-proposed fix — noted inline). Two items were intentionally not changed: #7 (single-client is correct for this install) and #10 (needs bench observation). The original review text is kept for reference.

Legend: ✅ implemented · ➖ not needed (by design) · ◻ open.

Files reviewed / touched: `WiFi_Windsensor.cpp`, `Calculation.h`, `FunctionsLib.h`, `Definitions.h`, `Configuration.h`, `NMEATelegrams.h`, `AS5600.cpp/.h`, `json_html.h`, `windi_html.h`, `windv_html.h`, `settings_html.h`, and the remaining page HTML.

> Not yet verified with the ESP8266 compiler — do a PlatformIO / `bash run` build before flashing. Wind direction, speed, and temperature are confirmed working on the unit; the instrument gauge visuals (D2–D4) were tuned on-device.

---

## Summary of priorities

| # | Issue | Severity | Status | Effect |
|---|-------|----------|--------|--------|
| 1 | Blocking DS18B20 read inside timer + atomic block | Critical | ✅ Done | ~750 ms stall every cycle; watchdog resets, dropped WiFi |
| 2 | Long work inside `ATOMIC()` / interrupts disabled | Critical | ✅ Done | I2C, WiFi, sensor reads run with IRQs off → crashes, timing loss |
| 3 | `interrupts()` called *inside* hardware ISRs | Critical | ✅ Done | Re-enables IRQs mid-ISR → reentrancy, rare hard crashes |
| 4 | `String(...)` comparisons in the hot measurement path | High | ✅ Done | Heap fragmentation → eventual crash on long runs |
| 5 | `getindex()` reads past end of array | High | ✅ Done | Out-of-bounds read; garbage/settings corruption |
| 6 | Duplicated NMEA send blocks (4×) in `loop()` | Medium | ✅ Done | Maintenance hazard; drift/bugs between copies |
| 7 | Single-client server despite `maxconnections` | Medium | ➖ N/A | Single-consumer (Android app, no NMEA net) — no change needed |
| 8 | `delay()`-based loop pacing and LED flash | Medium | ✅ Done | Adds latency/jitter to HTTP + NMEA handling |
| 9 | NMEA float formatting (precision, negative angles) | Medium | ✅ Done | Malformed/odd sentences for some values |
| 10 | Wind-direction deviation limiter near 0°/360° | Medium | ◻ Open | Asymmetric smoothing; needs bench observation |
| — | mDNS + misc smaller items | Low | ◻ Open | Cleanup, minor robustness |

Items 1–3 were the ones most likely behind any lockups, reboots, or WiFi drops in the field, and are now fixed.

---

## Critical

### 1. Blocking DS18B20 conversion runs inside a 500 ms timer *and* an atomic block

**✅ Implemented** — `calculationData()` now reads the previous conversion and re-requests non-blocking at a ~3 s cadence; `DS18B20.begin()` / `setWaitForConversion(false)` / an initial request were added to `setup()`. ⚠️ **Re-check the `-6.0 °C` offset** on the bench — it was tuned for the old fast polling and the sensor now self-heats far less.

`Calculation.h:54-62` (inside `calculationData()`), reached from `winddata()` → Timer5 every 500 ms (`FunctionsLib.h:252`, `WiFi_Windsensor.cpp:450`).

```cpp
DS18B20.requestTemperatures();                 // blocks ~750 ms at 12-bit
temperature = float(DS18B20.getTempCByIndex(0) - 6.0);
```

`requestTemperatures()` in default (blocking) mode waits for the full conversion — about **750 ms for 12-bit**. This happens:
- every 500 ms (the timer fires faster than the call returns),
- with `interrupts()` disabled (the whole function is wrapped in `ATOMIC()`, see #2),
- inside a Ticker callback, which should be short.

That single line can starve the WiFi stack and the software watchdog long enough to force a reset, and it explains the `- 6.0` self-heating fudge in the code: the sensor is being polled far too often and heating itself.

**Fix:** switch to asynchronous conversion — request once, read the result on the *next* cycle, and slow the temperature cadence right down (once every few seconds is plenty for air/enclosure temp).

```cpp
// once, in setup():   DS18B20.setWaitForConversion(false);  DS18B20.requestTemperatures();
// then per cycle, non-blocking:
if (millis() - lastTempRequest >= 3000) {
    temperature = DS18B20.getTempCByIndex(0);   // reads the previous conversion
    DS18B20.requestTemperatures();              // kick off the next, returns immediately
    lastTempRequest = millis();
}
```
Reading only every ~3 s should also let you drop or shrink the `-6.0 °C` compensation — re-calibrate after the change.

---

### 2. I2C, WiFi and environment-sensor reads all run with interrupts disabled

**✅ Implemented** — `calculationData()` now snapshots `time1_avg`/`time2_avg`/`time1` into locals inside a tiny `ATOMIC()`; all I2C, WiFi and math run with interrupts enabled. `winddata()` no longer wraps the call in `noInterrupts()/interrupts()`. (`simulationData()` was left wrapped — demo mode only, no I2C/WiFi/blocking calls, so harmless.)

`Calculation.h:32` wraps the **entire** body of `calculationData()` in `ATOMIC()` (and `winddata()` additionally wraps it in `noInterrupts()/interrupts()`, `FunctionsLib.h:253-261`).

Inside that disabled-interrupt region the code does: `WiFi.RSSI()` (34-39), AS5600/MT6701 I2C transactions (85-86, 106-107, 127-128), BME280 I2C reads (145-153), and the DS18B20 OneWire read from #1. I2C and OneWire are themselves timing-sensitive bus protocols; running them with interrupts off — and holding interrupts off for their whole duration — is what causes intermittent bus errors, garbled angles, and WDT resets.

`ATOMIC()` should protect only the **few lines** where you copy the shared `volatile` values the ISRs write (`time1_avg`, `time2_avg`) into locals. Everything else — math, I2C, WiFi — belongs outside it.

**Fix (shape):**
```cpp
void calculationData(){
    float t1, t2;
    ATOMIC() {                 // tiny critical section: just snapshot shared state
        t1 = time1_avg;
        t2 = time2_avg;
    }
    // ... all sensor reads, WiFi.RSSI(), and math use t1/t2, interrupts ENABLED ...
}
```
Same treatment for `simulationData()` (`Calculation.h:274`).

---

### 3. Hardware ISRs re-enable interrupts before they return

**✅ Implemented** — `noInterrupts()/interrupts()` removed from all three ISRs (`interruptRoutine1/2`, `counter`). The Ticker callbacks were cleaned up too: `buildaverage()` now keeps its Serial debug outside a short `ATOMIC()` that guards only the shared-array access; `sendNMEA`/`sendNMEA2`/`winddata` no longer disable interrupts. The EEPROM read/write helpers keep their guards (they run from loop/web context, which is correct).

`FunctionsLib.h` — `interruptRoutine1()` (114-151), `interruptRoutine2()` (154-164), `counter()` (167-185) each open with `noInterrupts()` and close with `interrupts()`.

On the ESP8266 a hardware ISR already runs with interrupts masked; calling `interrupts()` at the end **re-enables them while still inside the ISR**, which permits reentrancy and is a documented source of rare, hard-to-reproduce crashes. Calling `noInterrupts()` at the top is redundant, and the trailing `interrupts()` is actively harmful.

**Fix:** remove both `noInterrupts()` and `interrupts()` from all three ISR bodies. If you need to guard a shared multi-byte access *from loop/timer context* against these ISRs, wrap it there with `ATOMIC()`, not inside the ISR. Keep the ISRs as short as possible (they already are).

Note the same `noInterrupts()/interrupts()` wrapper appears on the Ticker callbacks `buildaverage()`, `sendNMEA()`, `sendNMEA2()`, `winddata()`. Ticker callbacks run in system context, not a hard ISR, so a short `ATOMIC()` around just the shared-variable access is fine there — but disabling interrupts around the *whole* callback (especially `winddata`, see #1/#2) should go.

---

## High

### 4. `String(...) == "..."` comparisons in the measurement hot path fragment the heap

**✅ Implemented** — used `strcmp(actconf.field, "literal") == 0` (zero heap allocation) rather than the proposed enum. This achieves the same goal with less risk and no state to keep in sync when settings change at runtime. Converted the continuous hot paths: `Calculation.h` (Timer5), `NMEATelegrams.h` (every send), and the `loop()` send blocks. Left as-is: the boot-only comparisons in `setup()` and the request-driven web-page handlers (`json_html.h`, `js_html.h`, `devinfo_html.h`, `windv_html.h`) — candidates only if `/json` polling ever shows heap pressure.

`Calculation.h` compares the sensor type by constructing a temporary Arduino `String` on nearly every branch — e.g. lines 54, 71, 82, 103, 124, 143, 196, 204, 213, 217, 238, 242 — and this runs every 500 ms. `NMEATelegrams.h` does the same per sentence (`String(actconf.speedUnit) == "kn"`, etc.). Each `String(...)` allocates and frees heap. On a device meant to run for days, this steady churn fragments the 40-ish KB heap until an allocation fails and the ESP reboots — the classic "works for a while, then resets" pattern.

**Fix:** resolve the sensor type **once** at boot into an enum, and branch on the enum in the hot path.
```cpp
enum SensorKind { WIFI1000, YACHTA, YACHTA2, JUKOLEIN, VENTUS };
SensorKind sensorKind;   // set once in setup() from actconf.windSensorType
```
For the remaining char-array compares, use `strcmp(actconf.speedUnit, "kn") == 0` instead of `String(actconf.speedUnit) == "kn"` — no allocation. Same idea for the NMEA builders (see #9 for reusing a single buffer).

### 5. `getindex()` can read past the end of its array

**✅ Implemented** — converted to a size-deduced template `getindex(String (&data)[N], String compare)`, so the loop is bounded to the real array length. All 20 call sites in `settings_html.h` work unchanged (the size is deduced automatically), so no per-call length argument was needed.

`FunctionsLib.h:365-376`:
```cpp
int getindex(String data[], String compare){
  for(int i=0; data[i].length() != 0; i++){ ... }
```
The array size is lost when passed as `String data[]`, so the loop relies on hitting a zero-length string as a terminator. The selection arrays in `Definitions.h` (e.g. `speedunits[4]`, `servermode[5]`) have **no** empty terminator, so when the searched value isn't present the loop reads `data[size]` and beyond — out-of-bounds access that can return garbage or crash, and can silently map a bad web input to the wrong setting.

**Fix:** pass the length explicitly and bound the loop:
```cpp
int getindex(String data[], int len, String compare){
  for(int i = 0; i < len; i++) if(data[i] == compare) return i;
  return 0;
}
// call as getindex(speedunits, 4, value);  // sizeof(speedunits)/sizeof(speedunits[0])
```

---

## Medium

### 6. The NMEA send sequence is duplicated four times in `loop()`

**✅ Implemented** — added one `emitTelegrams(WiFiClient* client)` helper (pass `&client` for TCP, `nullptr` for Serial-only) and replaced all four blocks with calls to it. Behaviour is identical: same `serverMode` gating, per-flag handling, LED flash and debug counter.

`WiFi_Windsensor.cpp:511-526, 539-554, 566-579, 587-600` are near-identical copies (client/normal, client/reduced, serial/normal, serial/reduced). Any future change (a new sentence, a fixed unit) has to be made in four places, and they will drift.

**Fix:** extract one helper and call it from all four sites:
```cpp
void sendAllTelegrams(WiFiClient* client) {   // client == nullptr → serial/no-client path
    if (actconf.windSensor == 1) { emit(client, sendMWV(1)); emit(client, sendVWR(1)); ... }
    if (actconf.tempSensor == 1) { ... }
}
```

### 7. Only one TCP client is ever served, though `maxconnections` allows more

**➖ Not needed** — this install has no NMEA network; the only consumer is the Android WebApp, which talks to the HTTP/JSON endpoint, not the NMEA TCP port. Single-client is correct here, so no change was made. Revisit only if you later add a plotter (e.g. OpenPlotter) alongside another live consumer.

`WiFi_Windsensor.cpp:480` `server.available()` returns a single client and the `while (client.connected() ...)` loop (489) blocks on it. If you connect the Android app *and* OpenPlotter at once, the second stops receiving data. If multi-consumer use is expected, keep a small array of `WiFiClient`s, accept new ones each loop, and write the sentences to all connected clients. If single-consumer is intended by design, note it in the README so it isn't reported as a bug.

### 8. `delay()`-based pacing blocks the servers

**✅ Implemented (partial, by choice)** — the trailing `delay(150)` was replaced with a 150 ms wait that keeps calling `httpServer.handleClient()` and `MDNS.update()` in 5 ms slices, so the web UI stays responsive during the idle window (this only runs when no client is connected). The blocking `flashLED()` was **left as-is**: 20 ms per send at ~1 Hz is negligible, and a non-blocking LED tangles with the per-iteration LED-off logic — not worth the risk on working firmware.

`loop()` ends with `delay(150)` (`:607`) and `flashLED()` uses `delay(duration)` twice per transmission (`FunctionsLib.h:429-433`). `delay()` yields to WiFi, so it isn't fatal, but it adds up to fixed latency and jitter on both HTTP and NMEA handling, and the LED flash stalls the send path. Prefer a non-blocking cadence (`millis()` timestamp) for the loop and a non-blocking LED (set a "turn off at time T" and clear it in the loop) so the socket work isn't paused.

### 9. NMEA float formatting: default precision and negative wind angle

**✅ Implemented** — all wind angle/speed fields in MWV, VWR, VPW and PWINF now use `String(value, 1)` (one decimal, per NMEA norm), and the temperature/environment sentences (PWWST, PWWSE) were made consistent. Left untouched: `dirresolution` (one decimal would round `0.0219` to `0.0`), and the integer fields `sensorID` / `windspeed_bft`. The negative/over-360 angle concern was reviewed — `calculationData()`'s offset logic already clamps `winddirection` to 0–360 and `winddirection2` to 0–180, so no clamp was added (the only edge is exactly `360.0`; harmless here).

`NMEATelegrams.h` builds fields with `String(winddirection)` etc., which yields **2 decimals** by default (e.g. `WIMWV,183.00,...`). Most plotters accept it, but the convention is one decimal, and it wastes bytes. Also confirm `winddirection`/`winddirection2` can never go slightly negative or exceed 360 after the offset math (`Calculation.h:167-194`) — a `-0.50` in an angle field is malformed. Use explicit precision and clamp:
```cpp
String(winddirection, 1);   // one decimal
```
Consider building each sentence into a single reused `char buf[]` with `snprintf` to also help #4.

### 10. Wind-direction deviation limiter can stick near 0°/360°

**◻ Open** — deferred on purpose. This one needs you to watch the vane swing through north on the diagnostic page before deciding whether the asymmetric smoothing actually matters. If it does, the fix is the circular-difference test below.

`Calculation.h:178-185` skips the rate limiter when `winddirection` is within `maxwinddirdev` of 0 or 360, to avoid clamping across the wrap. That's reasonable, but combined with `winddirection_old` it can let a real fast swing through north pass unfiltered while filtering elsewhere — asymmetric smoothing. Worth a quick bench check with the diagnostic page under a swinging vane; if it matters, do the deviation test on the circular difference `((new-old+540) mod 360) - 180` so wrap is handled uniformly.

---

## Low / cleanup

**◻ Open** — none of these were changed; they're optional polish, listed for a future pass.

- **mDNS update unconditional:** `WiFi_Windsensor.cpp:477` calls `MDNS.update()` even when `actconf.mDNS == 0` (it's guarded at `:493` inside the loop but not here). Guard it consistently.
- **`delay(4000)` boot workaround:** `:456` is a deliberate fix for the high-wind boot loop — keep it, but the comment could note that it delays AP availability by 4 s at power-up.
- **Config `int` for booleans:** `Configuration.h` uses `int` for on/off flags; fine, but `bool`/`uint8_t` would shrink the EEPROM struct and document intent.
- **Password handling:** stored in plaintext in the config struct with an MD5 challenge on the web side. Out of scope for reliability, but worth flagging if the device is ever on a shared network.
- **`windspeed_hz > 100` clamp** (`Calculation.h:224`) and `time1_avg == 0 → 0.1` (`:66`) are pragmatic guards; add a short comment on the physical assumption (max plausible RPS) so a future reader doesn't "tidy" them away.

---

## Use-case tuning (this install: phone connects directly to the sensor's AP, no NMEA network)

These are beyond the original 1–10 review and were added for how the sensor is actually used — the Android WebApp talks to the sensor over HTTP/JSON, there is no NMEA network, and the unit runs unattended for weeks at the masthead.

### U1. WiFi: access-point-only, no modem sleep, no flash wear — ✅ Done
`WiFi_Windsensor.cpp` `setup()` now uses `WIFI_AP` (the unused STA/client side was dropped), `WiFi.persistent(false)` (stops rewriting WiFi config to flash every boot), and `WiFi.setSleepMode(WIFI_NONE_SLEEP)` (keeps the SoftAP responsive). The blocking client-connect loop at boot is gone, so start-up is faster and there's no background STA scanning to destabilise the AP. Consequences: the client-SSID settings fields are now inert by design (revert to `WIFI_AP_STA` if the sensor should ever also join a boat router), and the status LED now means **off = a device is connected to the AP, solid on = waiting** (`WiFi.softAPgetStationNum()`).

### U2. `/json` endpoint heap load — ✅ Done
`json_html.h` is the path the app actually polls. The three `String(actconf.speedUnit) == …` comparisons are now `strcmp`, and the response string is `reserve()`d once before its ~55 `.replace()` calls so it doesn't reallocate repeatedly on every poll.

### U3. Low-heap auto-reboot safety net — ✅ Done
`loop()` checks `ESP.getFreeHeap()` every 10 s and calls `ESP.restart()` if it falls below ~6 kB — insurance against any residual fragmentation on a device that runs for weeks untouched.

### U4. Runtime sensor fault detection — ✅ Done
The `i2creadyX` flags were set only at boot, so a mid-season sensor dropout (moisture, corroded masthead connector) went undetected and reported plausible-looking garbage. `calculationData()` now re-probes the direction sensor on I2C every cycle and, for the AS5600, also checks the magnet-detect bit → `windDirSensorOK`. The DS18B20 read checks for the `-127 °C` "disconnected" value → `tempSensorStatus` (and holds the last good reading on fault). No status is exposed for wind *speed* — a reed/Hall pulse count can't tell "no wind" from "broken sensor" apart.

### U5. Health telemetry in `/json` — ✅ Done
New `Health` block so the masthead unit can be diagnosed from the app without a serial console: `ResetReason` (why it last rebooted — brownout / watchdog / exception / normal), `Uptime`, `MinFreeHeapSize` (worst-case heap since boot — early warning of a leak), and `WindDirSensorStatus` / `TempSensorStatus` (`OK` / `FAULT` / `OFF`).

### U6. AP name/password defaults — ✅ Done
`Configuration.h` defaults changed to SSID `MoiraWind` and a non-obvious placeholder password (was `12345678`). **Change the placeholder to your own — ideally via the web Settings page so the real password isn't committed to source.** Existing EEPROM config takes precedence (see note below), so on an already-configured unit these apply only via the Settings page or a `valid` bump.

### Not changed — intentional
- **SoftAP IP `192.168.5.1`** (README says `192.168.4.1`): the `.4`→`.5` difference is a **deliberate deconfliction** from ESP32s that default to `192.168.4.1` in SoftAP mode. Left as-is — do not "fix" it. (Separate detail, also left alone: the gateway's last octet is `.255` rather than `.1`.)
- **NMEA TCP server / sentence builders** still run even though this install doesn't use NMEA — harmless, and skipping them was not requested.

---

## Board cross-check (from the schematic / PCB)

Cross-checked the firmware against the board — AS5600**L** (direction, I2C 0x40), DS18B20 (temperature), SS40A Hall (speed), ESP-12E/F, DCDCMINI 3.3 V, reverse-polarity diode, 36 V max input.

- **AS5600L I2C address (0x40 vs 0x36) — ✅ Done. This was the actual reason wind direction never worked.** The board's encoder is an **AS5600L**, whose default I2C address is **0x40** (per the ams datasheet), but the bundled `AS5600` library is hardcoded to **0x36** (the non-L AS5600). The firmware therefore polled 0x36, got no answer, and reported magnitude/direction = 0 no matter where the magnet sat — while speed kept working (separate Hall on a GPIO, not I2C). This is not exposed in Settings, so it needs a firmware change. Fix: added `AMS_5600::setAddress()`, an `i2cAddressAS5600L = 0x40` constant, and boot-time auto-detection that probes 0x36, falls back to 0x40, and points the library at whichever responds (so both AS5600 and AS5600L boards work). **Requires a reflash.** After flashing, the boot serial log should print `Scan I2C at address 0x40: ready` and a non-zero magnitude.
- **`windSensorType` default corrected — ✅ Done.** The direction sensor is an **AS5600** = the **"Yachta"** type. The shipped default was **"Yachta 2.0"**, which drives an **MT6701** (I2C `0x06`) that isn't on this board — so a fresh flash or a `valid`-triggered defaults reset would leave wind direction dead. Default is now `"Yachta"`. The running unit is unaffected (EEPROM wins); **verify this matches your unit's current Settings value** — it could instead be `Jukolein` if the speed Hall sits on GPIO2 rather than GPIO14 (same AS5600, different pin map).
- **Speed sensor is a Hall switch (SS40A), not a reed.** Firmware comments say "reed switch" — functionally identical (a digital pulse), just a doc nit; the internal `INPUT_PULLUP` suits the Hall's open-collector output.
- **Decoupling (optional, hardware):** the 3.3 V rail has 22 µF + 0.1 µF. With modem sleep now disabled the ESP draws steadier current plus WiFi-TX spikes; ~100 µF of extra bulk at the ESP `VCC` would add margin. The house-battery supply is stable, so this is belt-and-braces.
- **DS18B20 `DQ` pull-up:** OneWire prefers 4.7 kΩ; the board uses 10 kΩ. Fine for the short on-board trace — only revisit if temperature ever reads intermittently.

---

## Display / UI customisation

Field-tested refinements to the web instrument/values pages (all firmware-served HTML — need a reflash). Wind direction was confirmed working after the AS5600L fix; these tidy up how it's presented.

### D1. Wind direction as whole degrees — ✅ Done
Direction is shown as a whole number, zero-padded to 3 digits (`007`, `045`, `359`). The values screen (`windv_html.h`) formats it directly; the instrument (`windi_html.h`) rounds to an integer.

### D2. Instrument: full 0–360 compass — ✅ Done
`windi_html.h` sets `degreeScaleHalf: false` on the steelseries `WindDirection2` gauge, so it's a full 0–360 compass instead of the old ±180 half-scale (which read 0–180 to starboard and −1…−179 to port). The library redraws the background scale numbers automatically.

### D3. Port/starboard bow markers — ✅ Done
The gauge section markers follow the nautical convention: **red 300–340° (port bow)**, **green 20–60° (starboard bow)** — the original two-arc positions with a gap dead-ahead, expressed in 0–360 terms for the full-circle scale. The yellow downwind marker was re-expressed as `180 ± downWindRange` so it renders correctly on the full-circle scale.

### D4. Clean readout on the gauge face — ✅ Done
The steelseries built-in LCD prepends `00` to the heading (a library quirk on the full scale: `10`→`0010`, `100`→`00100`). It's disabled (`lcdVisible: false`) and replaced by a custom overlay on the gauge face — direction (3-digit) with a superscript degree symbol, speed below it with the unit — fully under our control. Positions/sizes are simple `top:` / `font-size:` values in `windi_html.h`.

### D5. NMEA one-decimal formatting — ✅ Done (was review #9)
Wind angle/speed (MWV, VWR, VPW, PWINF) and the environment sentences use `String(value, 1)`.

### D6. Temperature offset moved to Settings — ✅ Done
The DS18B20 self-heating correction is now a **Temperature Offset [°C]** field on the Settings page (`caltemp`, default 10.5), instead of a hardcoded constant — tunable without reflashing. Added to the config struct **without** bumping `valid`; a one-time guard in `setup()` seeds it if it reads back as garbage on a unit flashed over the older EEPROM layout, so existing settings survive. The sealed masthead enclosure traps regulator + ESP heat, which is why the raw reading runs ~10 °C high.

### D7. Removed clutter — ✅ Done
- **"CQ" (connection quality)** removed everywhere (instrument, values, main, and the utility pages incl. the device-info `quality2`). It read 0 % because AP-only mode dropped the client-WiFi link it measured, and the ESP8266 can't readily read a connected station's RSSI in AP mode.
- **Device title "Windsensor Yachta"** removed from the top of every page.
- **Copyright/version line "NoWa (C) 2026, V1.21"** removed from the top of every page (still present in `/json` for reference).

---

## What changed, by file

- **`Calculation.h`** — `calculationData()`: tiny `ATOMIC()` snapshot (#2), async DS18B20 read (#1), `strcmp` sensor-type comparisons (#4); runtime I2C re-probe + magnet/temperature fault detection (U4); temperature uses the configurable `caltemp` offset (D6).
- **`FunctionsLib.h`** — ISRs no longer toggle interrupts (#3); `buildaverage`/`sendNMEA`/`sendNMEA2`/`winddata` cleaned up (#3); `getindex()` bounded template (#5).
- **`NMEATelegrams.h`** — `strcmp` comparisons (#4); one-decimal formatting (#9 / D5).
- **`WiFi_Windsensor.cpp`** — DS18B20 async init in `setup()` (#1); `emitTelegrams()` helper replacing 4 send blocks (#6); non-blocking idle pacing (#8); `strcmp` in the loop send path (#4); AP-only WiFi + no modem sleep + `persistent(false)` (U1); station-aware status LED (U1); low-heap auto-reboot (U3); reset-reason capture + min-heap tracking (U5); AS5600/AS5600L address auto-detection at boot (Board cross-check); one-time `caltemp` init (D6).
- **`json_html.h`** — `strcmp` comparisons + `reserve()` on the response string (U2); `Health` block (U5).
- **`Definitions.h`** — health/telemetry globals: `resetReason`, `minFreeHeap`, `windDirSensorOK`, `tempSensorStatus` (U4/U5); `i2cAddressAS5600L = 0x40` constant (Board cross-check).
- **`AS5600.h` / `AS5600.cpp`** — added `setAddress()` so the driver can target the AS5600L's 0x40 address (Board cross-check).
- **`Configuration.h`** — AP SSID/password defaults (U6); `windSensorType` default `Yachta 2.0` → `Yachta` to match the AS5600 board (Board cross-check); `caltemp` temperature-offset field (D6).
- **`windi_html.h`** — instrument: full 0–360 scale (D2), port/starboard + downwind markers (D3), custom on-gauge readout replacing the built-in LCD (D4), title/CQ/copyright removed (D7).
- **`windv_html.h`** — values screen: 3-digit direction (D1); title/CQ/copyright removed (D7).
- **`settings_html.h`** — **Temperature Offset** field (D6); title/CQ/copyright removed (D7).
- **`main_html.h`, `devinfo_html.h`, `firmware_html.h`, `restart_html.h`, `error_html.h`** — title / copyright / CQ removed from page tops (D7).
- **`js_html.h`** — removed the device-info `quality2` (CQ) updater (D7).
- **`firmware_html.h`** — removed the "update from GitHub online" option (form, button, and internet-fetch JS); the Firmware Update page is now a local `.bin` upload to `/update` only.

## Firmware update (OTA)

The build already serves an `ESP8266HTTPUpdateServer` at `/update` plus a Firmware Update page at `/firmware`, so firmware can be flashed **over WiFi**: connect to the AP, open `/firmware`, upload the `.bin`. The GitHub online-update option was removed — it's local upload only. The upload is MD5-verified before it commits, so a failed/interrupted transfer leaves the current firmware running.

**Do the upload from a laptop, not a phone.** Confirmed in the field: phone browsers refuse the file-upload POST to the bare AP IP — the page loads but *Update Firmware* fails instantly ("can't be reached") with nothing transferred and no reboot. A laptop joined to the AP uploads reliably. (GET requests / viewing pages work fine from a phone; only the multipart upload POST is affected.)

**No automatic rollback.** The ESP8266 `eboot` bootloader copies the new image over the old one (the 2× sketch space is upload staging, not a retained A/B slot), so true A/B rollback isn't available with the stock Arduino OTA — a valid-but-crashing image needs USB recovery. Practical policy: **bench-test each build over USB first, then OTA the same file to the installed unit,** and keep the USB port reachable. (rBoot would give real A/B rollback but is incompatible with the Arduino `Update`/`HTTPUpdateServer` flow — not worth it here.)

## Before flashing

1. **Build it** — PlatformIO / `bash run`. The changes were verified structurally (brace balance, logic) via file review, but not compiled here.
2. **Temperature offset** is now a Settings field (`caltemp`, default 10.5 °C — D6) and confirmed reading correctly in the field. Adjust it on the Settings page if it ever drifts against a reference thermometer.
3. Flash as small, separate commits if you can, so any regression is easy to bisect.
4. **Confirm `windSensorType`** matches your unit (Settings page). The default is now `Yachta` (AS5600); the change is only felt on a fresh EEPROM or a `valid` bump.
5. **Applying the new SSID/password:** set them on the web Settings page (keeps your running config), or bump `valid` 12→13 to force a full defaults reset — the latter also resets calibration/offset and everything else, so re-enter those.

## Still open

- **#10** — wind-direction smoothing through north (needs bench observation of a swinging vane).
- **Low / cleanup** — the optional-polish list above.
