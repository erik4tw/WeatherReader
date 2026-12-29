// WeatherBox.h: Small info box for the WeatherReader plugin
//
// The box shows the weather of one or more airports (every airport that is active in the airport selector).
// Each airport is one "entry" (WeatherBoxEntry).
//
// One airport (the usual case): at the top the header with the station (e.g. "WX EDDF"; at its left the ATIS
// letter, if known), below it the wind group and QNH (bold), then the state in large letters (e.g. "VMC"). To
// the right of it are the state during the trend (e.g. "TREND IMC", only if the METAR has a BECMG or TEMPO) and a small
// note (e.g. "RRS POSSIBLE"); without both the state is centred. Below follow the wind components per runway and a line with the values. If the METAR has RVR
// groups, one or more bold rows with them follow below the wind/QNH row (expanded only). An arrow at the top
// right of the header collapses and expands the box; when collapsed only the header (with ATIS letter) and the
// wind/QNH row are visible.
//
// Several airports: when collapsed, the header only says "WX" and below it there is one row per airport with
// the ATIS letter (light blue, if known), the ICAO code (in the colour of its weather state), the wind group and
// the QNH. A click on a row selects the
// airport and expands the box. When expanded, tabs with the ICAO codes are in the header, next to the METAR time
// (with more than three airports in a row of their own below the header); the
// selected airport is shown in detail as described above. A click on another tab selects that airport.
// A change at an airport (state or QNH) makes its row or tab flash until it is clicked.
//
// The trend of the QNH (compared with the previous value of the airport) is a small arrow (a line with an open
// "roof") that points up or down before the QNH. It is drawn with GDI lines, not as a text character, so it
// looks the same on every system.
//
// The symbol to the left of the arrow makes the background transparent: only the header stays opaque.
//
// The box is at least 140 pixels wide and grows if the header, note, value line or rows need more room.
//
// The box is not a window of its own but is drawn by EuroScope into the radar screen
// (like e.g. the menu of vSID). This way it can never leave the EuroScope window. The class only
// knows position, content and drawing; moving it with the mouse is done by EuroScope via a
// "screen object" (see CWeatherRadarScreen).

#pragma once

#include <string>
#include <vector>

// "Until acknowledged": value for the end of a flash that stops only when the user clicks.
const ULONGLONG FLASH_UNTIL_ACKNOWLEDGED = (ULONGLONG)-1;

// Flashing of one airport: the state flashes (coloured area) until flashEnd, the QNH flashes (inverted) until
// it is acknowledged. All times are GetTickCount64() values.
struct WeatherBoxAlert
{
	ULONGLONG flashStart = 0;
	ULONGLONG flashEnd = 0;			// 0 = not flashing, FLASH_UNTIL_ACKNOWLEDGED = until clicked
	ULONGLONG qnhFlashStart = 0;
	bool qnhAlert = false;

	// Makes the state flash for durationMs milliseconds; 0 = until acknowledged.
	void StartFlash(unsigned int durationMs)
	{
		flashStart = GetTickCount64();
		flashEnd = (durationMs == 0) ? FLASH_UNTIL_ACKNOWLEDGED : flashStart + durationMs;
	}

	// Makes the QNH flash until acknowledged. If it is already flashing, nothing changes (keeps the rhythm).
	void StartQnhAlert()
	{
		if (qnhAlert)
			return;
		qnhFlashStart = GetTickCount64();
		qnhAlert = true;
	}

	// Stops the flashing: only the QNH, or both state and QNH.
	void Acknowledge(bool qnhOnly)
	{
		qnhAlert = false;
		if (!qnhOnly)
			flashEnd = 0;
	}
};

// Everything the box shows for one airport.
struct WeatherBoxEntry
{
	std::string icao;			// airport, e.g. "EDDF" (empty if there is none)
	std::string station;		// header text after "WX ", e.g. "EDDF <dot> 1420z" or "-"
	std::string text;			// the large text, e.g. "VMC"
	COLORREF colour = RGB(255, 255, 255);	// colour of the weather state
	std::string metar;			// the complete METAR (shown when the mouse is over the large text)

	std::string trend;			// small line below the large text, e.g. "TREND IMC"; empty = no trend (or NOSIG)
	COLORREF trendColour = RGB(255, 255, 255);	// colour of the state during the trend
	std::string trendText;		// the trend as written in the METAR, with its wind components (shown when the mouse is over the trend line)

	std::string wind;			// wind in the row above the large text as shown, e.g. "250<deg> 24G35KT"
	std::string qnh;			// QNH in the same row, e.g. "Q1019"
	int qnhTrend = 0;			// +1 = QNH rose, -1 = fell (small arrow before the QNH), 0 = none
	std::string atis;			// ATIS letter(s) from the data feed, e.g. "K" or "D:K A:L" (shown as "DEP K" above "ARR L")
	std::vector<std::string> rvrLines;		// RVR rows (expanded only)

	std::string noteBefore;		// note below the large text: normal, bold, normal
	std::string noteBold;
	std::string noteAfter;

	std::vector<std::string> windLines;		// wind components, one line per runway
	std::vector<bool> windWarn;				// true = line orange
	std::string detail;			// small grey line at the very bottom, e.g. "CEIL 1200 <dot> VIS 9999"

	WeatherBoxAlert alert;
};

class CWeatherBox
{
public:
	CWeatherBox();

	// Takes over the content (all entries) and the visibility from another box. Position, collapsed state and
	// selected airport stay unchanged. This way each radar screen has its own box with its own position
	// while the content is computed centrally in the plugin.
	void CopyContentFrom(const CWeatherBox& other);

	// Sets the entries (one per airport, in the order of the rows). There should be at least one.
	void SetEntries(const std::vector<WeatherBoxEntry>& entries);
	const std::vector<WeatherBoxEntry>& GetEntries() const { return m_Entries; }

	// Selects the airport shown in detail (no effect if the box has no entry for it). Without a valid selection
	// the first entry counts.
	void SelectAirport(const std::string& icao);

	// The airport shown in detail (empty if there is none).
	std::string GetSelectedIcao() const;

	// Stops the flashing of an airport: only its QNH, or state and QNH.
	void AcknowledgeAirport(const std::string& icao, bool qnhOnly);

	// true if the QNH of the airport shown in detail flashes and can be clicked (valid after the last Draw()).
	bool IsQnhAlert() const;

	// Click area of the QNH (right part of the wind/QNH row), valid after the last Draw().
	const RECT& GetQnhRect() const { return m_rcQnh; }

	// Areas of the large text (weather state) and of the trend line, valid after the last Draw(); empty if not visible.
	// They show the METAR or the trend when the mouse is over them.
	const RECT& GetStateRect() const { return m_rcState; }
	const RECT& GetTrendRect() const { return m_rcTrend; }

	// Draws a text (the METAR or the trend) in a small framed field below the box, or above it if there is no room below;
	// long texts are wrapped. "area" is the area in which it may lie. Call it after Draw().
	void DrawHoverText(HDC hDC, const RECT& area, const std::string& text) const;

	// METAR and trend text of the airport shown in detail (empty if there is none).
	std::string GetSelectedMetar() const;
	std::string GetMetar(const std::string& icao) const;		// METAR of any airport of the box
	std::string GetSelectedTrendText() const;

	// Click areas of the airports (rows when collapsed with several airports, tabs when expanded with several
	// airports), valid after the last Draw(). Empty with only one airport.
	struct AirportHit
	{
		RECT rc;
		std::string icao;
		// Collapsed list only: the row's QNH flashes and has its own click area (right part of the row), so that a click
		// there only acknowledges the QNH and does not open the detail view.
		bool qnhAlert = false;
		RECT rcQnh = { 0, 0, 0, 0 };
		// Collapsed list only: the letters of the ICAO code (the METAR is shown when the mouse is over them)
		RECT rcIcao = { 0, 0, 0, 0 };
	};
	const std::vector<AirportHit>& GetAirportHits() const { return m_Hits; }

	// Shows and hides the box alternately.
	void ToggleVisible() { m_bVisible = !m_bVisible; }
	bool IsVisible() const { return m_bVisible; }

	// Collapses the box (only header and wind/QNH row, or the airport rows, visible) or expands it again.
	void ToggleCollapsed() { m_bCollapsed = !m_bCollapsed; }
	void SetCollapsed(bool bCollapsed) { m_bCollapsed = bCollapsed; }
	bool IsCollapsed() const { return m_bCollapsed; }

	// Transparent background: only the header stays opaque, below it only the texts are drawn.
	void ToggleTransparent() { m_bTransparent = !m_bTransparent; }
	void SetTransparent(bool bTransparent) { m_bTransparent = bTransparent; }
	bool IsTransparent() const { return m_bTransparent; }

	// Sets the position (top left corner), e.g. when loading from the settings. It is limited to
	// the allowed area on the next draw.
	void SetPosition(int left, int top);

	// true if the position comes from the user (moved or loaded), not the start position.
	bool HasUserPosition() const { return m_bUserPlaced; }

	// Top left corner of the box.
	POINT GetPosition() const { POINT pt = { m_rc.left, m_rc.top }; return pt; }

	// Draws the box into the device context of EuroScope. "area" is the area in which
	// the box may lie. Returns false if the box is hidden (nothing drawn).
	bool Draw(HDC hDC, const RECT& area);

	// Current position (pixels in the radar screen), valid after the last Draw().
	const RECT& GetRect() const { return m_rc; }

	// Click area of the collapse/expand arrow (top right), valid after the last Draw().
	const RECT& GetToggleRect() const { return m_rcToggle; }

	// Click area of the transparency symbol (left of the arrow), valid after the last Draw().
	const RECT& GetTransparencyRect() const { return m_rcTransparency; }

	// Area at which the box can be moved, valid after the last Draw(): the whole box, or only the header with a
	// transparent background (so that whatever is visible behind the box can be clicked).
	const RECT& GetDragRect() const { return m_bTransparent ? m_rcHeader : m_rc; }

	// Sets the top left corner to that of newPos (the size stays) and limits it to "area".
	void MoveTo(const RECT& newPos, const RECT& area);

private:
	// Measures how light the radar screen behind the box is (below the header) and sets m_bLightBackground.
	void MeasureBackground(HDC hDC);

	void Clamp(const RECT& area);

	// Index of the airport shown in detail (0 if the selection is not valid)
	size_t SelectedIndex() const;

	bool        m_bVisible;
	bool        m_bCollapsed;	// true: only header and wind/QNH row (or the airport rows) are visible
	bool        m_bTransparent;	// true: no background below the header
	bool        m_bLightBackground;	// transparent: the radar screen behind the box is light (measured at every Draw())
	bool        m_bPlaced;		// false until the start position has been set
	bool        m_bUserPlaced;	// true as soon as the position has been moved or loaded
	RECT        m_rc;
	RECT        m_rcHeader;		// header (with the row of tabs, if it is separate)
	RECT        m_rcToggle;		// click area of the arrow
	RECT        m_rcTransparency;	// click area of the transparency symbol
	RECT        m_rcQnh;		// click area of the QNH
	RECT        m_rcState;		// area of the large text (only the letters themselves)
	RECT        m_rcTrend;		// area of the trend line (only the letters themselves)

	std::vector<WeatherBoxEntry> m_Entries;
	std::string m_sSelected;	// ICAO of the airport shown in detail (own for each radar screen)
	std::vector<AirportHit> m_Hits;
};
