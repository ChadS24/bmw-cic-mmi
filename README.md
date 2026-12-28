# bmw-cic-mmi: Android Auto and CarPlay for the BMW CIC head unit

Two plugins for the BMW CIC HIGH head unit, each installed by its own USB stick or both from one stick with an
on-screen menu, and the libraries they share.
Each plugin's README says how to build it.

> [!IMPORTANT]
> **Before opening an issue, read the [FAQ](FAQ.md).**

| Path                                  | What                                                    |
| ------------------------------------- | ------------------------------------------------------- |
| [`aa/`](aa/README.md)                 | AAPlugin: Android Auto                                  |
| [`cpl/`](cpl/README.md)               | CPPlugin: Apple CarPlay ([what it does](cpl/README.md#what-it-does)) |
| [`com/c64avc/`](com/c64avc/README.md) | H.264 High-profile decoder blob for the CIC's DM642 DSP |
| `com/wireless/realtek/`               | Realtek's RTL8821CU Wi-Fi and Bluetooth firmware        |
| [`com/instmenu/`](com/instmenu/README.md) | One stick for both plugins, chosen with the iDrive knob |

Clone with `--recurse-submodules` (or run `git submodule update --init --recursive` after a plain clone).

## What the CarPlay plugin does

Apple CarPlay on the CIC's own screen, through its sound system and with its controls. This is the short list;
[`cpl/README.md`](cpl/README.md#what-it-does) has each part in full, with how it is switched on and how far it has
been tried in a car.

With the install:

- **Wired CarPlay**, and **wireless CarPlay** with a USB Wi-Fi + Bluetooth dongle (RTL8821CU chip). Up to 16 phones
  are remembered for wireless, one of them the main phone.
- **The picture** on the whole 1280 x 480 screen, decoded by the CIC's own video DSP.
- **The sound** as an entertainment source of the car, navigation prompts over the music, Siri and phone calls with
  the car's microphone and speakers.
- **The iDrive controller and the steering-wheel keys**, each of which can be given another action.
- **It gives way and comes back:** OPTION leaves CarPlay with the music playing on, the reversing camera and PDC
  take the screen and give it back, mute pauses the phone.
- **It ends and starts with the car:** it disconnects after the car is switched off and connects again after a USB
  hang or a pulled dongle; with Auto-open on it starts by itself.
- **Screen mirroring** beside wireless CarPlay, and **the car's position** for the phone.
- **On the CIC:** the Apple CarPlay page in ten languages, a Settings page (logging, Auto-open, the CIC's own
  messages over CarPlay, dark mode), and in most builds the playing track on the CIC's entertainment page.
- **A web page on the CarPlay Wi-Fi** with the car's range, mileage and location, the phone's route and arrival, its
  battery and signal.
- **Beside Android Auto** on the same CIC.

Switched on with an empty file in `CPLSET/` on the stick, and off as built. Most of these are read from one HmiMain
build only and stay off in every other:

| Switch | What it adds | Needs |
| --- | --- | --- |
| [`arrows.on`](cpl/README.md#turn-arrows-in-the-instrument-cluster) | The phone's next turn in the instrument cluster: arrow, distance and the next road's name, in a small layout far from the turn and the full one near it, placed for the cluster's own display or the head-up display | HmiMain `B1107-501-1123B` or `B1107-501-1123S`, and BMW's navigation program as it was read |
| [`junction.on`](cpl/README.md#the-junctions-other-roads-cplsetjunctionon) | The junction's other roads in the turn's picture | `arrows.on` |
| [`bar.on`](cpl/README.md#the-distance-bar-cplsetbaron) | BMW's distance bar beside the turn | `arrows.on` |
| [`lanes.on`](cpl/README.md#lanes-cplsetlaneson) | The lanes before the turn | `arrows.on` |
| [`arrival.on`](cpl/README.md#arrival-time-and-distance-in-the-on-board-computer-cplsetarrivalon) | The phone's arrival time and distance in the on-board computer | `arrows.on`, `B1107-501-1123S` |
| [`tracklist.on`](cpl/README.md#the-playing-track-in-the-cluster-cplsettrackliston) | The playing track in the cluster | `B1107-501-1123S` |
| [`songlist.on`](cpl/README.md#the-songs-of-the-playing-album-or-playlist-in-the-cluster-cplsetsongliston) | The songs of the playing album or playlist in the cluster, to scroll through and pick | `B1107-501-1123S` |
| [`calllist.on`](cpl/README.md#calls-and-the-phones-call-list-in-the-cluster-cplsetcallliston) | Calls in the cluster, and the phone's recent calls to scroll through and call | `B1107-501-1123S` |
| [`vehiclestatus.on`](cpl/README.md#the-cars-range-for-the-phone-cplsetvehiclestatuson) | The car's range for the phone, and its low-fuel warning | the warning: `B1107-501-1123S` |
| [`callcontrol.on`](cpl/README.md#call-commands-as-iap2-messages-cplsetcallcontrolon) | Answer, hang up and mute as CarPlay's own call commands; hold and DTMF tones on a button | |
| [`cardata.on`](cpl/README.md#wireless) | Every value the car's CarData service tells, on a web page | `B1107-501-1123S` |
| [`telnet.on`](cpl/README.md#the-cics-shell-from-the-phone-cplsettelneton) | The CIC's own shell from a telnet app on the phone, over the CarPlay Wi-Fi | wireless CarPlay |

Not offered: a touch screen (the CIC has none), HEVC video, CarPlay's own screen in the instrument cluster and sound
with more than two channels.

## Required CIC coding

Code the CIC (`CIC` / `HU_CIC`, e.g. with NCS Expert on E-series or E-Sys / BimmerCode on F-series):

| Parameter    | Value   | Why                                                                                                  |
| ------------ | ------- | ---------------------------------------------------------------------------------------------------- |
| `REMOTE_HMI` | `aktiv` | Required for HmiMain to load plugins (without it, installed plugins do not appear in Multimedia).    |
| `SVS`        | `aktiv` | Required for voice/call audio and microphone. [Troubleshoot CarPlay](cpl/README.md#troubleshooting). |

Leave `MIC_OVER_MOST` set to match your car's microphone wiring (`aktiv` if the microphone connects through Combox/TCU/ULF over MOST, `nicht_aktiv` if wired directly to the CIC).

Licences are per directory: `aa/LICENSE.md`, `cpl/LICENSE`, `com/c64avc/LICENSE`, `com/instmenu/LICENSE.md`,
`com/wireless/realtek/LICENCE.rtlwifi-firmware.txt`; `NOTICE` lists the third-party components.
