// WeatherReader.h: Main header file for the WeatherReader DLL
//

#pragma once

#ifndef __AFXWIN_H__
	#error "include 'pch.h' before including this file for PCH"
#endif

#include "resource.h"		// main symbols
#include "es/EuroScopePlugIn.h"	// EuroScope plugin SDK
#include "WeatherBox.h"		// info box
#include "MetarParser.h"	// VMC/IMC from the METAR
#include "AtisFetcher.h"	// ATIS letters from the VATSIM data feed
#include <map>
#include <string>
#include <vector>


// CWeatherReaderApp
// The MFC application object of the DLL (see WeatherReader.cpp).
//

class CWeatherReaderApp : public CWinApp
{
public:
	CWeatherReaderApp();

// Overrides
public:
	virtual BOOL InitInstance();

	DECLARE_MESSAGE_MAP()
};


// CWeatherReaderPlugIn
// The actual EuroScope plugin class.
//

class CWeatherReaderPlugIn : public EuroScopePlugIn::CPlugIn
{
public:
	CWeatherReaderPlugIn();
	virtual ~CWeatherReaderPlugIn();

	// Called when a dot command is entered in the EuroScope command line.
	//   .wbox                 show/hide the box
	//   .wbox metar <METAR>   use a test METAR instead of the live METAR (for testing; with several active airports
	//                         it applies to the first one)
	//   .wbox metar           (without text) or ".wbox metar off": use the live METAR again
	//   .wbox atis <LETTERS>  use test ATIS letters ("K", "D:J", "A:E" or "D:J A:E") for the first active airport
	//   .wbox atis            (without text) or ".wbox atis off": use the letters of the data feed again
	virtual bool OnCompileCommand(const char* sCommandLine);

	// Called when a radar screen is opened. We return a radar screen
	// into which the box is drawn.
	virtual EuroScopePlugIn::CRadarScreen* OnRadarScreenCreated(const char* sDisplayName,
		bool NeedRadarContent, bool GeoReferenced, bool CanBeSaved, bool CanBeCreated);

	// Called when EuroScope receives a new METAR (at the same time as EuroScope).
	virtual void OnNewMetarReceived(const char* sStation, const char* sFullMetar);

	// Called by EuroScope once per second (detects login/logout and station changes).
	virtual void OnTimer(int Counter);

	CWeatherBox& GetBox() { return m_Box; }

	// Stops the flashing of an airport (clicked in a radar screen): only its QNH, or state and QNH.
	void AcknowledgeAirport(const std::string& icao, bool qnhOnly);

	// Saves/loads position and collapsed state of the box of a screen type (sScreenKey e.g. "Ground")
	// in the EuroScope settings (settings file).
	void SaveBoxLayout(const char* sScreenKey, const CWeatherBox& box);
	void LoadBoxLayout(const char* sScreenKey, CWeatherBox& box);

private:
	// Updates the entries of the box: one per active airport (several if e.g. an approach controller selected
	// more than one airport).
	void UpdateBox();

	// Builds the entry of one airport: weather state, texts, ATIS, and the flashing/sound decision (playSound is set
	// to true on a change). useTestMetar: the test METAR applies to this airport. multi: several airports are shown.
	WeatherBoxEntry BuildEntry(const std::string& station, bool useTestMetar, bool useTestAtis, bool multi, bool& playSound);

	// Returns the runway numbers (e.g. 25 for 25L, 25C and 25R; 18 for 18) that are active in the airport selector
	// as departure or arrival runway for the airport station, ascending and without duplicates.
	std::vector<int> FindActiveRunways(const std::string& station);

	// Returns the designators of the runway ends (e.g. "25L", "07C", "18") that are active for arrival
	// (landing) at the airport station in the airport selector.
	std::vector<std::string> FindLandingRunways(const std::string& station);

	// Plays the short "meep" (change of the weather state).
	void PlayChangeSound();

	// Returns the airports that are active in the "Active airport/runway selector dialog" (e.g. "EDDK"),
	// upper case, in the order of the sector file; empty if none is active.
	std::vector<std::string> FindActiveAirports();

	CWeatherBox m_Box;	// the info box with the entries of all active airports

	// Last displayed state per airport: on a change at the same airport the airport flashes (state) or its
	// QNH flashes (until clicked). An airport that is no longer active is forgotten.
	struct AirportMemory
	{
		FlightRules rules = FlightRules::Unknown;
		std::string qnh;
		int qnhTrend = 0;		// direction of the last QNH change (+1 up, -1 down, 0 none); see UpdateQnhTrend
		ULONGLONG qnhTrendSince = 0;	// GetTickCount64() of that change
		std::string metar;		// the METAR evaluated last (to see whether a new one has been loaded)
		WeatherBoxAlert alert;
	};
	std::map<std::string, AirportMemory> m_Memory;

	// Test METAR (set via ".wbox metar ..."); empty = use the live METAR
	std::string m_TestMetar;

	// Test ATIS letters (set via ".wbox atis ..."), e.g. "D:J A:E"; empty = use the letters of the data feed
	std::string m_TestAtis;

	std::vector<unsigned char> m_MeepWav;	// the generated "meep" as a WAV in memory

	CAtisFetcher m_Atis;	// background download of the ATIS letters (VATSIM data feed)

	std::map<std::string, std::string> m_Metars;	// station (upper case) -> last METAR
};


// CWeatherRadarScreen
// The radar screen into which the box is drawn. When the box is moved with the
// mouse, EuroScope calls OnMoveScreenObject.
//

class CWeatherRadarScreen : public EuroScopePlugIn::CRadarScreen
{
public:
	CWeatherRadarScreen(CWeatherReaderPlugIn* pOwner, const char* sScreenKey);
	virtual ~CWeatherRadarScreen();

	virtual void OnRefresh(HDC hDC, int Phase);
	virtual void OnMoveScreenObject(int ObjectType, const char* sObjectId, POINT Pt, RECT Area, bool Released);
	virtual void OnClickScreenObject(int ObjectType, const char* sObjectId, POINT Pt, RECT Area, int Button);
	virtual void OnOverScreenObject(int ObjectType, const char* sObjectId, POINT Pt, RECT Area);
	virtual void OnAsrContentToBeClosed(void);

private:
	// Radar area without the top bar (toolbar): the box may lie here.
	RECT GetAllowedArea();

	CWeatherReaderPlugIn* m_pOwner;
	std::string m_Key;	// screen type under which position and collapsed state are saved
	CWeatherBox m_Box;	// the box of this screen: own position and own collapsed state

	// Mouse over the large text, the trend line or an ICAO code of the collapsed list: the METAR or the trend is shown. EuroScope only reports that the mouse
	// is over an object, not that it leaves it; a timer that runs only while the text is shown checks this.
	void StartHover(int objectType, const std::string& icao, POINT pt);
	void EndHover();
	bool IsMouseStillOver() const;
	static void CALLBACK HoverTimerProc(HWND hWnd, UINT message, UINT_PTR id, DWORD time);

	int m_HoverObject;		// type of the screen object the mouse is over, 0 = none
	std::string m_HoverIcao;	// collapsed list: the airport whose ICAO code the mouse is over
	POINT m_HoverOffset;	// screen position minus position in the radar screen
	HWND m_hHoverWindow;	// the window under the mouse
	static CWeatherRadarScreen* s_pHoverScreen;	// the screen whose text is shown (the mouse is only over one)
	static UINT_PTR s_HoverTimer;
};
