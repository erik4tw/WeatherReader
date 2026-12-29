# WeatherReader

A small [EuroScope](https://www.euroscope.hu/) plugin for VATSIM controllers. It shows the weather
state of the **active airport** (as selected in the *Active airport/runway selector*; several airports if you select
several) in a small, draggable box on the radar screen, so you do not have to read and interpret the METAR yourself.

> **For simulation use on the VATSIM network only. Never use it for real-world aviation.**
> The plugin is a convenience aid, not an authoritative source. Always check the METAR and
> the applicable procedures yourself.

## What it shows

<table>
  <tr>
    <td align="center"><img src="docs/images/vmc.png" width="200" alt="VMC"><br><b>VMC</b></td>
    <td align="center"><img src="docs/images/imc-yellow.png" width="200" alt="IMC, RRS possible"><br><b>IMC</b>, RRS possible</td>
    <td align="center"><img src="docs/images/imc-orange.png" width="200" alt="IMC, RRS not possible"><br><b>IMC</b>, RRS not possible</td>
    <td align="center"><img src="docs/images/lvo.png" width="200" alt="LVO with RVR"><br><b>LVO</b> with RVR</td>
  </tr>
</table>

Hold the mouse over the state to see the METAR, or over the trend to see the trend and its wind components:

<table>
  <tr>
    <td align="center"><img src="docs/images/hover-metar.png" alt="Complete METAR below the box"><br>METAR</td>
    <td align="center"><img src="docs/images/hover-trend.png" alt="Trend with wind components below the box"><br>Trend with wind; the QNH has just fallen</td>
  </tr>
</table>

Several airports, e.g. for a center sector:

<table>
  <tr>
    <td align="center"><img src="docs/images/multi-expanded.png" alt="Five airports, expanded"><br>Expanded, one tab per airport</td>
    <td align="center"><img src="docs/images/multi-collapsed.png" alt="Five airports, collapsed"><br>Collapsed, one row per airport</td>
  </tr>
  <tr>
    <td align="center"><img src="docs/images/multi-tabs.png" alt="Three airports with the tabs in the header, trend shown"><br>Up to three airports: tabs in the header</td>
    <td align="center"><img src="docs/images/multi-alert.png" alt="Row of one airport flashing red"><br>A row flashes when the state changes (here to LVO)</td>
  </tr>
</table>

<p align="center">
  <img src="docs/images/collapsed.png" alt="Collapsed box"><br>
  <i>One airport, collapsed: station, ATIS letter (if known), wind and QNH stay visible.</i>
</p>

An asterisk after the station (`EDDF*`) marks a test METAR or test ATIS set with `.wbox metar` or `.wbox atis`.

The box in detail (expanded):

```
K WX EDDF · 1420z      <- ATIS letter (bold, blue), station (coloured like the state) and METAR time (UTC); the arrow collapses the box
250° 08KT       ↑Q1019 <- wind (direction, speed) and QNH, bold; the arrow shows the QNH trend
   R25L/P2000N         <- RVR of the landing runways, as in the METAR (only if the METAR has an RVR, expanded only)
IMC        TREND LVO   <- state (large) and state during the trend (only with BECMG/TEMPO), coloured; hold the mouse over the
        RRS POSSIBLE      state to see the complete METAR, over the trend to see the trend. Below: note on RRS
RWY 25 HW: 5 kts · CW: 3 kts
RWY 18 TW: 13 (23) · CW: 5 (8) kts   <- per active runway; gusts in brackets
  CEIL 1200 · VIS 9999 <- the values the state is based on (or NO CEIL)
```

| State                  | Colour        | Meaning                                                                  |
|------------------------|---------------|--------------------------------------------------------------------------|
| **VMC**                | green         | Ceiling >= 1500 ft (or none) and visibility >= 5000 m                    |
| **IMC**                | yellow        | IMC, weather allows RRS (visibility >= 5000 m, ceiling >= 1000 ft, no SN/SG/PL/GR/GS) |
| **IMC**                | orange        | IMC, RRS not possible                                                    |
| **LVO**                | red           | Ceiling < 200 ft (incl. VV///) or RVR <= 600 m; takes precedence         |
| **-**                  | grey          | No airport active, no METAR yet, or METAR cannot be evaluated            |

* **Trend:** if the METAR has a trend other than NOSIG (BECMG or TEMPO), a small line next to the state shows the state
  during the trend in its colour, e.g. `TREND IMC` (also if the state stays the same, e.g. `TREND VMC` when only the wind
  changes). Hold the mouse over it to see the trend as written in the METAR and, if the trend contains a wind, the wind components per active runway during the trend. Elements the trend does not mention are taken from
  the METAR. The trend is **for information only**: it never counts for the state or for RRS and causes no flashing or
  sound. It is shown when the box is expanded.
* **RRS and tailwind:** RRS additionally requires a mean tailwind of at most 5 kt on the runway. Yellow
  IMC turns orange if RRS is possible on none of the active runways; with VMC (or yellow IMC) and
  only some runways restricted the note reads e.g. `RRS ONLY RWY 07, 18`, and the wind line of a
  restricted runway turns orange. Wintry weather (SN, SG, PL, GR, GS) rules out RRS even in VMC.
* **Change of state:** if the state changes at the same airport, the box flashes for 10 seconds and a short
  "meep" is played. (Not on the first display, on an airport change or for "unknown".)
* **Several airports** (e.g. as an approach controller): every airport that is ticked in the airport/runway selector (the airport itself, in the left part of the dialog; runways alone do not count) gets
  its own entry (up to 8; the weather of each one is evaluated with its own METAR, runways and ATIS).
  *Collapsed*, the header only says `WX` and the box has one row per airport: ATIS letter (blue, if known), ICAO code
  (coloured like its state), wind group and QNH, so you can see the ATIS of every airport without expanding the box. The collapsed box is compact: only as wide as its rows need, with wind and QNH close together. Hold the mouse over an ICAO code to see the METAR of that airport. *Click a row* to select that airport; the box expands and shows it in detail as described above.
  *Expanded*, the header has a tab with the ICAO code for every airport (with more than three airports the tabs are in a row of their own below it); click a tab to switch to another airport.
  If the state of an airport changes, its row or tab flashes in the state colour **until you click it**; a changed QNH
  flashes inverted until you click it (click the QNH itself: in the collapsed list this only acknowledges the QNH and the box stays collapsed; in the detail view, click the QNH as before). The "meep" is played for every change.
  With only one airport everything works as described above.
* **Transparent background:** click the small chequerboard symbol in the header (left of the arrow) to make the background
  transparent. Only the header stays opaque, below it only the texts are drawn (with a thin outline). The plugin measures how light the radar screen behind the box is and adapts the text colours, so it can be read on dark and on light profiles. The box is then
  moved at its header or at the state, and whatever is visible behind it can be clicked. Flashing areas stay coloured.
* **Wind and QNH:** the main wind group (without the varying-direction group) and the QNH are shown in bold above the
  state, so the box can be used to read out the wind. The direction is followed by a degree sign and
  separated from the speed by a space: `250° 08KT`, with gusts `230° 05G20KT`, variable direction `VRB 05KT`, calm
  `000° 00KT`. Speed and gusts are shown as written in the METAR.
  **QNH trend:** when the QNH of an airport changes, a small arrow before the QNH (a line with an open "roof", as on a real
  system) shows the direction of the last change (↑ rose, ↓ fell, e.g. `↓Q1011`). It goes away when a new METAR with the same QNH is loaded or after 15 minutes, whichever comes first, and is drawn by the plugin itself (not as a
  text character), so it looks the same on every PC. Nothing is shown on the first display of an airport. If the QNH changes at the same airport, the same "meep" is played and the QNH
  flashes inverted **until you click on it** with the mouse (as a confirmation that you have seen it). The row stays visible when the box is collapsed (then the box consists of the header and this row). "WX <ICAO>" in the header is coloured like the state, so the weather state is also visible when collapsed.
* **ATIS letter:** EuroScope does not offer the ATIS letter to plugins, so the plugin reads it from the public
  [VATSIM data feed](https://data.vatsim.net/v3/vatsim-data.json) and shows it at the left of the header, also when the
  box is collapsed. It looks for the stations `<ICAO>_ATIS`, `<ICAO>_A_ATIS` and `<ICAO>_D_ATIS`: a combined ATIS (or equal
  arrival and departure letters) shows e.g. `K`, different letters show `DEP K` above `ARR L`, a single arrival or departure ATIS
  shows `ARR L` or `DEP K`. Nothing is shown if the airport has no ATIS online.
  **Network access:** a background thread downloads the feed (HTTPS GET, no login, about every 30 seconds, via the
  Windows proxy settings) and only while EuroScope is connected to the live VATSIM network. On a Sweatbox, as a simulator
  or in playback nothing is downloaded and no letter is shown. No data is sent anywhere.
* **RVR:** if the METAR contains RVR groups, they are shown as written in the METAR (e.g. `R25L/P2000N`) in bold below the
  wind/QNH row, as the controller has to read them out to every landing aircraft. Only the groups of the runway ends that
  are ticked as **arrival** runways in the airport/runway selector are shown, at most two per row. If no arrival runway is
  selected, or none of them has an RVR group, all RVR groups of the METAR are shown. The rows are only visible when the
  box is expanded. For the LVO decision the lowest RVR of *all* groups still counts (<= 600 m).
* **Runways** are taken from the airport/runway selector (departure or arrival, all parallel runways
  of a number are merged to one line). The runway heading is derived from the runway number (x 10).
* Only the current weather before `BECMG`, `TEMPO`, `NOSIG` and `RMK` is evaluated.
  `CB`/`TCU` clouds without a height are assumed to be at least 1500 ft. Wind must be given in knots (`KT`).

The exact rules are documented in [`MetarParser.h`](MetarParser.h) and [`DisplayLogic.h`](DisplayLogic.h).

## Installation

1. Download `WeatherReader.dll` (Release build, 32-bit) from the
   [Releases](../../releases) page.
2. In EuroScope open **Other SET > Plug-ins**, click **Load** and select the DLL.
3. **Allow the plugin to draw on the radar screens (required, once):** select *WeatherReader* in the plug-in list. In the
   box **Forbidden to draw on types** (right) select *Standard ES radar screen* and *Ground Radar display* and move them
   to **Allowed to draw on types** (left) with the **<<** button. Without this the box is not shown. EuroScope saves
   the setting when you close it (with your settings, as for any other plug-in).
4. The box appears in the standard radar screen and in the ground radar. Drag it to where you want it; the
   position, the collapsed state and the transparency are saved per screen type in your EuroScope settings.

> **If EuroScope cannot load the DLL:** Windows may have marked the downloaded file as blocked. Right-click
> `WeatherReader.dll` in the Explorer, choose **Properties**, tick **Unblock** at the bottom of the *General* tab
> (if it is shown), click **OK** and load the plugin again.

## Commands

| Command                    | Effect                                                             |
|----------------------------|--------------------------------------------------------------------|
| `.wbox`                    | Show/hide the box                                                  |
| `.wbox metar <METAR>`      | Use the given METAR instead of the live one (an `*` follows the station; with several airports it applies to the first one); handy for testing, also on a Sweatbox |
| `.wbox metar off`          | Use the live METAR again (also: `.wbox metar` without text)        |
| `.wbox atis <LETTERS>`     | Use the given ATIS letters instead of the live ones for the first airport (an `*` follows the station): `K`, `D:J`, `A:E` or `D:J A:E`; for testing, also on a Sweatbox |
| `.wbox atis off`           | Use the live ATIS letters again (also: `.wbox atis` without text)  |

## Building

Requirements: Visual Studio with the *Desktop development with C++* workload including *MFC* (platform toolset
v145 as configured; adjust if needed). EuroScope is a 32-bit application, so build the **Win32 / x86** configuration.

1. Open `WeatherReader.slnx` (or `WeatherReader.vcxproj`).
2. Select **Release | x86** and build. The Release configuration links MFC statically, so no Visual C++
   redistributable is needed on the target machine. The result is `Release\WeatherReader.dll`.

The EuroScope plugin SDK (`es/EuroScopePlugIn.h`, `es/EuroScopePlugInDll.lib`) is included in the repository and was
created by Gergely Csernak, the author of EuroScope.

## Tests

The METAR evaluation, wind components, RRS logic, texts, the airport list and alert decisions, and the data feed parser are covered by a small test program that needs neither
EuroScope nor MFC. Open a *Developer Command Prompt for VS* and run:

```
tests\run_tests.bat
```

## Project layout

| File                          | Content                                                        |
|-------------------------------|----------------------------------------------------------------|
| `MetarParser.*`               | METAR evaluation (flight rules, visibility, ceiling, RVR, wind) |
| `DisplayLogic.*`              | Detail line, wind lines, RRS decision and note, airport list and alert decision (pure logic) |
| `AtisParser.*`                | Reads the ATIS letters from the VATSIM data feed (JSON text)   |
| `AtisFetcher.*`               | Background download of the data feed (WinHTTP)                 |
| `MeepSound.*`                 | The change-of-state sound, generated in memory                 |
| `WeatherBox.*`                | Drawing and layout of the box (GDI)                            |
| `WeatherReader.*`             | EuroScope plugin class and radar screen                        |
| `tests/`                      | Console test program                                           |

## License

See the `LICENSE` file in the repository.
