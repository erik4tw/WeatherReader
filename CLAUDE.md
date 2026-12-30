# WeatherReader

EuroScope plugin (C++17, MFC DLL, Win32) for VATSIM controllers. It evaluates the METAR of the active airports and shows
VMC / IMC / LVO, trend, RRS, wind components, RVR, QNH and ATIS letter in a small box on the radar screen.
Controllers of all German FIRs use it, so do not build in anything that only fits one airport or FIR.

`README.md` describes the behaviour as the user sees it. The exact rules are in the comments of `MetarParser.h` and
`DisplayLogic.h`. Read them before you change the evaluation.

## Architecture

| Files | Content | Needs Windows/EuroScope |
|---|---|---|
| `MetarParser.*` | METAR -> state, ceiling, visibility, RVR, wind, trend | no |
| `DisplayLogic.*` | texts, wind lines, RRS, QNH trend, airport list, alert decision | no |
| `AtisParser.*`, `MeepSound.*` | ATIS letters from the VATSIM data feed (JSON), sound as WAV in memory | no |
| `AtisFetcher.*` | background thread that downloads the data feed (WinHTTP) | yes |
| `WeatherBox.*` | layout and drawing of the box (GDI) | yes |
| `WeatherReader.*` | plugin class, radar screen, commands, mouse, settings | yes |

- Rules and texts belong in the files without Windows/EuroScope code, so that they can be tested.
  `WeatherBox` only draws, `WeatherReader` only connects the parts.
- `es/` is the EuroScope SDK. Do not change it.

## Build

Release | x86 (the project platform is called `Win32`), result `Release\WeatherReader.dll`. Run it in a
*Developer Command Prompt for VS* or call `MSBuild.exe` with its full path, it is usually not in the PATH:

```
MSBuild WeatherReader.slnx /p:Configuration=Release /p:Platform=x86
```

`LNK1104` for the DLL means that EuroScope is running and has loaded it. Close EuroScope first.

## Tests

- Windows: `tests\run_tests.bat` in a *Developer Command Prompt for VS*.
- Elsewhere: `g++ -std=c++17 -o /tmp/wrtests tests/WeatherReaderTests.cpp && /tmp/wrtests`
  (the test file includes the sources itself).

Run the tests after every change of the logic. Every new rule and every fixed bug gets a test case.

## Rules that must not be broken

- Evaluate only the part of the METAR before `BECMG`, `TEMPO`, `NOSIG` and `RMK`. The trend is for information only: it never
  affects the state or RRS and causes no flashing or sound.
- LVO takes precedence and uses the lowest RVR of all groups, even if only the RVR of the arrival runways is shown.
- An airport is active only if it is ticked itself (left part of the airport/runway selector). Runways alone do not count.
- No flashing or sound on the first display of an airport or for an unknown state.
- Clicking a flashing QNH in the collapsed list only acknowledges it. The box stays collapsed.
- The data feed is read only on the live network, never on a Sweatbox, as a simulator or in playback. No data is sent.
- Transparent mode has no frame and must be readable on dark and on light profiles.
- Never block the EuroScope thread (no network access or waiting in the plugin callbacks).

## Conventions

- Code, comments, messages and README in English, American spelling ("center"). Tabs for indentation.
- Texts of the box are UTF-8 and are drawn with the W functions. Write special characters as escapes (see `SEPARATOR`), keep
  the source files ASCII.
- `WeatherReader.rc` is UTF-16 LE with BOM. Keep this encoding, otherwise the resource compiler fails.
- Line endings are handled by `.gitattributes`. Do not reformat files you do not have to change.
- Update `README.md` when the visible behaviour changes. Its pictures are in `docs/images`.

## Testing in EuroScope

- `.wbox metar <METAR>` / `.wbox metar off` and `.wbox atis D:J A:E` / `.wbox atis off`. Both apply to the first active airport
  (order as in the sector file). An `*` after the station shows that test data is active.
- Real METARs also load on the Sweatbox, ATIS letters only on the live network.
- Check at least: one airport, 2-3 airports (tabs in the header), more than 3 (own tab row), collapsed and expanded,
  dark and light profile, transparent mode.

## Release

1. Change the version everywhere: `WeatherReader.cpp` (2x), `AtisFetcher.cpp` (user agent), `WeatherReader.rc` (4x).
2. Run the tests, build Release, test in EuroScope.
3. Commit on `master`, tag `vX.Y.Z`, GitHub release "WeatherReader X.Y.Z" with only `WeatherReader.dll` attached.
4. Release notes in English for controllers, not for programmers: New / Improved / Changed / Fixed, plus the installation note.
   See the previous release as a template.
