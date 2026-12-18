# Altura Button

Android app from **Altura Rally Engineering** for the Altura Rally Computer. It configures the Holyiot nRF52810
BLE beacon ("Altura Button") used as the driver / co-driver button, opens the rally computer's own pages over the
unit's Wi-Fi hotspot, and includes a rally time calculator.

Package `com.alturarally.button` · min Android 8.0 (API 26), Bluetooth LE · Kotlin + Jetpack Compose.
Joining the unit's hotspot from inside the app needs Android 10 or later.

## What it does
A navigation bar along the foot of the screen holds three tabs: **Button**, **Unit** and **Calculator**.

### Button
- Scans for nearby Holyiot beacons only (tick "Show all Bluetooth devices" to see everything) and shows each one's
  battery, frame type, major/minor, advertising interval and TX step, read from its own broadcast.
- Asks for the beacon's current password before connecting (remembered per beacon on the phone) and says so when
  the beacon rejects it. Factory password: `AA14061112`.
- Sets frame type (Beacon / iBeacon / Eddystone), Major, Minor, Name, MAC, UUID, Password, TX power step,
  advertising-interval step and one-metre RSSI. Every row shows whether the beacon accepted or rejected the change.
- Asks for confirmation before TX power step 0 and before a MAC change.
- "Apply and disconnect": sends any edits not yet sent with Modify (MAC and password excepted, after showing the
  list), disconnects, and reports which changes the beacon accepted. The beacon only uses new values after the
  app disconnects.
- "Apply Altura setup": sets ADV interval step 1 and TX power step 6. The Altura Rally Computer pairs on the
  beacon's MAC address and reads presses from the broadcast, so nothing else needs to match.
- Button test: listens to the beacon's broadcast and counts presses by the rule the rally computer firmware uses
  (`06 01` in the 0x5242 service data, one per 300 ms), and highlights any bytes that change.
- Shows a live protocol log.
- Disconnects by itself after 30 seconds in the background: a connected beacon does not broadcast, so the rally
  computer cannot hear the button until the app lets go.
- Asks for Location permission and needs Location switched on: Android hides beacons from scans otherwise.

Altura recommended advertising interval is **step 1 (80 ms)**; the factory setting is step 4 (500 ms).
Interval labels match the Holyiot app (30, 80, 160, 300, 500, 750 ms for steps 0-5); step 6 (~1000 ms) is not offered there.

### Passwords (compatible with the Holyiot app)
The password is typed as hex digits and sent packed two digits per byte; the beacon stores 6 bytes padded with `00`
(so `258872` is stored as `258872000000`, and `AA14061112` as `AA1406111200`). This app only accepts a new password
that is 2 to 12 digits, an even count, hex only, with no `00` pair. Use digits 0-9 only if the beacon will also be
used with the Holyiot app. Holyiot documents no reset for a forgotten password.

### Unit
- Opens the rally computer's own web pages in a WebView, loaded from the unit's Wi-Fi hotspot (previously the
  "Rally Computer" tab).
- Can join that hotspot from inside the app and keep mobile data up alongside it for the map (Android 10 or later);
  scan the join code from the unit's GPX LOG screen with the camera.
- Covers the page while it joins and opens the network, and asks before leaving while a firmware file is chosen,
  so an upload is not abandoned by accident.

### Calculator
- Adds and subtracts times in H:MM or H:MM:SS for road-book arithmetic, with **+24 / −24** for sums across midnight.
- Time now from the clock key; memory with a running register; twenty editable minute presets.
- Keeps a history of the last twenty sums that can be shared, and offers a choice of × / ÷ or * / / signs.
- Works with the phone in flight mode.

## Build the APK (Android Studio)
1. Open this folder in Android Studio (latest stable). Let it sync; it downloads Gradle 8.11.1 and the SDK 36
   platform/build-tools if they are missing.
2. **Build → Build App Bundle(s) / APK(s) → Build APK(s)**.
3. The APK is at `app/build/outputs/apk/debug/app-debug.apk`. Copy it to any Android phone and open it
   (allow "install unknown apps" for the file manager / browser when asked).

Or from a terminal in this folder: `gradlew.bat assembleDebug` (Windows) / `./gradlew assembleDebug`.

### Signed release APK (optional)
Create a keystore once (**Build → Generate Signed Bundle / APK → Create new…**), then add `keystore.properties`
next to this README:
```
storeFile=altura-button.jks
storePassword=...
keyAlias=altura
keyPassword=...
```
and run `gradlew.bat assembleRelease` → `app/build/outputs/apk/release/app-release.apk`.
Keep the keystore safe: updates must be signed with the same key.

## Licence

The source in this folder is under the **MIT License** — see [`LICENSE`](LICENSE).
That is separate from the rally computer firmware in this repository, which is
GPL-3.0 because NeoGPS is linked into it. No part of this app is.

The Altura name and the loon mark are **not** covered by that licence and remain
the property of Altura Rally Engineering. Specifically excluded:

- `app/src/main/res/drawable-nodpi/altura_logo_white.png`
- `app/src/main/res/mipmap-*/ic_launcher*` (the app icon set)
- `app/src/main/res/raw/loon_wail.mp3`

A fork is welcome to the code and must replace those with its own.

## Credits / licences
- Beacon configuration protocol reverse-engineered by Michael Sidenius,
  https://github.com/michaelsidenius/holyiot-beacon-config (MIT, see `LICENSE-holyiot-beacon-config.txt`,
  protocol notes in `PROTOCOL.md`).
- Not affiliated with Shenzhen Holyiot Technology.
