# cpl: CarPlay for the BMW CIC

CPPlugin and libcicplay: wired and wireless Apple CarPlay on the CIC HIGH head unit (QNX 6.3.2, SH4), with its
installer and the stick's settings. It is installed by its own USB stick and leaves Android Auto (`../aa/`) alone.

## Getting the sources

```
git clone --recurse-submodules <this repo>      # or, after a plain clone: git submodule update --init --recursive
```

The build uses mbed TLS from `aa/third_party/mbedtls`, FAAD2, lwIP and Monocypher from `cpl/third_party/` (all git
submodules), the c64avc decoder from `com/c64avc/` and the RTL8821CU firmware from `com/wireless/realtek/`.

## What you need

- **QNX Momentics 6.3.0 SP3**, its SH4 GNU tools (`ntosh-gcc-3.3.5` ...): `QNX_HOST` / `QNX_TARGET` point at it.
- **TI C6000 code generation tools 7.4.24** (the last release for the plain C64x): `TI_CGT` points at it.
- Python 3.9+, and Pillow for `cpl/tools/make_oem_icon.py`.
- An **MFi identity** (`certificate.p7b`, `identity.pk8`) in a directory of your own, outside the repo: `MFI_DIR`.
  Without it the stick is built without `MFI/`.

## Building the stick

From the repository's root:

```bash
python3 cpl/tools/make_oem_icon.py --out /path/to/icons      # once: the CarPlay OEM exit icons
QNX_HOST=... QNX_TARGET=... TI_CGT=... DSP_BUILD=/path/to/dsp-build \
MFI_DIR=/path/to/mfi ICONS_DIR=/path/to/icons \
    python3 cpl/tools/build.py --out /path/to/out
```

The stick is `out/usb/` (copy its contents to the root of a FAT32 stick); `out/cic_cpl-<version>.zip` is the same
without the MFi identity, and `out/cic_cpl-recovery.zip` is a stick that uninstalls CarPlay. `--no-blob` builds
without the DSP decoder blobs (the TI tools are then not needed).

## Supported HmiMain builds

| HmiMain build                             | Date       | DSP image | Status |
| ----------------------------------------- | ---------- | --------- | ------ |
| `CIC_L6_Release B1008-515-0831B` Build 5  | 2008/07/31 | 2021504   | ❌     |
| `CIC_L6_Release B1108-520-0835C` Build 5  | 2008/08/25 | 2021600   | ❌     |
| `CIC_L6_Release B0903-500-0846A` Build 43 | 2008/11/10 | 2021600   | ❌     |
| `CIC_L6_Release B0909-500-0920E` Build 84 | 2009/05/27 | 2026684   | ✅     |
| `CIC_L6_Release B1003-500-0947B` Build 51 | 2009/11/13 | 2026684   | ✅     |
| `CIC_L6_1009 B1009-500-1019C` Build 91    | 2010/05/06 | 2356132   | ✅     |
| `CIC_L6_1009 B1009-500-1023AJ` Build 100  | 2010/06/09 | 2356132   | 🟡     |
| `CIC_L6_1009 B1009-500-1023B` Build 103   | 2010/06/14 | 2362232   | 🟡     |
| `CIC_L6_1009 B1009-500-1023BJ` Build 106  | 2010/07/01 | 2356132   | 🟡     |
| `CIC_L6_1009 B1009-500-1023C` Build 107   | 2010/07/01 | 2362340   | 🟡     |
| `CIC_L6_1103 B1103-500-1048A` Build 43    | 2010/11/26 | 2363004   | ✅     |
| `CIC_L6_1103 B1103-500-1049A` Build 44    | 2010/12/03 | 2363004   | 🟡     |
| `CIC_L6_1107 B1107-501-1121A` Build 11    | 2011/05/20 | 2363004   | ✅     |
| `CIC_L6_1107 B1107-501-1123B` Build 14    | 2011/06/06 | 2363004   | ✅     |
| `CIC_L6_1107 B1107-501-1123C` Build 15    | 2011/07/12 | 2363004   | 🟡     |
| `CIC_L6_1107 B1107-501-1123I` Build 23    | 2011/08/31 | 2363004   | ✅     |
| `CIC_L6_1107 B1107-501-1123L` Build 32    | 2011/10/21 | 2363004   | ✅     |
| `CIC_L6_1107 B1107-501-1123O` Build 38    | 2011/11/25 | 2363004   | ✅     |
| `CIC_L6_1107 B1107-501-1123Q` Build 41    | 2012/01/12 | 2363004   | ✅     |
| `CIC_L6_1107 B1107-501-1123S` Build 46    | 2012/04/05 | 2363004   | ✅     |
| `CIC_L6_1203 B1203-490-1135A` Build 68    | 2011/08/31 | 2363004   | 🟡     |
| `CIC_L6_1203 B1203-490-1143A` Build 72    | 2011/10/21 | 2363004   | 🟡     |
| `CIC_L6_1203 B1203-490-1215A` Build 105   | 2012/04/05 | 2363004   | 🟡     |
| `CIC_L5_1107 B1107-501-1121A` Build 12    | 2011/05/20 | 2363004   | 🟡     |
| `CIC_L5_1203 B1203-490-1207A` Build 77    | 2012/02/09 | 2363004   | 🟡     |

✅ supported, tested in a car · 🟡 supported, not tested in a car · ❌ not supported: update the CIC's software to a
supported build first

If your HmiMain or DSP image is not listed:

1. Plug the install stick (`com/instmenu`) into the running CIC and choose **Extract FS0** (on the main menu when
   the HmiMain build is not supported, else under **Config**). It changes nothing on the CIC and writes
   `CICVER/fs0.img` (raw copy of `/dev/fs0`) and the CIC's version files to `CICVER/` on the stick.
2. On a PC, extract `HmiMain` and `dvd_dm642.bin` from the dump:

   ```bash
   python3 cpl/tools/extract_fs0.py CICVER/fs0.img
   ```

3. Open an issue with `HmiMain`, `dvd_dm642.bin`, `CICVER/L6Version.txt`, `INSTMENU.TXT`, and your `plugin.log`. Do not share `fs0.img` itself:
   it contains private vehicle and owner data.

## Wireless

Wireless CarPlay needs a USB Wi-Fi + Bluetooth dongle with the Realtek **RTL8821CU** chip. Tested: TP-Link Archer
T2UB Nano. Other RTL8821CU Wi-Fi + Bluetooth dongles should work but are untested. Dongles with other Realtek chips
(RTL8811CU, RTL8812BU, RTL8188 and so on) are not supported.

While wireless CarPlay runs, the logs can be fetched without the stick: open `http://192.168.50.1/logs` in the phone's
browser. They contain the CarPlay Wi-Fi password and the phone's identifiers.

`http://192.168.50.1/` shows the car's last known values in the CIC's language: range, mileage, location, fuel, and
whether the trunk or the convertible top is open. It is one small page without scripts, so a phone shortcut can fetch
it while CarPlay runs and keep it. Range, mileage and location come from BMW's own data models; fuel, trunk and top
are only read in HmiMain 9283417A (E9x) and `B1107-501-1123S`. Units are the ones set in the car. A value the car has
not told, or whose meaning is not known yet (trunk, and the top in any position but fully open), is shown as a dash.

In `B1107-501-1123S` the page has one more card, "CarData": the signals HmiMain's own CarData service reads for BMW's
apps (the front doors, the four windows, battery, parking brake, engine status), in English and as the car's own
numbers, because what each number means has yet to be read in a car; `plugin.log` has a line for every change
(`car: door, driver` ...). The tyre pressure row says OK or Warning, as HmiMain itself tells a warning from none. A
row is only there once the car has sent its value.

Two more cards come from the phone, in any HmiMain build, each only with what the phone has told. "Route", while a
navigation app on the phone guides: the destination's name, the arrival (the page's own time plus the time left, so
it is in the car's clock), the time left and the distance left, as the phone writes it or, without that, in the
car's unit. "iPhone": its battery in percent, with "charging" or "charged", and the signal's bars out of 5 with the
carrier's name. They go when the guidance ends and when the phone leaves. None of it is logged: `cicplay.log` only
says once per session that it comes. The fields are read as iOS names them (see `src/cic/phone_status.h`), not yet
from a capture of our own: a value that is not of its kind is left out, never shown as something else.

With an empty file `cardata.on` in `CPLSET/` on the stick (a switch: the installer copies it and removes it again when
the stick no longer has it), `http://192.168.50.1/cardata` lists everything HmiMain's CarData service tells of the
car: every one of its properties that the car's variant has (up to 94: doors, windows, sunroof, lights, fuel, tyres,
battery, temperatures, engine, gear, consumption, the navigation's destination, radio and media, the last call, VIN
...), each with its name (`sensors.doors`) and its value as the JSON text BMW's own apps would get
(`{"doors":{"driver":0,"passenger":0}}`). Only in HmiMain `B1107-501-1123S`, and off by default, because it does more
inside HmiMain than the rest: it makes HmiMain's CarData objects the way HmiMain's own BMW Apps server makes them,
asks the car for each value in turn (two every 2 s, so each about every minute and a half), and gives the objects back
when the session ends. It checks the code it calls by fingerprint and stays off, with a line in `plugin.log`
(`CarData: off, ...`), if HmiMain is not as it was read. The values are not logged. The page has no login: whoever is
on the CarPlay Wi-Fi can read it.

The car does not tell the size of its tank. Put it in litres, e.g. `55`, in `CPLSET/tank.txt` on the stick, and the
fuel bar goes by that number. Without the file, or with `0`, full is the most that has been in the tank, and the bar
appears after the first refuelling (at least 10 litres more than the last time the page was opened).

## The car's range for the phone (`CPLSET/vehiclestatus.on`)

With a file `vehiclestatus.on` in `CPLSET/` on the stick (a switch: the installer copies it, and removes it again when
the stick no longer has it), the phone is told the car's range in km and, in HmiMain `B1107-501-1123S`, whether the
fuel is in its reserve, as iAP2's vehicle status: the plugin declares it when it identifies itself over the CarPlay
link (wired, and wireless once the session runs), the phone asks for it, and from then on it gets what changes, at
most once a second. What the phone does with it is Apple's: a range warning is what lets Maps offer a fuel stop. It
has not been seen in a car with this plugin yet.

- An empty file tells the range and the warning. With `gasoline`, `diesel`, `electric` or `cng` as its first word the
  phone is also told the engine's kind, which the car does not tell the plugin.
- The range comes in every HmiMain build (it is the status page's). The reserve is read in `B1107-501-1123S` only, the
  same value BMW's own apps get as `sensors.fuel.reserve`, and only 0 and 1 are passed on; `plugin.log` has
  `car: fuel reserve` with the car's own number. The warning is declared once the reserve is known, so a first
  session right after the CIC started may be without it. The outside temperature is not told: its signal is not read
  yet.
- It is off by default because it adds to what the plugin declares to the phone. Should a phone reject that
  (`identification rejected with the vehicle's status declared` in `cicplay.log`), the plugin identifies again without
  it in the same moment and leaves it out until the CIC restarts.
- `cicplay.log`: `vehicle status: declared to the phone`, `iap2 rx=0xa100 start-vehicle-status-updates` when the phone
  asks, `vehicle status: sent to the phone` with the first values.
- Apple's rule for cars that tell a range warning is that the car does not offer its own fuel stop search while
  CarPlay guides. BMW's own low-fuel message is not changed by this.

## Button remapping (`CPLSET/buttons.txt`)

See [`CPLSET/buttons.txt`](stick/CPLSET/buttons.txt) on the USB stick. Defaults:

- **iDrive controller** (active while CarPlay is on screen and not under camera/PDC): `menu` (default `home`), `option` (`cic_home`), `media` / `cd` (`now_playing`), `radio` (`stock`), `tel` (`phone`), `nav` (`maps`), `back` (`back`), `knob` (turned: `knob`), `knob_press` (`select`), `tilt_up` / `tilt_down` / `tilt_left` / `tilt_right` (`pan`).
- **Steering wheel / center stack**: `mfl_voice` / `ptt` (`siri`), `mfl_tel` (`call`), `mfl_skip` (`skip`), `panel_skip` (`skip`), and on F-series wheels `mfl_wheel` / `wheel` (scroll wheel turned: `skip`, one track a flick), `mfl_wheel_press` / `wheel_press` (short push: `play_pause`), `mfl_wheel_hold` / `wheel_hold` (held 0.7 s or longer, sent on the release: `stock`, nothing).
- **Two-way inputs** (`mfl_skip`, `panel_skip`, `mfl_wheel`, `knob`) take `skip`, `knob` (CarPlay's knob, to scroll through lists and icons) or `stock`. `mfl_wheel_inverted=1` (default `0`) turns the scroll wheel the other way round (`skip`: up = next, down = previous; `knob`: the knob turns the other way); `mfl_wheel_up` / `mfl_wheel_down` set on their own are not swapped. Each direction can also have a single action of its own: `mfl_skip_next`, `mfl_skip_prev`, `panel_skip_next`, `panel_skip_prev`, `mfl_wheel_up`, `mfl_wheel_down`, `knob_left`, `knob_right`.
- **Single actions**: `stock` (pass through to CIC; nothing at all for `back`, `knob`, `knob_press`, `tilt_*`, `mfl_wheel_hold` and for one direction of an input CarPlay uses), `home`, `back`, `select` (the knob's push), `knob_left` / `knob_right` (one step), `pan` (`tilt_*` only), `cic_home` (leave CarPlay to CIC Main Menu), `maps`, `now_playing`, `phone`, `music`, `siri`, `play_pause`, `play`, `pause`, `next`, `prev`, `call` (answer/end active call even when hidden, else CarPlay Phone), `call_only` (answer/end calls, else stock CIC), `call_accept`, `call_end`, `mute`.

The skip keys and the scroll wheel are CarPlay's alone while it can act on their actions (the car does not react to them then), and the car's otherwise: `skip` and the other media actions need CarPlay audio to be the source, `knob` and most others need CarPlay on screen.

The scroll wheel as the iDrive knob: `mfl_wheel=knob`, `mfl_wheel_press=select`, `mfl_wheel_hold=back`.

If `CHmiApplicationManager` cannot be resolved at runtime, `menu` and any `cic_home` binding stay stock CIC so you cannot be stranded without a CIC Main Menu button.


### Call commands as iAP2 messages (`CPLSET/callcontrol.on`)

By default the call buttons go to the phone as keys of a telephony keypad (answer, hang up, mute), which is all such
keys can say. With an empty file `callcontrol.on` in `CPLSET/` (a switch) the plugin declares iAP2's call commands when
it identifies itself over the CarPlay link, and where the phone takes that:

- `call`, `call_only`, `call_accept`, `call_end` and `mute` go as AcceptCall, EndCall and MuteStatusUpdate instead of
  keys. Nothing else about them changes. The mute is told as a state, so the plugin follows the phone's own mute
  status and sends the other one.
- Two things there is no key for can be put on a button in `buttons.txt`: `hold` (the active call on hold, or the held
  one back) and the DTMF tones `dtmf_0` ... `dtmf_9`, `dtmf_star`, `dtmf_hash`. They act during a call only; at other
  times the button is the CIC's.

Without the switch, or if the phone does not take the commands, the three keys work as before and `hold` and the
tones do nothing (`cicplay.log` says so once). It is off by default because it adds to what is declared to the phone:
should the phone reject that, the plugin identifies again in the same moment, first without the DTMF, then without the
call commands, and leaves out what was rejected until the CIC restarts. `cicplay.log` has
`iap2 tx=0x1d01 identification-information ... +call commands +DTMF` and, at the first use of each,
`call accept: sent as an iAP2 message (0x415b), not as a key`.

Accept, end, hold and mute are as iOS reads them (luka-dev/mib2q-carplay-rgi's notes, which also report them working
in a car where the keys did not). The DTMF message's tone numbers are Apple's specification as remembered, found in
no source at hand. None of it has been tried in a car with this plugin.

## Dark mode

**Apple CarPlay > Settings > Dark mode** sets when CarPlay is dark. The row shows the choice ("Dark mode: Never") and
opens a page of four BMW radio buttons, the chosen one marked. A choice applies at once; only in a session that began
with "Never" it applies from the next Connect. It is kept in `/mnt/hbdebug/cpl/dark.txt`, which the installer never
touches; if it cannot be written, the mark stays on the choice before.

- **Never** (default): CarPlay looks as it did without this setting.
- **With lights on**: while the dipped beam is on, also in daylight when it rains.
- **At night**: by the car's own day / night signal, which the CIC's map follows when its colours are automatic. A car that does not send it gets "With lights on".
- **Always**.

"With lights on" and "At night" need the car's signals. The line under the choices shows what the car says now.
They are read in HmiMain `B1107-501-1123B`, `B1107-501-1123S` and `9283417A`; in other builds only "Always" works.

## Settings on the CIC (Settings button)

The CarPlay page has four buttons, Connect, Disconnect, Phones and **Settings**, then a blank line and the status line
("Waiting" while there is nothing else to say). Settings opens a page with three rows, each with BMW's own checkbox, and
the **Dark mode** row (see [Dark mode](#dark-mode)): pushing a checkbox row switches it on or off, and the page stays
open. Back goes to the CarPlay page:

| Row | File in `/mnt/hbdebug/cpl` | Takes effect |
| --- | --- | --- |
| Logging | `logs.on` (on) | `plugin.log` at once, the session's logs (`cicplay.log` and the rest) from the next Connect |
| Auto-open | `autostart.off` (off) | at once |
| CIC messages | `popups.on` (on) | the next time CarPlay is shown (see [below](#cic-messages-over-carplay)) |

The tick is how the setting really is: if its file cannot be written or removed, the setting and its tick stay as they
were and the line under the rows says "Not saved". If auto-open cannot run, its row says why: "Auto-open (crash)",
"(noHMI)", "(noUSB)" or "(pause)"; after a crash and while paused its tick is off. Auto-open is the
same switch as **Auto-open** in the install menu's **Config**. Everything else is set from the stick (the install menu or
`CPLSET/`). A stick installed later also sets these three: `autostart.off` as the stick has it, `logs.on` and
`popups.on` only when the stick has them.

The page is a plain RHMI state. Its rows are `checkbox` components: `model` is a `raBoolModel` (the tick, sent with
`PluginApp::updateModel(unsigned, bool)`), `textModel` the text. HmiMain does not move the tick when a row is pushed, it
only shows the model. The blank line and the "Not saved" line are labels with property 2 (selectable) off, as in BMW's own
pages, so the knob passes over them. The page's title is its hmiState's `textModel`, so it can be translated, with the English title in
`text`. The texts and ticks come from libcicplay.so, which the Settings button loads as Connect does; should HmiMain lack
that `updateModel`, a row that is on has a `*` before its name.

## CIC messages over CarPlay

Shows the CIC's own popups (Check Control messages, "Ignition switched on!", an incoming call) over CarPlay, which then
fills the whole screen. Off by default.

To turn it on, tick **CIC messages** in CarPlay's [Settings](#settings-on-the-cic-settings-button), or put an empty file
`popups.on` in `CPLSET/` on the stick before installing.

## Turn arrows in the instrument cluster

With the switch `CPLSET/arrows.on` (an empty file) the instrument cluster shows the next turn of the phone's route: an
arrow, the distance and its unit, in the place where BMW's own navigation shows its arrow. The phone sends the route as
iAP2 route guidance; nothing is read from the picture. Tested with Apple Maps only, in one car (F11, CIC with
Professional navigation, HmiMain `B1107-501-1123B`, the standard instrument cluster, left-hand traffic).

![The arrows: one picture for each maneuver kind of the phone](docs/cluster-arrows.png)

The colour is the cluster's own (the same colour number as BMW's arrows); the orange of the picture is an example.

- The phone names each maneuver by a kind (0 to 53: left, keep right, off ramp, roundabout exit 3, ...). The kind
  decides the picture and its side. The angle the phone sends with it is used at roundabouts only, because it can point
  to the other side of the kind.
- BMW's navigation goes first: while its own guidance is on, nothing is drawn.
- The arrows are sent through HmiMain to the cluster's drawing terminal (MOST FBlock `0x82`), into the areas BMW's
  navigation made there.
- The road after the turn, as the phone names it, goes into the area where BMW's navigation shows the coming street,
  if the cluster has one and the car is coded to show it (`fCOMINGSTREET_KOMBI_HUD`). That area is in the first of the
  two frames only, so then the first frame is used all along. A name longer than 24 characters is cut at a space. Not
  tested in a car yet.

The feature checks the car before it does anything, and stays off if a check fails. No version name is asked for:

1. The code of HmiMain that it calls or wraps (12 functions) must be the same bytes as in `B1107-501-1123B` or
   `B1107-501-1123S`, where it was read. Each address is first compared with the limits of HmiMain's code, so nothing outside of it is read.
2. BMW's navigation program must be the build this was read from, and must have made the cluster's areas: their numbers
   are read from it at each Connect. Without them nothing is drawn.
3. The channel to the cluster must be connected.

`plugin.log` says what was found (`cluster arrows ready`, `cluster arrows: areas from this cluster`, `cluster arrows:
off, ...`). In practice the checks hold in `B1107-501-1123B` and in a build with the same code at the same places;
reports and logs from other builds and other instrument clusters are welcome. With `CPLSET/arrowtest.on` a left arrow
with "2" and then a right arrow with "1" show for 12 seconds each after a Connect, without a route: a test of the
channel that needs no drive. After them, for 20 seconds, the picture is a chart of the cluster's colours: a square
for each colour number from 0 to 19, five in a row from the upper left (0 to 4, then 5 to 9, 10 to 14, 15 to 19), in
a thin frame. A number the cluster has no colour for leaves its place empty. A photo of it, one by day and one by
night, tells what each number looks like in that cluster; the frame is the square the plugin's pictures are put in.

### The two layouts

BMW's navigation has two layouts in a cluster like the 6WA: far from a turn a small one, the arrow and the distance
above the odometer, and near the turn the full one, with the next road's name, the lanes and the distance bar. It
goes to the full one 450 before the maneuver (its `showVorhinweis`), unless the car is coded to stay in the full
one. The plugin does the same with the phone's own distance: the small layout while the maneuver is more than 450 m
away, the full one from there, and back to the small one after the turn once the next is more than 500 m away. The
road's name and the lanes are in the full layout only, as BMW's. A phone that does not tell the distance in metres
gets the full layout all along. How the car is coded (BMW's `GUIDING_TIMING_KM`: permanent, dynamic, not active or
a distance) is in `plugin.log` as `cluster arrows: BMW's guiding timing coded=...`; with the permanent coding the
plugin stays in the full layout, as BMW does. The other lines there: `cluster arrows: near the maneuver, the full frame; metres ...`,
`cluster arrows: far from the maneuver, the small frame; metres ...`, `cluster arrows: now in frame area ...`.

What is in the small layout is BMW's too, as far as the phone's data goes. BMW's navigation shows the next maneuver
there as a small picture to the right of the distance, and under it a large hollow arrow that points to where that
maneuver is. The plugin draws the small picture, the phone's maneuver, where BMW's own small arrow is: that place is
read from BMW's code and the map's symbol data (around 91, 16 of the cluster's 126, 28 high), and photos of a 6WA
cluster had shown the same. It does not draw the large arrow: the phone tells how far the maneuver is and what it
is, not where, and an arrow that always pointed ahead would show something nobody knows. Near the maneuver the
picture is large: in the box BMW's own junction view has in the full layout, 1 to 122 across and 8 to 120 down of
the cluster's 126. That box is read, not measured: BMW's code moves, shrinks and halves each point of its view
(`CPHUDIZRenderer`), and the map's style data (`izview_kombi`) says where the way and its arrow may be. Photos of
BMW's guidance show a crossroads of that size, 6 lower; the code's numbers are used. With `arrowtest.on` the test
shows both: a small left arrow beside a `2` in the small layout, then a large right arrow and a `1` in the full one
(with `junction.on` at a crossroads).
A cluster with one layout only is as it was: the large arrow all along.

#### A car with a head-up display

The cluster tells BMW's navigation which of its displays is in use, its own or the head-up display, and BMW's code
draws the same guidance in other places and sizes for the other. The plugin reads that at each Connect and every
2 s during a session, and when it changes it puts its pictures where BMW's would be and draws the one on show again:

| BMW draws for | the large picture's box (of 126) | the small picture | the lanes' box (of 226 x 160) |
| --- | --- | --- | --- |
| the cluster's own display | 1 to 122 by 8 to 120 | around 91, 16 | `15 130 196 30` |
| a head-up display | 2 to 113 by 3 to 107 | around 85, 16 | `21 126 162 25` |
| a head-up display, car coded as product line L7 | 33 to 97 by 9 to 75 | around 98, 12 | `45 76 94 16` |

All of it is read from BMW's code (the junction view's numbers for each display, the turn symbols' shift, the lane
renderer's matrix). The lanes' box for the cluster's own display is the one measured in a photo; for the head-up
display it is carried over by BMW's numbers from the same car's own display. On an L7 car's head-up display BMW's
lanes are 14 high, less than the plugin's lane arrows need, so the box there is 16 with the same lower edge. BMW's
numbers also put the lanes 6 lower in an L7 car's own display than in another car's; the plugin does not move them,
because it is not known yet whether the car the box was measured in is L7 (the log's `L7=` tells). A box from
`CPLSET/lanes.txt` is used as it is on every display. Texts and the bar do not depend on the display, nor does the
change between the two layouts (BMW holds the layout only while its junction view, below, is on the head-up display).
Until the cluster has told which display is in use, BMW's symbols are already placed as for a head-up display and
its junction view as for the cluster's own; the plugin does the same. `plugin.log`:
`cluster arrows: at this Connect: display in use=2 (2: the cluster's own, else a head-up display) L7=0; symbols as
for the cluster's own display, junction and lanes as for the cluster's own display`, then
`cluster arrows: the full frame's picture around 61,64 half its size 56; the small one around 91,16 half 14; the
lanes' box 15 130 196 30`, and the same two lines after `BMW draws for another display now:` when it changes.
Not seen in a car: whether the head-up display shows these areas as the cluster's display does.

BMW's junction view (coding `JUNCTION_VIEW_HUD`) is not used. It is a picture that BMW's own map draws for the
maneuver and sends to a third layout, and BMW's navigation shows that layout only while the display in use is the
head-up display (value 3), never in the cluster's own display, coded or not. The phone sends no such picture.
`plugin.log`: `cluster arrows: BMW's junction views coded=1 frame 3=... views=.../... bar=...`.

### The distance bar (`CPLSET/bar.on`)

BMW's navigation shows a bar beside the turn's picture in the full layout: the cluster draws it, the navigation only
says how full it is. With the switch `bar.on` (an empty file) the plugin does the same with the phone's distance, and
counts it as BMW's navigation does (read from its code): when a maneuver's bar begins, the distance to it is the
bar's range (at least 80 m); from then on the bar is filled to (distance - 5) / range, so it is full as it begins,
falls evenly and is empty 5 m before the maneuver. A distance is taken only as it falls.

Two things are the plugin's own, because the phone does not tell them. BMW's bar begins with its spoken main
announcement (a table in its code: 400, 320 or 230 m, in its first row 800 or 1000 m); the plugin's begins as the full layout
comes on show, 450 m before the maneuver or nearer, or with the next maneuver's picture, and there is no bar further
away than that (BMW's has none before its announcement either). And BMW knows the next
maneuver by its number; the plugin takes a distance that is 50 m or more further than the last as the next one.

In a photo of BMW's guidance 100 ft before a turn the top tenth of the bar is still white, which fits. `plugin.log`:
`cluster bar: area 22` (or why not), `cluster bar: begins, its range in metres ...`, `cluster bar: value of 255 ...`.
Not seen in a car yet.

### Arrival time and distance in the on-board computer (`CPLSET/arrival.on`)

BMW's navigation gives the cluster's on-board computer the arrival time and the distance to the destination. With the
switch `arrival.on` (an empty file, and `arrows.on` for the way to the cluster) the plugin gives it the phone's: the
arrival is the cluster's own clock plus the time the phone says is left, the distance the phone's in whole kilometres
(the cluster shows it in the car's unit). They are sent as BMW's navigation sends them, through HmiMain's own
connection to the cluster, and only when they change. When the phone's route ends the distance is taken back the way
BMW's code does it; BMW's own navigation goes first, as with the arrows. Read in `B1107-501-1123S` only, and off in
any other build. `plugin.log`: `on-board computer: arrival time and distance ready 1`, `... distance to the destination
sent`, `... arrival time sent`, `... route over, distance taken back`; the route's numbers themselves are not logged.
The cluster's clock as the plugin reads it is logged once (`... the cluster's clock as read, hour` / `minute`): it should
be the time the cluster shows. Without a clock after 10 s of a route there is no arrival time, and the log says so.
**Not seen in a car yet.** Not known: what the cluster does with the last arrival time once the distance is taken
back (BMW's code sends nothing for that).

### The playing track in the cluster (`CPLSET/tracklist.on`)

With BMW's own sources the cluster shows a short list when a steering-wheel key skips a track. With the switch
`tracklist.on` (an empty file) the plugin shows the phone's playing title the same way: for 8 s after one of its media
keys (next, previous, play, pause; steering wheel or panel) went to the phone, the title stands between BMW's two
arrows, with `|| ` before it while paused, and follows the phone while it shows. Without a title the artist stands
there. The list is sent as HmiMain sends its own (three messages of its function block for the cluster's lists);
HmiMain's own lists are not touched, and the cluster shows whichever came last. `plugin.log`: `cluster lists: ready`,
`... the playing track shown`, `... list taken away`, or why nothing went (`no connection to the cluster`, `the cluster
has not asked HmiMain for lists`). Titles are not logged. Read in `B1107-501-1123S` only, off in any other build.
**Not seen in a car yet.** The list is BMW's own skip screen for an audio app, number for number: HmiMain's cluster
screens are widgets of its GUI model (`/usr/Hmi/data/ro/ResDB.model`), which was unpacked and read, and its "PlugIn"
and "Audio app" screens are list 3, layout 4, colour 3, with an arrow button, a line of text and an arrow button
(`kombi_list.h` has the model's values and where each stands).

### The songs of the playing album or playlist in the cluster (`CPLSET/songlist.on`)

With a CD or an iPhone at the car's own USB the scroll wheel opens the track list in the cluster and a push plays the
entry in focus. With the switch `songlist.on` (an empty file) the plugin does the same with the phone's play queue,
the album or playlist that is playing:

- a turn of the scroll wheel does not skip: it opens the list on the playing entry (which is marked) and moves the
  focus, down to the next entry; each further turn moves on;
- a push plays the entry in focus; without an open list the push is what it was (play / pause by default);
- the list closes 8 s after its last use.

The phone sends twelve entries round the playing one. When the focus reaches the edge, the plugin asks for the next
part of the queue, once; until it has come the focus waits at the edge, and a push plays nothing: only an entry that
is on the cluster is played, and not in the first half second after its entries came there. When the list closes,
the phone keeps its window round the playing entry again.

This needs the phone to give a list of what plays. Apple's own daemon has it for queues of its Music app; an app
that gives none (the phone then says so) leaves the wheel as it was: a turn skips, and with `tracklist.on` the title
shows between the arrows; `plugin.log` says once why (`no song list from the phone, the wheel is as it was`). The
wheel is the list's only while CarPlay's sound is the source and no call or Siri is on, and while the list is on the
cluster: a turn that cannot show the list (a call's screen is up, or the list does not go) skips as before, and if
the list cannot be sent at all it is off until the next Connect, which the log says too.

How it is done: with the now playing updates the plugin asks for the play queue's list (iAP2 StartNowPlayingUpdates,
playback attributes 2, 3, 14 and 17, and a third group with the title and the artist of an entry); the phone sends
the list as a file over the transfer session the cover art uses (file type 6); an entry is played and the window
moved with SetNowPlayingInformation (0x5003), which is declared in the identification only with this switch and given
up, like the other additions, if the phone rejects it. The cluster's side is BMW's own list of an external source's
tracks as HmiMain's GUI model has it (list 3, layout 1, colour 3, rows of content type 1), with the rows numbered by
their place in the whole queue and the playing one marked, as HmiMain does for a list it sends a part of. The phone's
side, the numbers and the list's format, was read in Apple's
accessory daemon as macOS 27.3 has it (the same project the iPhone's comes from).
`cicplay.log`: `song list: the phone has a list of what plays`, `song list: 12 entries from place 3`, `song list: play
the entry at place 7 sent`; `plugin.log`: `cluster lists: the songs of what plays shown`. Titles are not logged.
**Not seen in a car yet, and no iPhone has been asked by this build**: whether an iPhone's iOS answers as that
daemon does and which apps give a list are open.

### Calls and the phone's call list in the cluster (`CPLSET/calllist.on`)

With the switch `calllist.on` (an empty file) the cluster shows the phone's calls, the way it shows those of a
telephone paired with the car:

- a call that rings or is being set up: who it is with (the name the phone shows, else the number) and "Incoming
  call" or "Calling..." (in the car's language where the cluster has the letters: English, German, French, Italian,
  Spanish, Dutch, Portuguese; else English). While the call is talked on nothing is shown; when it has ended, that
  is said for 3 s. Accepting and ending stay with the telephone key, as before.
  These are lines of text in the layout of BMW's own "name / Call ended" screen (list 9, layout 1, colour 2 in
  HmiMain's GUI model); BMW's ringing and dialling screens have Accept / Reject / End call buttons and other layouts,
  which are not copied, since the telephone key does that here.
- the phone's list of recent calls: the telephone key, pressed without a call while it is CarPlay's (`mfl_tel=call`
  and CarPlay on the screen), opens the list in the cluster, besides opening CarPlay's Phone as before. While the list
  is open the scroll wheel is the list's (down: the next entry) and the cluster follows it; a push of the wheel or the
  telephone key again has the phone call the entry in focus. The list closes 8 s after its last use. The wheel and
  the key are the list's only while the list is on the cluster: if it could not be sent, or HmiMain keeps sending a
  list of its own over it, it is closed and the log says so. Only telephone entries are listed (no FaceTime), and
  an entry is called only from the list as the cluster shows it: if the phone has changed its list in that moment,
  nothing is called and the new list shows.

For the list the plugin asks the phone for its recent calls over iAP2 (StartListUpdates, twelve entries at most, one
entry a number; the favourites are asked for with them, as in the request an iPhone is known to answer, and not
used) and calls with InitiateCall; both are declared in the identification only with this switch. Should
the phone reject the identification with them, it is sent again without, as with the other additions, and the log
says so; the calls are then still shown, the list is not. Names and numbers are kept in memory for the cluster only
and are never logged: `cicplay.log` has `call list: available=1 rows=N` and `call list: call to row N sent`,
`plugin.log` has `cluster lists: a call shown`, `... the phone's call list shown`, and, when the telephone key finds
nothing to open, `... the telephone key: no call list from the phone to open; rows -1` (or `0`).
**Not seen in a car yet**, and no iPhone has been asked for its list by this build. The message numbers are as
`luka-dev/mib2q-carplay-rgi`'s `IAP2_COMMUNICATIONS.md` has them from iOS; that document also says iOS gives the
list only to a car it is paired with for CarPlay, and that some iOS versions gave empty lists.

### The junction's other roads (`CPLSET/junction.on`)

BMW's navigation draws the junction ahead as its map has it. The phone does not tell that much, but it tells the
directions of the junction's other roads, and with the switch `junction.on` (an empty file) the turn's picture has
them: a band for each, from where the turn is, with the way drawn over them. In a cluster where BMW draws its own
way in colour 4 they have the colour BMW's picture of a junction draws its roads in (3): the grey of the lanes' ground. Only with a turn's picture and only where it is large (the full
layout, or a cluster with one layout). `plugin.log`: `cluster arrows: the junction's other roads, told by the phone`.
The directions are taken as the way out is, clockwise from straight on; not seen in a car yet.

In the full layout of a cluster with both, the picture stands where BMW's own do, right above the row of the lanes,
and is about as large as BMW's picture of a crossroads (measured in photos of a 6WA cluster); miles are written `mls`,
as BMW's navigation writes them.

### Lanes (`CPLSET/lanes.on`)

With the switch `lanes.on` (an empty file) beside `arrows.on`, the cluster also shows the lanes before a maneuver, as
the phone tells them: an arrow for each lane, thick for a lane the phone prefers, thinner for one that will do, thin
for the others, with a lane's other directions as thin arms. At most six lanes are drawn; with more, the six around
the preferred ones.

- **The phone** is asked for its lane guidance when the plugin identifies itself over the CarPlay link (two more
  numbers in the route guidance component, one more message). Should a phone reject that, the plugin identifies again
  without it in the same moment and leaves it out until the CIC restarts. `cicplay.log`:
  `identification-information ... +lane guidance`, then `route guidance: the phone sends lanes`.
- **The cluster**: BMW's navigation shows its own lane recommendation in two areas of the display ("1.LaneGuidance",
  "2.LaneGuidance"), filled through the same drawing commands as its arrows. The plugin does it as BMW's code does:
  both areas are on show while there are lanes, the lanes are drawn into the one that does not hold them, then the
  other is emptied; the road's surface under the lanes in BMW's colour for it (3) and the lanes in 7. They belong
  to the frame with the next road's name, so lanes need a cluster whose guidance is in that frame. `plugin.log`:
  `cluster lanes: areas 9/10` (or why not), and `cluster lanes: lanes 3 drawn 3 ...` for each picture.
- **Where**: BMW's code tells its lane drawer a display of 226 x 160, whatever the cluster's own, and puts its lanes
  low in it. Its own lane pictures come from its map, so their exact place is measured in a photo of a 6WA cluster:
  a strip in the middle, about 196 wide, from 130 down to the lower edge (`15 130 196 30`). `CPLSET/lanes.txt` with
  `x y width height` puts them elsewhere without a new build.
- **Not seen in a car yet.** A first try, with one area shown and the other hidden and in the arrows' colour, showed
  nothing in a 6WA cluster. With `arrowtest.on` the test after each Connect now draws, beside three lanes, what tells
  at one look where the lane area is and which colours it has: its edges (the upper and the left one in the arrows'
  colour, the lower and the right one in the lanes') and six blocks down its right side in the colours 2 to 7.

What the phone sends is read as iOS names it (`src/cic/lane_guidance.h`), not yet from a capture of our own: that the
lanes count from the left and a direction is in degrees clockwise from straight on is taken from there. Not tried in a
car.

## Languages

The CarPlay page follows the language set on the CIC: the button labels, the settings page with its title and the
status line are shown in English, German, French, Italian, Spanish, Dutch, Portuguese, Polish, Russian,
Simplified Chinese (mmi.language 11; any other language, including Traditional Chinese: English).
CPPlugin.so looks once a second, and when the page opens, at which language HmiMain shows its own menus in, so a
language that is known late or changed shows up while the page is open. It finds this through HmiMain's exported symbols
(`TextDatabaseSubsystem::m_pInstance` and the vtables of the objects behind it), not by address, and checks the objects'
classes before reading; the layout behind them was checked on B1107-501-1123S only. If it is not found,
CPPlugin.so uses the RHMI data model `mmi.language`, read like `vehicle.location` and asked for when the page opens, on
Connect and on Settings and its rows until the CIC has sent it once. Texts go to the CIC as UTF-16, so accents,
Polish letters and Chinese characters come out right (should HmiMain lack the functions for that, as Latin-1, with the Polish letters written without their accents).

The English texts are in `src/cic/cpl_messages.h`, their translations in `src/cic/cpl_i18n.h`. CPPlugin.so (NOR flash)
holds only the button labels and the idle status "Waiting"; every other text is translated by libcicplay.so, so a status
shown before libcicplay.so is loaded (for example "Corrupt Install") stays English. `plugin.log` is always English and
records both language numbers and every request, answer and page update.

## Phones

**Apple CarPlay > Phones** lists the phones paired for wireless CarPlay, in the order they are called: the main phone (if one is chosen), then the one used last, then the rest. Press a phone to connect it now, make it the main phone or remove it; "Add a phone" calls nobody until a new one has paired. A phone that is removed must also forget the car before it can pair again. The list is `/mnt/hbdebug/cpl/state/bt_bonds.txt`. By cable the phone that is plugged in is used.

## Android Auto on the same CIC

CarPlay and Android Auto (`../aa/`, installed by its own stick) can be used one after the other without a CIC reboot.
Only CarPlay does anything for this; Android Auto is used as it is. Each plugin links its own patched DSP image over
the car's `dvd_dm642.bin` (a link in RAM, `dspload on`), and both hook the same steering-wheel keys.

- **DSP image.** CarPlay's `dspload on` removes Android Auto's link before it links its own image (the DSP is then
  rebooted, as in the first session of a boot). When Android Auto is installed (`/mnt/hbdebug/aap/dvd_dm642_aa.bin`
  exists), every CarPlay session removes its own link when it ends (`dspload release`, no DSP reboot), because
  Android Auto's `dspload on` links only over the stock image. So with both installed, each CarPlay session starts
  with a DSP reboot; with CarPlay alone the link stays for the whole boot, as before.
- **Steering-wheel keys.** CarPlay hooks its keys when a session starts and gives them back when it ends; Android
  Auto hooks the skip keys and the voice key at its first Connect of a boot and keeps them. A CarPlay session that
  finds Android Auto's hook goes in front of it: what CarPlay does not take goes on to Android Auto's hook (which
  gives it to the CIC), and at the end of the session the key goes back to Android Auto's hook. For the voice key
  CarPlay needs the CIC's own handler, which it remembers in `/mnt/hbdebug/cpl/ptt_stock.bin`: CPPlugin.so reads it
  when it is loaded at boot (before Android Auto's autoconnect can hook the key) and any session that finds it free
  writes it too.
- **Video and the stop file.** CarPlay has its own ring `/cpl_live` and stop file `/dev/shmem/cpl.live.stop`; Android
  Auto's `/cicaa_live` is only looked at. CarPlay does not start its `cicaalive` or relink the DSP while Android Auto's
  `cicaalive` reads `/cicaa_live`.

Known limitations (Android Auto itself does not check for CarPlay):

- Do not start Android Auto while a CarPlay session runs (e.g. wireless CarPlay and an Android phone plugged in):
  Android Auto would find CarPlay's DSP link and the video route in use. End the CarPlay session first (Disconnect, or
  the phone gone).
- If Android Auto's first Connect of a boot falls inside a CarPlay session, Android Auto has no steering-wheel keys
  until the next CIC reboot (it tries to hook them only once).
- The voice key goes to Siri while Android Auto's hook is in the entry only if the CIC's handler is remembered
  (normally from the boot itself, see above; `plugin.log`: `voice key: HmiMain's handler remembered`). If it is not,
  the voice key starts BMW voice control during CarPlay in that boot. The skip keys do not need this.

## Troubleshooting

- **No call or Siri audio (voice connection refused):** open an issue with `CPLINSTALL.TXT` from the stick.
- **No CarPlay navigation prompts on an Asian CIC:** turn on **ASN nav prompts** in the install menu's **Config**, or put
  an empty file `apnnav.on` in `CPLSET/` on the stick before installing, then restart the CIC. This is experimental and off
  by default. It changes the CIC's navigation program in RAM only, so turning it off and restarting undoes it.

## Licence

GPL-3.0 (`LICENSE`), except `src/dsp/` (cicaalive and dspload, AAPlugin's code with our changes: PolyForm
Noncommercial 1.0.0, `src/dsp/LICENSE.md`). The third-party components are in `../NOTICE`.

## References

- [DiPlay](https://github.com/shihabal3amri/DiPlay) (GPL-3.0): CarPlay for BYD Android head units. The AirPlay
  pairing (`src/airplay/ap_pairing.c`, `ap_crypto.c`), the timing channel (`ap_ntp.c`), the audio streams
  (`ap_audio.c`), the receiver identity (`ap_identity.c`) and the local MFi authentication (`src/mfi/mfi_local.c`)
  follow its implementation.
