// DisplayLogic.h: Texts and decisions for the display in the box.
//
// Contains everything that follows from the METAR evaluation (MetarAssessment) and the active runways
// but has nothing to do with Windows or EuroScope: the detail line, the wind lines per runway and the
// check for Reduced Runway Separation (RRS). This way everything can be tested without EuroScope.

#pragma once

#include "MetarParser.h"

#include <string>
#include <vector>

// Separator between items: middle dot (U+00B7), UTF-8 encoded (0xC2 0xB7). All texts of the box are
// UTF-8 and are drawn with the Unicode (W) GDI functions, so the dot looks the same on every system,
// independent of its ANSI code page. The literal is split so that the hex escape does not merge
// with the following character.
const char SEPARATOR[] = " \xC2\xB7" " ";

// Degree sign (U+00B0), UTF-8 encoded (0xC2 0xB0), for the same reason as SEPARATOR.
const char DEGREE_SIGN[] = "\xC2\xB0";

// Wind group as shown in the box, with the direction separated from the speed by a degree sign and a space:
//   "20002KT"     -> "200<deg> 02KT"          (<deg> = DEGREE_SIGN)
//   "23005G20KT"  -> "230<deg> 05G20KT"
//   "VRB05KT"     -> "VRB 05KT"
//   "00000KT"     -> "000<deg> 00KT"          (calm is not treated specially)
//   "250100KT"    -> "250<deg> 100KT"
// Speed and gusts stay as written in the METAR. A group that does not look like a wind group (e.g. with
// metres per second) is returned unchanged, an empty group stays empty.
std::string FormatWindGroup(const std::string& windGroup);

// Trend of the pressure: +1 = QNH rose, -1 = it fell, 0 = no change or not comparable (a missing value, another
// unit such as Q (hPa) against A (inches), or something that is not a number).
// Both values are pressure groups as written in the METAR ("Q1013", "A2992").
int QnhTrend(const std::string& previousQnh, const std::string& qnh);

// How long the trend arrow of the QNH stays at most (15 minutes), in milliseconds.
const unsigned long long QNH_TREND_MAX_AGE_MS = 15ULL * 60ULL * 1000ULL;

// New trend value for an airport after an update:
//   - the QNH has changed: the trend of this change (changeTrend, +1/-1)
//   - otherwise, a new METAR has been loaded (metarChanged) with the same QNH: no trend any more
//   - otherwise, the trend is older than QNH_TREND_MAX_AGE_MS (ageMs = time since the change): no trend any more
//   - otherwise currentTrend stays.
int UpdateQnhTrend(int currentTrend, bool qnhChanged, int changeTrend, bool metarChanged, unsigned long long ageMs);

// Small line with the decisive values, e.g. "CEIL 1200 <dot> VIS 9999", "NO CEIL <dot> VIS 9999" or, if the ceiling
// causes LVO, "CEIL 100 <dot> VIS 9999" (<dot> = SEPARATOR). The RVR is not part of it (it has its own rows, see BuildRvrLines).
// Empty if the state is unknown.
std::string BuildDetail(const MetarAssessment& a);

// One line of the ATIS display: "DEP" or "ARR" and the letter. The caption is empty for a combined ATIS.
struct AtisLine
{
	std::string caption;
	std::string letter;
};

// Splits the ATIS label from the data feed (see AtisParser.h) into the lines to show: "K" -> one line without a
// caption, "D:J A:E" -> "DEP J" and "ARR E", "A:E" -> "ARR E". Empty label: no lines.
std::vector<AtisLine> SplitAtisLabel(const std::string& label);

// Checks a label entered by the user for testing (".wbox atis ..."): "K", "D:J", "A:E" or "D:J A:E", in any case. Returns
// it in the form of the data feed (upper case, departure first), or an empty string if it is not valid.
std::string NormaliseAtisLabel(const std::string& text);

// Maximum number of RVR groups per line of the RVR rows
const int RVR_GROUPS_PER_LINE = 2;

// RVR rows: the RVR groups as written in the METAR (e.g. "R25L/P2000N"), at most RVR_GROUPS_PER_LINE per line,
// separated by two spaces. Only the groups of the landing runways are shown (the controller has to read
// them out to every landing aircraft); landingRunways are the designators of the runway ends that are active
// for arrival, e.g. "25L", "07C", "18". A group belongs to a landing runway if the number matches and the
// side letters (L/C/R) agree (a missing letter on either side matches any). If no landing runway is known or
// none of them has an RVR group, all RVR groups of the METAR are shown. Empty if the METAR has no RVR.
std::vector<std::string> BuildRvrLines(const MetarAssessment& a, const std::vector<std::string>& landingRunways);

// Wind lines, one per active runway number (runways, ascending), e.g. "RWY 25 HW: 5 kts <dot> CW: 3 kts".
// HW = headwind, TW = tailwind, CW = crosswind. The runway heading is the runway number * 10
// (runway 25 = 250 degrees). With gusts, the gust value is shown in brackets and "kts" only once at the
// end of the line: "RWY 18 TW: 13 (23) <dot> CW: 5 (8) kts". With a variable wind direction (VRB)
// nothing can be computed; then there is only one line with the wind. Without a wind group or without an
// active runway there are no lines.
//
// tailwindOverLimit receives true per line if the mean tailwind on the runway is above
// RRS_MAX_TAILWIND_KT; it stays empty if no components can be computed (no wind, VRB).
std::vector<std::string> BuildWindLines(const MetarAssessment& a, const std::vector<int>& runways,
	std::vector<bool>& tailwindOverLimit);

// Text shown when the mouse is over the trend line: the trend as written in the METAR and, if the trend contains a wind
// group with a direction, the wind components per active runway during the trend, one line each (as in BuildWindLines).
std::string BuildTrendHoverText(const MetarTrend& trend, const std::vector<int>& runways);

// Result of the Reduced Runway Separation check over all active runways
struct RrsResult
{
	FlightRules shown;					// state to display: yellow IMC becomes orange if RRS is possible on no runway
	bool weatherAllows;					// the weather allows RRS (yellow IMC, or VMC without SN/SG/PL/GR/GS)
	std::vector<int> allowedRunways;	// runways on which RRS is possible (empty if the weather does not allow RRS)
	bool allAllowed;					// RRS possible on all active runways (also without an active runway)
};

// As far as the weather is concerned, RRS is possible with yellow IMC and with VMC without SN, SG, PL, GR, GS,
// and then only on runways whose tailwind is at most RRS_MAX_TAILWIND_KT. If the wind component is unknown
// (no wind, VRB: tailwindOverLimit empty) or there is no active runway, only the weather decides.
// With yellow IMC the state becomes orange if RRS is possible on no runway; VMC stays VMC.
// With LVO, orange IMC and unknown state there is no RRS statement (allAllowed stays true).
RrsResult EvaluateRrs(const MetarAssessment& a, const std::vector<int>& runways,
	const std::vector<bool>& tailwindOverLimit);

// Note below the large text: normal, bold, normal (e.g. "RRS " + "NOT" + " POSSIBLE")
struct RrsNote
{
	bool present = false;
	std::string before;
	std::string bold;
	std::string after;
};

// Note on RRS matching the displayed state (rrs.shown):
//   yellow IMC: "RRS POSSIBLE", or like VMC if restricted
//   orange IMC: "RRS NOT POSSIBLE"
//   VMC: only if restricted, "RRS NOT POSSIBLE" or "RRS ONLY RWY 07, 18"
//   LVO and unknown: no note
RrsNote BuildRrsNote(const RrsResult& rrs);

// ---------------------------------------------------------------------
// Several airports (e.g. an approach controller who selects more than one airport)
// ---------------------------------------------------------------------

// Maximum number of airports shown in the box at the same time (further ones are ignored)
const size_t MAX_BOX_AIRPORTS = 8;

// Adds an airport (ICAO code in any case, surrounding spaces are ignored) to the list of active airports:
// upper case, no duplicates, in the order of adding. Empty names and further airports beyond MAX_BOX_AIRPORTS
// are ignored. Returns true if the airport was added.
bool AddActiveAirport(std::vector<std::string>& airports, const char* name);

// What has changed at one airport since the last update (decides about flashing and sound).
struct AlertDecision
{
	bool stateChanged = false;	// the displayed state (VMC/IMC/LVO) has changed
	bool qnhChanged = false;	// the QNH has changed
};

// known = the airport was already displayed at the last update (no alert on the first display of an airport).
// There is no alert for the state "unknown" (before or after) and none for a missing QNH (before or after).
AlertDecision DecideAlerts(bool known, FlightRules lastRules, FlightRules rules,
	const std::string& lastQnh, const std::string& qnh);
