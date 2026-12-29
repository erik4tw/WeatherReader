// DisplayLogic.cpp: Texts and decisions for the display in the box (see DisplayLogic.h)

#include "pch.h"
#include "DisplayLogic.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>

std::string FormatWindGroup(const std::string& windGroup)
{
	// Expected: direction (3 digits or VRB), speed (2 or 3 digits), optionally G and the gust speed, then KT
	size_t length = windGroup.size();
	if (length < 7 || windGroup.compare(length - 2, 2, "KT") != 0)
		return windGroup;

	std::string direction = windGroup.substr(0, 3);
	std::string speed = windGroup.substr(3);		// e.g. "08KT", "05G20KT", "100KT"

	bool variable = (direction == "VRB");
	if (!variable)
	{
		for (size_t i = 0; i < direction.size(); i++)
		{
			if (!std::isdigit((unsigned char)direction[i]))
				return windGroup;
		}
	}
	if (!std::isdigit((unsigned char)speed[0]))
		return windGroup;

	if (variable)
		return direction + " " + speed;

	return direction + DEGREE_SIGN + " " + speed;
}

int QnhTrend(const std::string& previousQnh, const std::string& qnh)
{
	if (previousQnh.size() < 2 || qnh.size() < 2 || previousQnh[0] != qnh[0])
		return 0;

	for (size_t i = 1; i < previousQnh.size(); i++)
	{
		if (!std::isdigit((unsigned char)previousQnh[i]))
			return 0;
	}
	for (size_t i = 1; i < qnh.size(); i++)
	{
		if (!std::isdigit((unsigned char)qnh[i]))
			return 0;
	}

	int previous = atoi(previousQnh.c_str() + 1);
	int current = atoi(qnh.c_str() + 1);
	if (current > previous)
		return 1;
	if (current < previous)
		return -1;
	return 0;
}

int UpdateQnhTrend(int currentTrend, bool qnhChanged, int changeTrend, bool metarChanged, unsigned long long ageMs)
{
	if (qnhChanged)
		return changeTrend;
	if (metarChanged)
		return 0;
	if (ageMs >= QNH_TREND_MAX_AGE_MS)
		return 0;
	return currentTrend;
}

std::string BuildDetail(const MetarAssessment& a)
{
	std::string detail;
	char buffer[32];

	// LVO caused by the ceiling: the ceiling shown is the one that caused it (VV/// or a ceiling below the limit),
	// followed by the visibility like in every other state. (An RVR is shown in its own rows.)
	bool ceilingCausesLvo = a.rules == FlightRules::Lvo &&
		(a.verticalVisibilityLost || (a.haveCeiling && a.ceilingFt < LVO_BELOW_CEILING_FT));

	switch (a.rules)
	{
	case FlightRules::Lvo:
	case FlightRules::VMC:
	case FlightRules::ImcYellow:
	case FlightRules::ImcOrange:
		if (ceilingCausesLvo && a.verticalVisibilityLost)
		{
			detail = "CEIL ///";
		}
		else if (a.haveCeiling)
		{
			sprintf_s(buffer, "CEIL %d", a.ceilingFt);
			detail = buffer;
		}
		else
		{
			detail = "NO CEIL";
		}

		detail += SEPARATOR;
		detail += "VIS ";
		if (a.haveVisibility)
		{
			sprintf_s(buffer, "%d", a.visibilityM);
			detail += buffer;
		}
		else
		{
			detail += "-";
		}

		// In addition the wintry phenomenon found (SN, SG, PL, GR, GS), which rules out RRS
		if (a.wintryCode[0] != '\0')
		{
			detail += SEPARATOR;
			detail += a.wintryCode;
		}
		break;

	default:
		break;
	}

	return detail;
}

namespace
{
	// Value of the wind component, with the gust value in brackets for gusts, e.g. "13" or "13 (23)".
	// If the gust value equals the mean value (e.g. crosswind 0), it is not shown separately.
	std::string FormatComponent(int meanKt, int gustKt, bool hasGust)
	{
		char buffer[32];
		if (hasGust && gustKt != meanKt)
			sprintf_s(buffer, "%d (%d)", meanKt, gustKt);
		else
			sprintf_s(buffer, "%d", meanKt);
		return buffer;
	}
}

std::vector<std::string> BuildWindLines(const MetarAssessment& a, const std::vector<int>& runways,
	std::vector<bool>& tailwindOverLimit)
{
	std::vector<std::string> lines;
	tailwindOverLimit.clear();
	if (!a.haveWind || runways.empty())
		return lines;

	bool hasGust = a.windGustKt > a.windSpeedKt;
	char buffer[64];

	if (a.windVariable)
	{
		if (hasGust)
			sprintf_s(buffer, "WIND VRB %d (%d) kts", a.windSpeedKt, a.windGustKt);
		else
			sprintf_s(buffer, "WIND VRB %d kts", a.windSpeedKt);
		lines.push_back(buffer);
		return lines;
	}

	for (size_t i = 0; i < runways.size(); i++)
	{
		WindComponents mean = ComputeWindComponents(a.windDirDeg, a.windSpeedKt, runways[i] * 10);
		WindComponents gust = hasGust ? ComputeWindComponents(a.windDirDeg, a.windGustKt, runways[i] * 10) : mean;

		// Tailwind if the component is negative (at 0 the gust value decides)
		int reference = (mean.headwindKt != 0) ? mean.headwindKt : gust.headwindKt;
		bool tailwind = reference < 0;
		tailwindOverLimit.push_back(-mean.headwindKt > RRS_MAX_TAILWIND_KT);

		sprintf_s(buffer, "RWY %02d %s: ", runways[i], tailwind ? "TW" : "HW");
		std::string line = buffer;
		line += FormatComponent(abs(mean.headwindKt), abs(gust.headwindKt), hasGust);
		if (!hasGust)
			line += " kts";

		line += SEPARATOR;
		line += "CW: ";
		line += FormatComponent(mean.crosswindKt, gust.crosswindKt, hasGust);
		line += " kts";

		lines.push_back(line);
	}

	return lines;
}

std::string BuildTrendHoverText(const MetarTrend& trend, const std::vector<int>& runways)
{
	std::string text = trend.text;
	if (!trend.windChanges || trend.assessment.windVariable)
		return text;

	std::vector<bool> tailwindOverLimit;
	std::vector<std::string> lines = BuildWindLines(trend.assessment, runways, tailwindOverLimit);
	for (size_t i = 0; i < lines.size(); i++)
		text += "\n" + lines[i];
	return text;
}

RrsResult EvaluateRrs(const MetarAssessment& a, const std::vector<int>& runways,
	const std::vector<bool>& tailwindOverLimit)
{
	RrsResult result;
	result.shown = a.rules;
	result.weatherAllows = false;
	result.allAllowed = true;

	bool wintry = a.wintryCode[0] != '\0';
	if (a.rules == FlightRules::VMC && wintry)
	{
		result.allAllowed = false;		// VMC, but SN/SG/PL/GR/GS: RRS on no runway
		return result;
	}

	if (a.rules != FlightRules::ImcYellow && a.rules != FlightRules::VMC)
		return result;

	result.weatherAllows = true;

	bool windKnown = !runways.empty() && tailwindOverLimit.size() == runways.size();
	for (size_t i = 0; i < runways.size(); i++)
	{
		if (windKnown && tailwindOverLimit[i])
			result.allAllowed = false;
		else
			result.allowedRunways.push_back(runways[i]);
	}

	if (a.rules == FlightRules::ImcYellow && !runways.empty() && result.allowedRunways.empty())
		result.shown = FlightRules::ImcOrange;

	return result;
}

RrsNote BuildRrsNote(const RrsResult& rrs)
{
	RrsNote note;

	switch (rrs.shown)
	{
	case FlightRules::ImcOrange:
		note.present = true;
		note.before = "RRS ";
		note.bold = "NOT";
		note.after = " POSSIBLE";
		return note;

	case FlightRules::ImcYellow:
		if (rrs.allAllowed)
		{
			note.present = true;
			note.before = "RRS ";
			note.after = "POSSIBLE";
			return note;
		}
		break;		// restricted: like VMC

	case FlightRules::VMC:
		break;

	default:
		return note;	// LVO and unknown: no note
	}

	if (rrs.allAllowed)
		return note;	// VMC without restriction: no note

	note.present = true;
	note.before = "RRS ";
	if (rrs.allowedRunways.empty())
	{
		note.bold = "NOT";
		note.after = " POSSIBLE";
	}
	else
	{
		// RRS on only some of the active runways, e.g. "RRS ONLY RWY 07, 18"
		note.bold = "ONLY";
		note.after = " RWY";
		for (size_t i = 0; i < rrs.allowedRunways.size(); i++)
		{
			char number[16];
			sprintf_s(number, "%s%02d", i == 0 ? " " : ", ", rrs.allowedRunways[i]);
			note.after += number;
		}
	}
	return note;
}

namespace
{
	// Splits a runway designator such as "25L", "07C" or "18" into number and side letter (0 = none).
	bool ParseRunwayDesignator(const std::string& name, int& number, char& side)
	{
		size_t i = 0;
		int value = 0;
		while (i < name.size() && isdigit((unsigned char)name[i]) && i < 2)
			value = value * 10 + (name[i++] - '0');
		if (i == 0 || value < 1 || value > 36)
			return false;

		number = value;
		side = 0;
		if (i < name.size())
		{
			char letter = (char)toupper((unsigned char)name[i]);
			if (letter == 'L' || letter == 'C' || letter == 'R')
				side = letter;
		}
		return true;
	}
}

std::string NormaliseAtisLabel(const std::string& text)
{
	std::string upper;
	for (size_t i = 0; i < text.size(); i++)
		upper += (char)toupper((unsigned char)text[i]);

	std::string combined, departure, arrival;
	std::vector<AtisLine> lines = SplitAtisLabel(upper);
	for (size_t i = 0; i < lines.size(); i++)
	{
		const std::string& letter = lines[i].letter;
		if (letter.size() != 1 || letter[0] < 'A' || letter[0] > 'Z')
			return std::string();

		std::string& target = lines[i].caption.empty() ? combined : (lines[i].caption == "DEP" ? departure : arrival);
		if (!target.empty())
			return std::string();
		target = letter;
	}

	if (!combined.empty())
		return (departure.empty() && arrival.empty()) ? combined : std::string();
	if (!departure.empty() && !arrival.empty())
		return "D:" + departure + " A:" + arrival;
	if (!departure.empty())
		return "D:" + departure;
	return arrival.empty() ? std::string() : "A:" + arrival;
}

std::vector<AtisLine> SplitAtisLabel(const std::string& label)
{
	std::vector<AtisLine> lines;
	size_t pos = 0;
	while (pos < label.size())
	{
		size_t end = label.find(' ', pos);
		if (end == std::string::npos)
			end = label.size();
		std::string part = label.substr(pos, end - pos);
		pos = end + 1;
		if (part.empty())
			continue;

		AtisLine line;
		line.letter = part;
		if (part.size() > 2 && part[1] == ':' && (part[0] == 'D' || part[0] == 'A'))
		{
			line.caption = (part[0] == 'D') ? "DEP" : "ARR";
			line.letter = part.substr(2);
		}
		lines.push_back(line);
	}
	return lines;
}

std::vector<std::string> BuildRvrLines(const MetarAssessment& a, const std::vector<std::string>& landingRunways)
{
	std::vector<std::string> lines;
	if (a.rvrGroups.empty())
		return lines;

	// Runway ends that are active for arrival
	std::vector<RvrGroup> landing;
	for (size_t i = 0; i < landingRunways.size(); i++)
	{
		RvrGroup runway;
		if (ParseRunwayDesignator(landingRunways[i], runway.runway, runway.side))
			landing.push_back(runway);
	}

	// RVR groups of these runways; if there are none, all groups
	std::vector<std::string> selected;
	for (size_t g = 0; g < a.rvrGroups.size(); g++)
	{
		for (size_t r = 0; r < landing.size(); r++)
		{
			if (a.rvrGroups[g].runway == landing[r].runway &&
				(a.rvrGroups[g].side == 0 || landing[r].side == 0 || a.rvrGroups[g].side == landing[r].side))
			{
				selected.push_back(a.rvrGroups[g].text);
				break;
			}
		}
	}
	if (selected.empty())
	{
		for (size_t g = 0; g < a.rvrGroups.size(); g++)
			selected.push_back(a.rvrGroups[g].text);
	}

	for (size_t i = 0; i < selected.size(); i += RVR_GROUPS_PER_LINE)
	{
		std::string line = selected[i];
		for (size_t j = i + 1; j < selected.size() && j < i + RVR_GROUPS_PER_LINE; j++)
			line += "  " + selected[j];
		lines.push_back(line);
	}
	return lines;
}

bool AddActiveAirport(std::vector<std::string>& airports, const char* name)
{
	if (name == nullptr)
		return false;

	std::string icao = name;
	while (!icao.empty() && isspace((unsigned char)icao[icao.size() - 1]))
		icao.erase(icao.size() - 1);
	while (!icao.empty() && isspace((unsigned char)icao[0]))
		icao.erase(0, 1);
	if (icao.empty() || airports.size() >= MAX_BOX_AIRPORTS)
		return false;

	for (size_t i = 0; i < icao.size(); i++)
		icao[i] = (char)toupper((unsigned char)icao[i]);

	for (size_t i = 0; i < airports.size(); i++)
		if (airports[i] == icao)
			return false;

	airports.push_back(icao);
	return true;
}

AlertDecision DecideAlerts(bool known, FlightRules lastRules, FlightRules rules,
	const std::string& lastQnh, const std::string& qnh)
{
	AlertDecision decision;
	decision.stateChanged = known &&
		rules != lastRules &&
		rules != FlightRules::Unknown &&
		lastRules != FlightRules::Unknown;
	decision.qnhChanged = known &&
		!qnh.empty() &&
		!lastQnh.empty() &&
		qnh != lastQnh;
	return decision;
}
