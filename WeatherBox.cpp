// WeatherBox.cpp: Small info box for the WeatherReader plugin (see WeatherBox.h)

#include "pch.h"
#include "WeatherBox.h"
#include "DisplayLogic.h"		// SplitAtisLabel

namespace
{
	// Layout in pixels at 96 dpi (adapted to the screen scaling)
	const int STATION_HEIGHT   = 28;	// top area with the station
	const int STATION_FONT     = 15;	// font height of the header
	const int SIDE_PADDING     = 8;		// minimum distance of note and value line to the edge
	const int TOGGLE_WIDTH     = 24;	// width of the click area for the collapse/expand arrow
	const int TRANSPARENCY_WIDTH = 24;	// width of the click area for the transparency symbol
	const int TRANSPARENCY_CELL  = 5;	// the symbol is a chequerboard of 2 x 2 cells of this size
	const int ARROW_SIZE       = 5;		// half the size of the arrow
	const int START_MARGIN_RIGHT = 24;	// start position: distance to the right edge
	const int START_MARGIN_TOP   = 24;	// start position: distance to the top edge

	// Flashing: how long the coloured area is on or off (ES redraws about once per second)
	const ULONGLONG FLASH_HALF_PERIOD_MS = 1000;

	// Note next to the large text (e.g. "RRS possible")
	const int NOTE_FONT        = 12;

	// Trend line next to the large text (e.g. "TREND IMC"), above the note
	const int TREND_FONT       = 13;

	// Text shown when the mouse is over the large text or the trend line
	const int HOVER_FONT       = 14;
	const int HOVER_PADDING    = 7;
	const int HOVER_GAP        = 4;		// distance to the box
	const int HOVER_MAX_WIDTH  = 460;	// longer texts are wrapped

	// Wind lines (one per runway) below the note
	const int WIND_LINE_HEIGHT = 16;
	const int WIND_FONT        = 12;

	// Line with the evaluated values at the very bottom (e.g. "CEIL 1200 VIS 9999")
	const int DETAIL_HEIGHT    = 16;
	const int DETAIL_FONT      = 11;

	// Row with wind group and QNH above the large text (bold)
	const int INFO_HEIGHT      = 24;
	const int INFO_FONT        = 15;
	const int ATIS_FONT        = 19;	// combined ATIS letter in the header
	const COLORREF ATIS_COLOUR = RGB(120, 190, 255);

	// Separate departure and arrival ATIS: "DEP J" above "ARR E"; slightly larger if only one of them is online
	const int ATIS_STACK_FONT   = 11;
	const int ATIS_STACK_HEIGHT = 12;	// height of one of the two lines
	const int ATIS_ONE_FONT     = 13;
	const int ATIS_CAPTION_GAP  = 4;	// gap between "DEP"/"ARR" and the letter

	// RVR rows below the wind/QNH row (bold, only when expanded)
	const int RVR_LINE_HEIGHT  = 20;
	const int RVR_FONT         = 14;
	const int INFO_GAP         = 14;	// minimum gap between wind group and QNH
	const int CONTENT_GAP      = 30;	// gap between left and right part of these rows if the box is wide enough
	const int CONTENT_MIN_WIDTH = 170;	// the rows wind/QNH and state/trend are at least this wide (if there is room)
	const int INFO_FLASH_PAD   = 4;		// padding of the inverted QNH area around the text

	// Several airports: rows (collapsed) and tabs (expanded)
	const int ROW_HEIGHT       = 26;	// one airport row when collapsed
	const int ROW_GAP          = 12;	// gap between the columns ICAO, wind and QNH of a row
	const int TAB_HEIGHT       = 28;	// row of tabs below the header when expanded (more than MAX_HEADER_TABS)
	const size_t MAX_HEADER_TABS = 3;	// up to this number of airports the tabs are in the header itself
	const int TAB_PAD          = 10;	// space left and right of the ICAO code in a tab
	const COLORREF ROW_SELECTED_BACK = RGB(48, 48, 48);

	// The state flash of the airport shown in detail stops by itself after this time (the one of the other
	// airports lasts until it is clicked)
	const ULONGLONG FLASH_SELECTED_MS = 10000;

	// Row with the large text (e.g. "VMC") and, to the right of it, trend and note.
	// BOX_WIDTH is the minimum width; if the header, note or value line is wider, the box grows.
	const int BOX_WIDTH        = 140;
	const int STATE_HEIGHT     = 38;
	const int STATE_LINE_HEIGHT = 16;	// trend and note
	const int STATE_GAP        = 14;	// minimum gap between the large text and trend/note
	const int LARGE_FONT       = 30;

	int ScaleDpi(int value, int dpi)
	{
		return MulDiv(value, dpi, 96);
	}

	HFONT CreateBoxFont(int height, int weight)
	{
		return CreateFontA(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
			DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
			DEFAULT_PITCH | FF_SWISS, "Segoe UI");
	}

	// Converts a UTF-8 text (all texts of the box) to UTF-16 for the Unicode GDI functions. The Unicode
	// functions are used on purpose: the ANSI ones depend on the code page of the system, which
	// would turn characters such as the middle dot into question marks on some systems.
	std::wstring ToWide(const std::string& utf8)
	{
		if (utf8.empty())
			return std::wstring();

		int length = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), nullptr, 0);
		std::wstring wide(length > 0 ? length : 0, L'\0');
		if (length > 0)
			MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), &wide[0], length);
		return wide;
	}

	// Width of text in pixels when drawn with the font hFont.
	int MeasureText(HDC hDC, const std::string& text, HFONT hFont)
	{
		if (text.empty())
			return 0;

		std::wstring wide = ToWide(text);
		HGDIOBJ hOldFont = SelectObject(hDC, hFont);
		SIZE size = { 0, 0 };
		GetTextExtentPoint32W(hDC, wide.c_str(), (int)wide.size(), &size);
		SelectObject(hDC, hOldFont);
		return size.cx;
	}

	// Is the state flash of an airport in its "on" phase? capSelected: the airport is shown in detail, so the flash
	// ends after FLASH_SELECTED_MS at the latest.
	bool StateFlashOn(const WeatherBoxAlert& alert, ULONGLONG now, bool capSelected)
	{
		ULONGLONG end = alert.flashEnd;
		if (capSelected && end != 0 && alert.flashStart + FLASH_SELECTED_MS < end)
			end = alert.flashStart + FLASH_SELECTED_MS;
		return now < end && now >= alert.flashStart && (((now - alert.flashStart) / FLASH_HALF_PERIOD_MS) % 2 == 0);
	}

	// Is the QNH flash of an airport in its "on" phase?
	bool QnhFlashOn(const WeatherBoxAlert& alert, ULONGLONG now)
	{
		return alert.qnhAlert && now >= alert.qnhFlashStart && (((now - alert.qnhFlashStart) / FLASH_HALF_PERIOD_MS) % 2 == 0);
	}

	// With a transparent background the texts get a thin dark outline, so that they stay readable on any background.
	// Set by Draw() for the part below the header.
	bool g_TextOutline = false;

	// In addition: the background is light. White and grey texts are then drawn dark with a light outline (a dark outline
	// would fill small letters), and so are coloured texts, in a darker shade. Only the large weather state
	// keeps its colour and the dark outline.
	bool g_LightBackground = false;

	// Average brightness (0-255) of the background above/below which it counts as light/dark. In between the previous
	// result stays, so that the colours do not flicker.
	const int LIGHT_BACKGROUND_FROM = 140;
	const int DARK_BACKGROUND_TO    = 110;

	const int LARGE_FONT_FROM = 20;		// texts from this size on keep their colour (see g_LightBackground)

	bool IsNeutral(COLORREF colour)
	{
		int r = GetRValue(colour), g = GetGValue(colour), b = GetBValue(colour);
		return max(r, max(g, b)) - min(r, min(g, b)) < 30;
	}

	// The colour in which a text or symbol is drawn on a light background.
	COLORREF ColourOnLight(COLORREF colour)
	{
		if (IsNeutral(colour))
			return (GetRValue(colour) > 200) ? RGB(15, 15, 15) : RGB(50, 50, 50);
		// Yellow and orange must stay distinguishable (IMC with and without RRS)
		if (GetRValue(colour) > 200 && GetGValue(colour) > 170)
			return RGB(155, 120, 0);		// yellow
		if (GetRValue(colour) > 200 && GetGValue(colour) > 100)
			return RGB(205, 85, 0);			// orange
		if (GetRValue(colour) > 200)
			return RGB(195, 25, 25);		// red
		return RGB(GetRValue(colour) * 6 / 10, GetGValue(colour) * 6 / 10, GetBValue(colour) * 6 / 10);
	}

	// Draws text with the font hFont in rc (the previously selected font is restored).
	void DrawBoxText(HDC hDC, const std::string& text, RECT rc, HFONT hFont, COLORREF colour, UINT format)
	{
		std::wstring wide = ToWide(text);
		HGDIOBJ hOldFont = SelectObject(hDC, hFont);

		if (g_TextOutline)
		{
			COLORREF outline = RGB(0, 0, 0);
			if (g_LightBackground)
			{
				LOGFONTW font = {};
				GetObjectW(hFont, sizeof(font), &font);
				bool isLarge = abs(font.lfHeight) >= ScaleDpi(LARGE_FONT_FROM, GetDeviceCaps(hDC, LOGPIXELSY));
				if (!isLarge || IsNeutral(colour))
				{
					colour = ColourOnLight(colour);
					outline = RGB(235, 235, 235);
				}
			}

			SetTextColor(hDC, outline);
			for (int dy = -1; dy <= 1; dy++)
			{
				for (int dx = -1; dx <= 1; dx++)
				{
					RECT rcOutline = rc;
					OffsetRect(&rcOutline, dx, dy);
					if (dx != 0 || dy != 0)
						DrawTextW(hDC, wide.c_str(), -1, &rcOutline, format | DT_NOPREFIX | DT_NOCLIP);
				}
			}
		}

		SetTextColor(hDC, colour);
		DrawTextW(hDC, wide.c_str(), -1, &rc, format | DT_NOPREFIX);

		SelectObject(hDC, hOldFont);
	}

	// The area that a line of capital letters really covers if it starts at left and is drawn vertically centred
	// (DT_VCENTER) between top and bottom, with a margin of two pixels.
	RECT LetterRect(HDC hDC, const std::string& text, HFONT hFont, int left, int top, int bottom)
	{
		TEXTMETRICW tm = {};
		HGDIOBJ hOldFont = SelectObject(hDC, hFont);
		GetTextMetricsW(hDC, &tm);
		SelectObject(hDC, hOldFont);

		int baseline = (top + bottom - tm.tmHeight) / 2 + tm.tmAscent;
		int capitals = MulDiv(tm.tmHeight - tm.tmInternalLeading, 72, 100);
		RECT rc = { left - 2, baseline - capitals - 2, left + MeasureText(hDC, text, hFont) + 2, baseline + 2 };
		return rc;
	}

	// Text of the tab of an airport: the ICAO code, with the asterisk of the test mode ("EDDF*").
	std::string TabText(const WeatherBoxEntry& e)
	{
		std::string text = e.station.substr(0, e.station.find(' '));
		return text.empty() ? e.icao : text;
	}

	// The METAR time in the station label ("EDDF <dot> 1420z" -> "1420z"), empty if there is none.
	std::string HeaderTime(const WeatherBoxEntry& e)
	{
		size_t pos = e.station.rfind(' ');
		return (pos == std::string::npos) ? std::string() : e.station.substr(pos + 1);
	}

	int NoteWidth(HDC hDC, const WeatherBoxEntry& e, HFONT hFont, HFONT hBoldFont)
	{
		return MeasureText(hDC, e.noteBefore, hFont) + MeasureText(hDC, e.noteBold, hBoldFont) +
			MeasureText(hDC, e.noteAfter, hFont);
	}

	// Draws the ATIS letter(s) of an airport left-aligned and vertically centred in rc and returns the width: a combined
	// letter in hCombinedFont, separate letters as "DEP J" above "ARR E" (letters below each other), a single departure
	// or arrival letter as "DEP J" or "ARR E". With draw = false only the width is determined.
	int AtisBlock(HDC hDC, const std::string& label, const RECT& rc, HFONT hCombinedFont, COLORREF captionColour,
		COLORREF letterColour, int dpi, bool draw)
	{
		std::vector<AtisLine> lines = SplitAtisLabel(label);
		if (lines.empty())
			return 0;

		const UINT format = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP;
		if (lines.size() == 1 && lines[0].caption.empty())
		{
			if (draw)
				DrawBoxText(hDC, lines[0].letter, rc, hCombinedFont, letterColour, format);
			return MeasureText(hDC, lines[0].letter, hCombinedFont);
		}

		int fontHeight = ScaleDpi(lines.size() > 1 ? ATIS_STACK_FONT : ATIS_ONE_FONT, dpi);
		HFONT hCaptionFont = CreateBoxFont(fontHeight, FW_NORMAL);
		HFONT hLetterFont = CreateBoxFont(fontHeight, FW_BOLD);

		int captionWidth = 0;
		int letterWidth = 0;
		for (size_t i = 0; i < lines.size(); i++)
		{
			captionWidth = max(captionWidth, MeasureText(hDC, lines[i].caption, hCaptionFont));
			letterWidth = max(letterWidth, MeasureText(hDC, lines[i].letter, hLetterFont));
		}
		int letterLeft = captionWidth + ScaleDpi(ATIS_CAPTION_GAP, dpi);

		if (draw)
		{
			int lineHeight = ScaleDpi(ATIS_STACK_HEIGHT, dpi);
			int top = (rc.top + rc.bottom - (int)lines.size() * lineHeight) / 2;
			for (size_t i = 0; i < lines.size(); i++)
			{
				RECT rcLine = { rc.left, top + (int)i * lineHeight, rc.right, top + ((int)i + 1) * lineHeight };
				DrawBoxText(hDC, lines[i].caption, rcLine, hCaptionFont, captionColour, format);
				rcLine.left += letterLeft;
				DrawBoxText(hDC, lines[i].letter, rcLine, hLetterFont, letterColour, format);
			}
		}

		DeleteObject(hCaptionFont);
		DeleteObject(hLetterFont);
		return letterLeft + letterWidth;
	}

	int AtisBlockWidth(HDC hDC, const std::string& label, HFONT hCombinedFont, int dpi)
	{
		RECT rc = { 0, 0, 0, 0 };
		return AtisBlock(hDC, label, rc, hCombinedFont, 0, 0, dpi, false);
	}

	// Trend arrow before the QNH: a thin vertical line with an open "roof" (like a "v" or a "^") at its tip.
	// It is built from small filled rectangles (one pixel row at a time), not with GDI lines and not as a text
	// character: this way it is exactly symmetrical, whatever the DPI, and looks the same on every system.
	// Dimensions in pixels: thickness of the strokes, reach of the roof (to each side and in height), height of
	// the shaft.
	int ArrowThickness(int dpi)
	{
		int thickness = ScaleDpi(2, dpi);
		return thickness < 2 ? 2 : thickness;
	}
	int ArrowRoof(int dpi) { return ScaleDpi(4, dpi); }
	int ArrowHeight(int dpi) { return ScaleDpi(11, dpi); }

	// Width of the arrow itself and including the gap to the QNH text.
	int ArrowBodyWidth(int dpi) { return 2 * ArrowRoof(dpi) + ArrowThickness(dpi); }
	int TrendArrowWidth(int dpi)
	{
		return ArrowBodyWidth(dpi) + ScaleDpi(4, dpi);
	}

	// Width of the QNH with its trend arrow (if any).
	int QnhBlockWidth(HDC hDC, const WeatherBoxEntry& e, HFONT hFont, int dpi)
	{
		int width = MeasureText(hDC, e.qnh, hFont);
		if (!e.qnh.empty() && e.qnhTrend != 0)
			width += TrendArrowWidth(dpi);
		return width;
	}

	// Draws the QNH right-aligned in rc, with the trend arrow before it, vertically centred.
	void DrawQnh(HDC hDC, const RECT& rc, const WeatherBoxEntry& e, HFONT hFont, COLORREF colour, int dpi)
	{
		if (e.qnh.empty())
			return;

		DrawBoxText(hDC, e.qnh, rc, hFont, colour, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
		if (e.qnhTrend == 0)
			return;

		int textWidth = MeasureText(hDC, e.qnh, hFont);
		int thickness = ArrowThickness(dpi);
		int roof = ArrowRoof(dpi);
		int height = ArrowHeight(dpi);

		int bodyRight = rc.right - textWidth - ScaleDpi(4, dpi);		// right edge of the arrow (exclusive)
		int bodyLeft = bodyRight - ArrowBodyWidth(dpi);
		int shaftLeft = bodyLeft + roof;								// the shaft is exactly in the middle
		int top = (rc.top + rc.bottom - height) / 2;
		int bottom = top + height;										// exclusive

		if (g_TextOutline && g_LightBackground)
			colour = ColourOnLight(colour);
		HBRUSH hBrush = CreateSolidBrush(colour);

		// Shaft
		RECT rcShaft = { shaftLeft, top, shaftLeft + thickness, bottom };
		FillRect(hDC, &rcShaft, hBrush);

		// Roof: row by row, each row is as wide as the shaft and moves one pixel outwards per row, to the left
		// and to the right by the same amount (mirror images around the middle of the shaft). Up: tip at the top,
		// down: tip at the bottom.
		for (int i = 0; i <= roof; i++)
		{
			int y = (e.qnhTrend > 0) ? top + i : bottom - 1 - i;
			RECT rcLeft = { shaftLeft - i, y, shaftLeft - i + thickness, y + 1 };
			RECT rcRight = { shaftLeft + i, y, shaftLeft + i + thickness, y + 1 };
			FillRect(hDC, &rcLeft, hBrush);
			FillRect(hDC, &rcRight, hBrush);
		}

		DeleteObject(hBrush);
	}
}

CWeatherBox::CWeatherBox()
	: m_bVisible(true)
	, m_bCollapsed(false)
	, m_bTransparent(false)
	, m_bLightBackground(false)
	, m_bPlaced(false)
	, m_bUserPlaced(false)
	, m_rc()
	, m_rcHeader()
	, m_rcToggle()
	, m_rcTransparency()
	, m_rcQnh()
	, m_rcState()
	, m_rcTrend()
{
}

void CWeatherBox::SetEntries(const std::vector<WeatherBoxEntry>& entries)
{
	m_Entries = entries;
}

void CWeatherBox::CopyContentFrom(const CWeatherBox& other)
{
	m_bVisible = other.m_bVisible;
	m_Entries = other.m_Entries;
}

size_t CWeatherBox::SelectedIndex() const
{
	for (size_t i = 0; i < m_Entries.size(); i++)
		if (m_Entries[i].icao == m_sSelected)
			return i;
	return 0;
}

void CWeatherBox::SelectAirport(const std::string& icao)
{
	for (size_t i = 0; i < m_Entries.size(); i++)
	{
		if (m_Entries[i].icao == icao)
		{
			m_sSelected = icao;
			return;
		}
	}
}

std::string CWeatherBox::GetSelectedIcao() const
{
	if (m_Entries.empty())
		return std::string();
	return m_Entries[SelectedIndex()].icao;
}

void CWeatherBox::DrawHoverText(HDC hDC, const RECT& area, const std::string& text) const
{
	if (!m_bVisible || text.empty())
		return;

	int dpi = GetDeviceCaps(hDC, LOGPIXELSY);
	int padding = ScaleDpi(HOVER_PADDING, dpi);
	int gap = ScaleDpi(HOVER_GAP, dpi);
	int savedDC = SaveDC(hDC);
	HFONT hFont = CreateBoxFont(ScaleDpi(HOVER_FONT, dpi), FW_NORMAL);
	SelectObject(hDC, hFont);
	SetBkMode(hDC, TRANSPARENT);

	// Size of the wrapped text
	std::wstring wide = ToWide(text);
	RECT rcText = { 0, 0, ScaleDpi(HOVER_MAX_WIDTH, dpi), 0 };
	DrawTextW(hDC, wide.c_str(), -1, &rcText, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
	int width = rcText.right + 2 * padding;
	int height = rcText.bottom + 2 * padding;

	// Below the box and centred to it, but completely inside the area
	int left = (m_rc.left + m_rc.right - width) / 2;
	if (left + width > area.right)
		left = area.right - width;
	if (left < area.left)
		left = area.left;
	int top = m_rc.bottom + gap;
	if (top + height > area.bottom)
		top = m_rc.top - gap - height;
	RECT rc = { left, top, left + width, top + height };

	HBRUSH hBackBrush = CreateSolidBrush(RGB(48, 48, 48));
	FillRect(hDC, &rc, hBackBrush);
	DeleteObject(hBackBrush);
	HBRUSH hBorderBrush = CreateSolidBrush(RGB(130, 130, 130));
	FrameRect(hDC, &rc, hBorderBrush);
	DeleteObject(hBorderBrush);

	InflateRect(&rc, -padding, -padding);
	SetTextColor(hDC, RGB(235, 235, 235));
	DrawTextW(hDC, wide.c_str(), -1, &rc, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);

	RestoreDC(hDC, savedDC);
	DeleteObject(hFont);
}

std::string CWeatherBox::GetSelectedMetar() const
{
	return m_Entries.empty() ? std::string() : m_Entries[SelectedIndex()].metar;
}

std::string CWeatherBox::GetMetar(const std::string& icao) const
{
	for (size_t i = 0; i < m_Entries.size(); i++)
		if (m_Entries[i].icao == icao)
			return m_Entries[i].metar;
	return std::string();
}

std::string CWeatherBox::GetSelectedTrendText() const
{
	return m_Entries.empty() ? std::string() : m_Entries[SelectedIndex()].trendText;
}

void CWeatherBox::AcknowledgeAirport(const std::string& icao, bool qnhOnly)
{
	for (size_t i = 0; i < m_Entries.size(); i++)
		if (m_Entries[i].icao == icao)
			m_Entries[i].alert.Acknowledge(qnhOnly);
}

bool CWeatherBox::IsQnhAlert() const
{
	if (m_Entries.empty() || IsRectEmpty(&m_rcQnh))
		return false;
	if (m_Entries.size() > 1 && m_bCollapsed)
		return false;		// the rows have their own click areas
	return m_Entries[SelectedIndex()].alert.qnhAlert;
}

void CWeatherBox::SetPosition(int left, int top)
{
	m_rc.left = left;
	m_rc.top = top;
	m_bPlaced = true;
	m_bUserPlaced = true;
}

void CWeatherBox::Clamp(const RECT& area)
{
	int width  = m_rc.right - m_rc.left;
	int height = m_rc.bottom - m_rc.top;

	// If the allowed area is smaller than the box, the top left corner takes precedence.
	if (m_rc.right > area.right)   { m_rc.right = area.right;   m_rc.left = m_rc.right - width; }
	if (m_rc.bottom > area.bottom) { m_rc.bottom = area.bottom; m_rc.top = m_rc.bottom - height; }
	if (m_rc.left < area.left)     { m_rc.left = area.left;     m_rc.right = m_rc.left + width; }
	if (m_rc.top < area.top)       { m_rc.top = area.top;       m_rc.bottom = m_rc.top + height; }
}

void CWeatherBox::MoveTo(const RECT& newPos, const RECT& area)
{
	int width  = m_rc.right - m_rc.left;
	int height = m_rc.bottom - m_rc.top;

	m_rc.left = newPos.left;
	m_rc.top = newPos.top;
	m_rc.right = m_rc.left + width;
	m_rc.bottom = m_rc.top + height;

	Clamp(area);
	m_bUserPlaced = true;
}

void CWeatherBox::MeasureBackground(HDC hDC)
{
	// A grid of points is enough, and fast enough for every refresh
	const int COLUMNS = 16;
	const int ROWS = 8;
	int top = m_rcHeader.bottom;
	int width = m_rc.right - m_rc.left;
	int height = m_rc.bottom - top;
	int sum = 0;
	int count = 0;
	for (int row = 0; row < ROWS; row++)
	{
		for (int column = 0; column < COLUMNS; column++)
		{
			COLORREF pixel = GetPixel(hDC, m_rc.left + (2 * column + 1) * width / (2 * COLUMNS),
				top + (2 * row + 1) * height / (2 * ROWS));
			if (pixel == CLR_INVALID)
				continue;
			sum += (GetRValue(pixel) * 30 + GetGValue(pixel) * 59 + GetBValue(pixel) * 11) / 100;
			count++;
		}
	}
	if (count == 0)
		return;

	int brightness = sum / count;
	if (brightness >= LIGHT_BACKGROUND_FROM)
		m_bLightBackground = true;
	else if (brightness <= DARK_BACKGROUND_TO)
		m_bLightBackground = false;
}

bool CWeatherBox::Draw(HDC hDC, const RECT& area)
{
	if (!m_bVisible)
		return false;

	// The entries to show; without any, a single empty entry (dash)
	std::vector<WeatherBoxEntry> placeholder;
	const std::vector<WeatherBoxEntry>* pList = &m_Entries;
	if (m_Entries.empty())
	{
		WeatherBoxEntry empty;
		empty.station = "-";
		empty.text = "-";
		empty.colour = RGB(170, 170, 170);
		placeholder.push_back(empty);
		pList = &placeholder;
	}
	const std::vector<WeatherBoxEntry>& list = *pList;

	const bool multi = list.size() > 1;
	const size_t sel = SelectedIndex();
	const WeatherBoxEntry& e = list[sel < list.size() ? sel : 0];
	const bool listMode = multi && m_bCollapsed;	// airport rows instead of the detail view

	int dpi = GetDeviceCaps(hDC, LOGPIXELSY);
	int stationHeight = ScaleDpi(STATION_HEIGHT, dpi);
	int sidePadding = ScaleDpi(SIDE_PADDING, dpi);
	int toggleWidth = ScaleDpi(TOGGLE_WIDTH, dpi);
	int arrowSize = ScaleDpi(ARROW_SIZE, dpi);
	int rowHeight = ScaleDpi(ROW_HEIGHT, dpi);
	int rowGap = ScaleDpi(ROW_GAP, dpi);
	int tabPad = ScaleDpi(TAB_PAD, dpi);

	int transparencyWidth = ScaleDpi(TRANSPARENCY_WIDTH, dpi);
	int symbolsWidth = toggleWidth + transparencyWidth;		// both symbols at the right of the header

	// Tabs (several airports, expanded): in the header itself, or in a row below it if there are too many of them;
	// everything below starts at bodyTop
	const bool headerTabs = multi && !m_bCollapsed && list.size() <= MAX_HEADER_TABS;
	int tabHeight = (multi && !m_bCollapsed && !headerTabs) ? ScaleDpi(TAB_HEIGHT, dpi) : 0;
	int bodyTop = stationHeight + tabHeight;

	// Flash phase: while flashing, the coloured area alternates between "on" and "off"
	ULONGLONG now = GetTickCount64();
	// The airport shown in detail always stops flashing by itself (also if the flash started while there were several
	// airports, where it lasts until it is clicked, and only this one is left).
	bool flashOn = StateFlashOn(e.alert, now, true);
	bool qnhFlashOn = QnhFlashOn(e.alert, now);
	SetRectEmpty(&m_rcQnh);		// set again below if there is a QNH
	SetRectEmpty(&m_rcState);	// set again below when expanded
	SetRectEmpty(&m_rcTrend);
	m_Hits.clear();
	bool flashHeader = flashOn && m_bCollapsed && !multi;	// when collapsed (one airport) the header flashes
	bool flashText = flashOn && !m_bCollapsed;				// when expanded the large text flashes

	// Note and value line only exist if they have text
	bool hasNote = !e.noteBefore.empty() || !e.noteBold.empty() || !e.noteAfter.empty();
	bool hasTrend = !e.trend.empty();
	int stateHeight = ScaleDpi(STATE_HEIGHT, dpi);

	bool hasDetail = !e.detail.empty();
	int detailHeight = hasDetail ? ScaleDpi(DETAIL_HEIGHT, dpi) : 0;

	bool hasInfo = !e.wind.empty() || !e.qnh.empty();
	int infoHeight = hasInfo ? ScaleDpi(INFO_HEIGHT, dpi) : 0;

	// The RVR rows only exist when expanded; the width is reserved in any case (see below)
	int rvrLineHeight = ScaleDpi(RVR_LINE_HEIGHT, dpi);
	int rvrHeight = m_bCollapsed ? 0 : (int)e.rvrLines.size() * rvrLineHeight;

	int windLineHeight = ScaleDpi(WIND_LINE_HEIGHT, dpi);
	int windHeight = (int)e.windLines.size() * windLineHeight;

	// Save the state of the EuroScope device context and restore it at the end
	int savedDC = SaveDC(hDC);

	HFONT hStationFont = CreateBoxFont(ScaleDpi(STATION_FONT, dpi), FW_NORMAL);
	HFONT hTextFont = CreateBoxFont(ScaleDpi(LARGE_FONT, dpi), FW_BOLD);
	HFONT hNoteFont = CreateBoxFont(ScaleDpi(NOTE_FONT, dpi), FW_NORMAL);
	HFONT hNoteBoldFont = CreateBoxFont(ScaleDpi(NOTE_FONT, dpi), FW_BOLD);
	HFONT hDetailFont = CreateBoxFont(ScaleDpi(DETAIL_FONT, dpi), FW_NORMAL);
	HFONT hWindFont = CreateBoxFont(ScaleDpi(WIND_FONT, dpi), FW_NORMAL);
	HFONT hInfoFont = CreateBoxFont(ScaleDpi(INFO_FONT, dpi), FW_BOLD);
	HFONT hAtisFont = CreateBoxFont(ScaleDpi(ATIS_FONT, dpi), FW_BOLD);
	HFONT hRvrFont = CreateBoxFont(ScaleDpi(RVR_FONT, dpi), FW_BOLD);
	HFONT hTrendFont = CreateBoxFont(ScaleDpi(TREND_FONT, dpi), FW_BOLD);

	// Determine the size of the box: at least BOX_WIDTH, wider if needed. The width is the widest of ALL airports,
	// so that the box keeps its width when another airport is selected (the collapsed list of several airports is
	// compact, see below). The header is
	// centred if there is enough room between the ATIS letter on the left and the symbols on the right.
	int width = ScaleDpi(BOX_WIDTH, dpi);
	int icaoColumn = 0;		// width of the ICAO column of the rows
	int atisColumn = 0;		// width of the ATIS column of the rows (0 if no airport has an ATIS letter)
	int tabsWidth = 0;		// width of all tabs together
	int contentWidth = ScaleDpi(CONTENT_MIN_WIDTH, dpi);	// width of the rows wind/QNH and state/trend (widest of all airports)
	int headerAtisWidth = 0;	// room for the ATIS letter in the header (widest of all airports)
	int headerTimeWidth = 0;	// room for the METAR time in the header with tabs (widest of all airports)
	for (size_t i = 0; i < list.size(); i++)
	{
		const WeatherBoxEntry& x = list[i];

		int atisWidth = x.atis.empty() ? 0 : AtisBlockWidth(hDC, x.atis, hAtisFont, dpi) + 2 * sidePadding;
		if (atisWidth > headerAtisWidth)
			headerAtisWidth = atisWidth;
		int timeWidth = MeasureText(hDC, HeaderTime(x), hStationFont);
		if (timeWidth > headerTimeWidth)
			headerTimeWidth = timeWidth;
		int headerWidth = 0;
		if (!headerTabs)
			headerWidth = (atisWidth > sidePadding ? atisWidth : sidePadding) + MeasureText(hDC, "WX " + x.station, hStationFont) + symbolsWidth;
		int sideWidth = NoteWidth(hDC, x, hNoteFont, hNoteBoldFont);		// trend and note, next to the large text
		int trendWidth = MeasureText(hDC, x.trend, hTrendFont);
		if (trendWidth > sideWidth)
			sideWidth = trendWidth;
		int stateWidth = MeasureText(hDC, x.text, hTextFont) + 2 * sidePadding;
		if (sideWidth > 0)
			stateWidth += ScaleDpi(STATE_GAP, dpi) + sideWidth;
		int detailWidth = MeasureText(hDC, x.detail, hDetailFont) + 2 * sidePadding;
		int infoWidth = MeasureText(hDC, x.wind, hInfoFont) + QnhBlockWidth(hDC, x, hInfoFont, dpi) + 2 * sidePadding;
		if (!x.wind.empty() && !x.qnh.empty())
			infoWidth += ScaleDpi(INFO_GAP, dpi);

		// Desired width of these two rows: both parts with a comfortable gap; room for the QNH trend arrow is always
		// included, so that nothing moves when it appears
		int contentGap = ScaleDpi(CONTENT_GAP, dpi);
		int infoContent = MeasureText(hDC, x.wind, hInfoFont) + contentGap + MeasureText(hDC, x.qnh, hInfoFont) + TrendArrowWidth(dpi);
		int stateContent = MeasureText(hDC, x.text, hTextFont) + contentGap + sideWidth;
		if (infoContent > contentWidth)   contentWidth = infoContent;
		if (stateContent > contentWidth)  contentWidth = stateContent;

		if (headerWidth > width)  width = headerWidth;
		if (stateWidth > width)   width = stateWidth;
		if (detailWidth > width)  width = detailWidth;
		if (infoWidth > width)    width = infoWidth;
		for (size_t j = 0; j < x.rvrLines.size(); j++)
		{
			int lineWidth = MeasureText(hDC, x.rvrLines[j], hRvrFont) + 2 * sidePadding;
			if (lineWidth > width)
				width = lineWidth;
		}
		for (size_t j = 0; j < x.windLines.size(); j++)
		{
			int lineWidth = MeasureText(hDC, x.windLines[j], hWindFont) + 2 * sidePadding;
			if (lineWidth > width)
				width = lineWidth;
		}

		if (multi)
		{
			int icaoWidth = MeasureText(hDC, x.icao, hInfoFont);
			if (icaoWidth > icaoColumn)
				icaoColumn = icaoWidth;
			int atisWidth = AtisBlockWidth(hDC, x.atis, hInfoFont, dpi);
			if (atisWidth > atisColumn)
				atisColumn = atisWidth;
			tabsWidth += MeasureText(hDC, TabText(x), hInfoFont) + 2 * tabPad;
		}
	}
	if (multi)
	{
		// Rows: ATIS letter, ICAO column, wind group and QNH side by side; tabs side by side
		if (atisColumn > 0)
			atisColumn += rowGap / 2;		// small gap between the ATIS letter and the ICAO code
		for (size_t i = 0; i < list.size(); i++)
		{
			const WeatherBoxEntry& x = list[i];
			int rowWidth = atisColumn + icaoColumn + rowGap + MeasureText(hDC, x.wind, hInfoFont) + rowGap +
				QnhBlockWidth(hDC, x, hInfoFont, dpi) + 2 * sidePadding;
			if (rowWidth > width)
				width = rowWidth;
		}
		int tabRowWidth = tabsWidth + 2 * sidePadding;
		if (headerTabs)
			tabRowWidth = sidePadding + headerAtisWidth + tabsWidth + sidePadding + headerTimeWidth + symbolsWidth;
		if (tabRowWidth > width)
			width = tabRowWidth;

		// Collapsed list: compact, only as wide as the header and the rows need (wind and QNH close together)
		if (listMode)
		{
			int windColumn = 0;
			int qnhColumn = 0;
			for (size_t i = 0; i < list.size(); i++)
			{
				int windWidth = MeasureText(hDC, list[i].wind, hInfoFont);
				int qnhWidth = QnhBlockWidth(hDC, list[i], hInfoFont, dpi);
				if (windWidth > windColumn)  windColumn = windWidth;
				if (qnhWidth > qnhColumn)    qnhColumn = qnhWidth;
			}
			int rowsWidth = atisColumn + icaoColumn + rowGap + windColumn + rowGap + qnhColumn + 2 * sidePadding;
			int headerWidth = MeasureText(hDC, "WX", hStationFont) + 2 * symbolsWidth;
			width = (rowsWidth > headerWidth) ? rowsWidth : headerWidth;
		}
	}

	// The rows wind/QNH and state/trend are centred in a wide box instead of sticking to its edges
	int contentPadding = (width - contentWidth) / 2;
	if (contentPadding < sidePadding)
		contentPadding = sidePadding;

	int height = stationHeight + tabHeight + infoHeight + rvrHeight + stateHeight + windHeight + detailHeight + ScaleDpi(2, dpi);

	// When collapsed only the header and the wind/QNH row (one airport) or the airport rows (several) are visible
	if (listMode)
		height = stationHeight + (int)list.size() * rowHeight + ScaleDpi(2, dpi);
	else if (m_bCollapsed)
		height = stationHeight + infoHeight;

	// On the first draw: start position at the top right of the allowed area
	if (!m_bPlaced)
	{
		m_rc.left = area.right - width - ScaleDpi(START_MARGIN_RIGHT, dpi);
		m_rc.top = area.top + ScaleDpi(START_MARGIN_TOP, dpi);
		m_bPlaced = true;
	}

	m_rc.right = m_rc.left + width;
	m_rc.bottom = m_rc.top + height;
	Clamp(area);		// also makes the box visible again after the EuroScope window was made smaller

	m_rcHeader = m_rc;
	m_rcHeader.bottom = m_rc.top + bodyTop;

	// Background and frame: the whole box, or only the header with a transparent background
	const RECT& rcBack = m_bTransparent ? m_rcHeader : m_rc;
	if (m_bTransparent)
		MeasureBackground(hDC);
	g_LightBackground = m_bTransparent && m_bLightBackground;
	HBRUSH hBackBrush = CreateSolidBrush(RGB(30, 30, 30));
	FillRect(hDC, &rcBack, hBackBrush);
	DeleteObject(hBackBrush);

	HBRUSH hBorderBrush = CreateSolidBrush(RGB(100, 100, 100));
	FrameRect(hDC, &rcBack, hBorderBrush);
	DeleteObject(hBorderBrush);

	SetBkMode(hDC, TRANSPARENT);

	const COLORREF darkColour = RGB(30, 30, 30);
	const COLORREF infoColour = RGB(235, 235, 235);

	// Flashing QNH: inverted, i.e. a light area with dark text, or the other way round on a light background
	const COLORREF qnhFlashBack = g_LightBackground ? darkColour : infoColour;
	const COLORREF qnhFlashText = g_LightBackground ? infoColour : darkColour;

	// Top: header "WX <station>"; when the collapsed box flashes, on a coloured area
	// Only "WX <station>" is coloured like the weather state (so that the state can be seen when collapsed);
	// the rest of the header (time) and the arrow stay grey.
	COLORREF headerColour = RGB(170, 170, 170);
	COLORREF stationColour = e.colour;
	if (flashHeader)
	{
		RECT rcHeaderFill = { m_rc.left + 1, m_rc.top + 1, m_rc.right - 1, m_rc.top + stationHeight };
		HBRUSH hHeaderBrush = CreateSolidBrush(e.colour);
		FillRect(hDC, &rcHeaderFill, hHeaderBrush);
		DeleteObject(hHeaderBrush);
		headerColour = darkColour;
		stationColour = headerColour;
	}

	if (listMode)
	{
		// Several airports, collapsed: only "WX" in the header (the airports are in the rows below)
		RECT rcHeader = { m_rc.left, m_rc.top + 2, m_rc.right, m_rc.top + stationHeight };
		DrawBoxText(hDC, "WX", rcHeader, hStationFont, headerColour, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
	}
	else if (headerTabs)
	{
		// Several airports, expanded: the tabs (drawn below) take the place of the station; the METAR time is at the right
		RECT rcTime = { m_rc.left, m_rc.top + 2, m_rc.right - symbolsWidth, m_rc.top + stationHeight };
		DrawBoxText(hDC, HeaderTime(e), rcTime, hStationFont, headerColour, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
	}
	else
	{
		// The header is split at the first space of the station label ("EDDF" | " <dot> 1420z") and centred as a whole.
		size_t splitAt = e.station.find(' ');
		std::string headerColoured = "WX " + (splitAt == std::string::npos ? e.station : e.station.substr(0, splitAt));
		std::string headerGrey = (splitAt == std::string::npos) ? std::string() : e.station.substr(splitAt);
		int colouredWidth = MeasureText(hDC, headerColoured, hStationFont);
		int labelWidth = colouredWidth + MeasureText(hDC, headerGrey, hStationFont);
		int headerLeft = (m_rc.left + m_rc.right - labelWidth) / 2;
		if (headerLeft + labelWidth > m_rc.right - symbolsWidth)
			headerLeft = m_rc.right - symbolsWidth - labelWidth;
		if (!e.atis.empty())
		{
			// Never over the ATIS letters
			int atisRight = m_rc.left + AtisBlockWidth(hDC, e.atis, hAtisFont, dpi) + 2 * sidePadding;
			if (headerLeft < atisRight)
				headerLeft = atisRight;
		}

		RECT rcColoured = { headerLeft, m_rc.top + 2, m_rc.right, m_rc.top + stationHeight };
		DrawBoxText(hDC, headerColoured, rcColoured, hStationFont, stationColour, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
		RECT rcGrey = { headerLeft + colouredWidth, m_rc.top + 2, m_rc.right, m_rc.top + stationHeight };
		DrawBoxText(hDC, headerGrey, rcGrey, hStationFont, headerColour, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
	}

	// ATIS letter(s) at the top left (bold, light blue; dark while the collapsed box flashes)
	if (!listMode && !e.atis.empty())
	{
		RECT rcAtis = { m_rc.left + sidePadding, m_rc.top + 1, m_rc.right, m_rc.top + stationHeight };
		AtisBlock(hDC, e.atis, rcAtis, hAtisFont, headerColour, flashHeader ? headerColour : ATIS_COLOUR, dpi, true);
	}

	// Arrow at the top right for collapsing/expanding: down = expanded, right = collapsed
	m_rcToggle.left = m_rc.right - toggleWidth;
	m_rcToggle.right = m_rc.right;
	m_rcToggle.top = m_rc.top;
	m_rcToggle.bottom = m_rc.top + stationHeight;

	int cx = (m_rcToggle.left + m_rcToggle.right) / 2;
	int cy = (m_rcToggle.top + m_rcToggle.bottom) / 2;
	POINT arrow[3];
	if (m_bCollapsed)
	{
		arrow[0].x = cx - arrowSize / 2;	arrow[0].y = cy - arrowSize;
		arrow[1].x = cx - arrowSize / 2;	arrow[1].y = cy + arrowSize;
		arrow[2].x = cx + arrowSize;		arrow[2].y = cy;
	}
	else
	{
		arrow[0].x = cx - arrowSize;		arrow[0].y = cy - arrowSize / 2;
		arrow[1].x = cx + arrowSize;		arrow[1].y = cy - arrowSize / 2;
		arrow[2].x = cx;					arrow[2].y = cy + arrowSize;
	}
	HBRUSH hArrowBrush = CreateSolidBrush(headerColour);
	SelectObject(hDC, hArrowBrush);
	SelectObject(hDC, GetStockObject(NULL_PEN));
	Polygon(hDC, arrow, 3);
	SelectObject(hDC, GetStockObject(WHITE_BRUSH));		// release the brush so that it can be deleted
	DeleteObject(hArrowBrush);

	// Transparency symbol to the left of the arrow: a small chequerboard, brighter while the background is transparent
	m_rcTransparency = m_rcToggle;
	m_rcTransparency.right = m_rcToggle.left;
	m_rcTransparency.left = m_rcTransparency.right - transparencyWidth;
	{
		int cell = ScaleDpi(TRANSPARENCY_CELL, dpi);
		int left = m_rcTransparency.right - 2 * cell - ScaleDpi(4, dpi);
		int top = cy - cell;
		RECT rcSymbol = { left - 1, top - 1, left + 2 * cell + 1, top + 2 * cell + 1 };
		RECT rcCell1 = { left, top, left + cell, top + cell };
		RECT rcCell2 = { left + cell, top + cell, left + 2 * cell, top + 2 * cell };
		HBRUSH hSymbolBrush = CreateSolidBrush((m_bTransparent && !flashHeader) ? infoColour : headerColour);
		FrameRect(hDC, &rcSymbol, hSymbolBrush);
		FillRect(hDC, &rcCell1, hSymbolBrush);
		FillRect(hDC, &rcCell2, hSymbolBrush);
		DeleteObject(hSymbolBrush);
	}

	int pad = ScaleDpi(INFO_FLASH_PAD, dpi);

	if (listMode)
	{
		// Several airports, collapsed: one row per airport with ATIS letter, ICAO (state colour), wind group and QNH.
		// A row whose state has changed is filled with the state colour until it is clicked; a changed QNH
		// flashes inverted as in the single view. With a transparent background the selected row is not highlighted.
		for (size_t i = 0; i < list.size(); i++)
		{
			const WeatherBoxEntry& x = list[i];
			int top = m_rc.top + stationHeight + (int)i * rowHeight;
			RECT rcRow = { m_rc.left + 1, top, m_rc.right - 1, top + rowHeight };

			bool rowFlash = StateFlashOn(x.alert, now, false);
			bool rowQnhFlash = QnhFlashOn(x.alert, now);

			g_TextOutline = m_bTransparent && !rowFlash;
			if (rowFlash || (i == sel && !m_bTransparent))
			{
				HBRUSH hRowBrush = CreateSolidBrush(rowFlash ? x.colour : ROW_SELECTED_BACK);
				FillRect(hDC, &rcRow, hRowBrush);
				DeleteObject(hRowBrush);
			}

			RECT rcInfo = { m_rc.left + sidePadding, top, m_rc.right - sidePadding, top + rowHeight };

			// ATIS letter(s) before the ICAO code (light blue as in the header; dark on a flashing row)
			if (!x.atis.empty())
				AtisBlock(hDC, x.atis, rcInfo, hInfoFont, rowFlash ? darkColour : RGB(170, 170, 170),
					rowFlash ? darkColour : ATIS_COLOUR, dpi, true);

			RECT rcIcao = rcInfo;
			rcIcao.left += atisColumn;
			DrawBoxText(hDC, x.icao, rcIcao, hInfoFont, rowFlash ? darkColour : x.colour,
				DT_LEFT | DT_VCENTER | DT_SINGLELINE);

			RECT rcWind = rcInfo;
			rcWind.left += atisColumn + icaoColumn + rowGap;
			DrawBoxText(hDC, x.wind, rcWind, hInfoFont, rowFlash ? darkColour : infoColour,
				DT_LEFT | DT_VCENTER | DT_SINGLELINE);

			COLORREF qnhColour = rowFlash ? darkColour : infoColour;
			if (rowQnhFlash && !x.qnh.empty())
			{
				int qnhWidth = QnhBlockWidth(hDC, x, hInfoFont, dpi);
				RECT rcQnhFill = { rcInfo.right - qnhWidth - pad, top + ScaleDpi(2, dpi),
					rcInfo.right + pad, top + rowHeight - ScaleDpi(2, dpi) };
				HBRUSH hQnhBrush = CreateSolidBrush(rowFlash ? darkColour : qnhFlashBack);
				FillRect(hDC, &rcQnhFill, hQnhBrush);
				DeleteObject(hQnhBrush);
				qnhColour = rowFlash ? x.colour : qnhFlashText;
				g_TextOutline = false;
			}
			DrawQnh(hDC, rcInfo, x, hInfoFont, qnhColour, dpi);

			AirportHit hit;
			hit.rc.left = m_rc.left;
			hit.rc.right = m_rc.right;
			hit.rc.top = top;
			hit.rc.bottom = top + rowHeight;
			hit.icao = x.icao;
			hit.rcIcao = LetterRect(hDC, x.icao, hInfoFont, rcIcao.left, rcIcao.top, rcIcao.bottom);
			if (x.alert.qnhAlert && !x.qnh.empty())
			{
				hit.qnhAlert = true;
				hit.rcQnh.left = rcInfo.right - QnhBlockWidth(hDC, x, hInfoFont, dpi) - 2 * pad;
				hit.rcQnh.right = m_rc.right;
				hit.rcQnh.top = top;
				hit.rcQnh.bottom = top + rowHeight;
			}
			m_Hits.push_back(hit);
		}
	}
	else
	{
		if (tabHeight > 0 || headerTabs)
		{
			// Several airports, expanded: tabs with the ICAO codes, in the header or below it. The selected one has a
			// lighter background and a bar in its state colour; a changed airport (not the selected one) is filled
			// with its state colour (state changed) or inverted (QNH changed) until it is clicked.
			int tabTop = headerTabs ? m_rc.top : m_rc.top + stationHeight;
			int tabBottom = headerTabs ? m_rc.top + stationHeight - 1 : tabTop + tabHeight;
			int tabX = headerTabs ? m_rc.left + sidePadding + headerAtisWidth : (m_rc.left + m_rc.right - tabsWidth) / 2;
			for (size_t i = 0; i < list.size(); i++)
			{
				const WeatherBoxEntry& x = list[i];
				int tabWidth = MeasureText(hDC, TabText(x), hInfoFont) + 2 * tabPad;
				RECT rcTab = { tabX, tabTop + ScaleDpi(2, dpi), tabX + tabWidth, tabBottom };
				tabX += tabWidth;

				bool isSelected = (i == sel);
				bool tabFlash = !isSelected && StateFlashOn(x.alert, now, false);
				bool tabQnhFlash = !isSelected && QnhFlashOn(x.alert, now);

				COLORREF textColour = x.colour;
				if (tabFlash || tabQnhFlash || isSelected)
				{
					COLORREF back = tabFlash ? x.colour : (tabQnhFlash ? infoColour : ROW_SELECTED_BACK);
					HBRUSH hTabBrush = CreateSolidBrush(back);
					FillRect(hDC, &rcTab, hTabBrush);
					DeleteObject(hTabBrush);
					if (tabFlash || tabQnhFlash)
						textColour = darkColour;
				}
				if (isSelected)
				{
					RECT rcBar = { rcTab.left, rcTab.bottom - ScaleDpi(2, dpi), rcTab.right, rcTab.bottom };
					HBRUSH hBarBrush = CreateSolidBrush(x.colour);
					FillRect(hDC, &rcBar, hBarBrush);
					DeleteObject(hBarBrush);
				}
				DrawBoxText(hDC, TabText(x), rcTab, hInfoFont, textColour, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

				AirportHit hit;
				hit.rc = rcTab;
				hit.icao = x.icao;
				m_Hits.push_back(hit);
			}
		}

		if (hasInfo)
		{
			// Wind group (left) and QNH (right) in bold below the header, also when collapsed. A changed QNH flashes inverted until it is clicked.
			int infoTop = m_rc.top + bodyTop;
			g_TextOutline = m_bTransparent;
			RECT rcInfo = { m_rc.left + contentPadding, infoTop, m_rc.right - contentPadding, infoTop + infoHeight };

			DrawBoxText(hDC, e.wind, rcInfo, hInfoFont, infoColour, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

			int qnhWidth = QnhBlockWidth(hDC, e, hInfoFont, dpi);
			if (!e.qnh.empty())
			{
				// Click area to acknowledge a changed QNH: the QNH with some room around it
				m_rcQnh.left = rcInfo.right - qnhWidth - 2 * pad;
				m_rcQnh.right = rcInfo.right + 2 * pad;
				m_rcQnh.top = infoTop;
				m_rcQnh.bottom = infoTop + infoHeight;
			}

			COLORREF qnhColour = infoColour;
			if (qnhFlashOn && !e.qnh.empty())
			{
				RECT rcQnhFill = { rcInfo.right - qnhWidth - pad, infoTop + ScaleDpi(2, dpi),
					rcInfo.right + pad, infoTop + infoHeight - ScaleDpi(2, dpi) };
				HBRUSH hQnhBrush = CreateSolidBrush(qnhFlashBack);
				FillRect(hDC, &rcQnhFill, hQnhBrush);
				DeleteObject(hQnhBrush);
				qnhColour = qnhFlashText;
				g_TextOutline = false;
			}
			DrawQnh(hDC, rcInfo, e, hInfoFont, qnhColour, dpi);
		}
	}

	// Below: text (only when expanded)
	if (!m_bCollapsed)
	{
		g_TextOutline = m_bTransparent;

		// RVR rows directly below the wind/QNH row (bold, centred)
		for (size_t i = 0; i < e.rvrLines.size(); i++)
		{
			int top = m_rc.top + bodyTop + infoHeight + (int)i * rvrLineHeight;
			RECT rcRvr = { m_rc.left, top, m_rc.right, top + rvrLineHeight };
			DrawBoxText(hDC, e.rvrLines[i], rcRvr, hRvrFont, infoColour, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		}

		int textTop = m_rc.top + bodyTop + infoHeight + rvrHeight;
		int textBottom = textTop + stateHeight;
		COLORREF textColour = e.colour;
		COLORREF trendColour = e.trendColour;
		COLORREF noteColour = RGB(170, 170, 170);

		if (flashText)
		{
			// Flashing: coloured area (inside the frame) with dark text
			RECT rcFill = { m_rc.left + 1, textTop, m_rc.right - 1, textBottom };
			HBRUSH hFillBrush = CreateSolidBrush(e.colour);
			FillRect(hDC, &rcFill, hFillBrush);
			DeleteObject(hFillBrush);

			textColour = darkColour;
			trendColour = darkColour;
			noteColour = darkColour;
			g_TextOutline = false;
		}

		// The large text: at the left if there is a trend or a note next to it, otherwise centred
		int textLeft = m_rc.left + contentPadding;
		if (!hasTrend && !hasNote)
			textLeft = (m_rc.left + m_rc.right - MeasureText(hDC, e.text, hTextFont)) / 2;
		RECT rcText = { textLeft, textTop, m_rc.right, textBottom };
		DrawBoxText(hDC, e.text, rcText, hTextFont, textColour, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
		m_rcState = LetterRect(hDC, e.text, hTextFont, textLeft, textTop, textBottom);

		// Trend and below it the note, right-aligned and together vertically centred
		int lineHeight = ScaleDpi(STATE_LINE_HEIGHT, dpi);
		int lineTop = (textTop + textBottom - ((hasTrend ? 1 : 0) + (hasNote ? 1 : 0)) * lineHeight) / 2;
		if (hasTrend)
		{
			int left = m_rc.right - contentPadding - MeasureText(hDC, e.trend, hTrendFont);
			RECT rcTrend = { left, lineTop, m_rc.right, lineTop + lineHeight };
			DrawBoxText(hDC, e.trend, rcTrend, hTrendFont, trendColour, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
			m_rcTrend = LetterRect(hDC, e.trend, hTrendFont, left, rcTrend.top, rcTrend.bottom);
			lineTop += lineHeight;
		}
		if (hasNote)
		{
			// Three parts (normal, bold, normal) side by side
			const std::string* parts[3] = { &e.noteBefore, &e.noteBold, &e.noteAfter };
			HFONT fonts[3] = { hNoteFont, hNoteBoldFont, hNoteFont };
			int left = m_rc.right - contentPadding - NoteWidth(hDC, e, hNoteFont, hNoteBoldFont);
			for (int i = 0; i < 3; i++)
			{
				RECT rcPart = { left, lineTop, m_rc.right, lineTop + lineHeight };
				DrawBoxText(hDC, *parts[i], rcPart, fonts[i], noteColour, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
				left += MeasureText(hDC, *parts[i], fonts[i]);
			}
		}
		g_TextOutline = m_bTransparent;

		// Wind lines: one per runway, between note and value line
		for (size_t i = 0; i < e.windLines.size(); i++)
		{
			int top = m_rc.bottom - detailHeight - windHeight - 2 + (int)i * windLineHeight;
			RECT rcWind = { m_rc.left, top, m_rc.right, top + windLineHeight };
			bool warn = (i < e.windWarn.size()) && e.windWarn[i];
			DrawBoxText(hDC, e.windLines[i], rcWind, hWindFont, warn ? RGB(255, 140, 0) : RGB(170, 170, 170),
				DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		}

		if (hasDetail)
		{
			// At the very bottom: small line with the evaluated values
			RECT rcDetail = { m_rc.left, m_rc.bottom - detailHeight - 2, m_rc.right, m_rc.bottom - 2 };
			DrawBoxText(hDC, e.detail, rcDetail, hDetailFont, RGB(170, 170, 170),
				DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		}
	}

	g_TextOutline = false;
	g_LightBackground = false;
	RestoreDC(hDC, savedDC);	// afterwards the fonts are no longer selected and can be deleted
	DeleteObject(hStationFont);
	DeleteObject(hTextFont);
	DeleteObject(hNoteFont);
	DeleteObject(hNoteBoldFont);
	DeleteObject(hDetailFont);
	DeleteObject(hWindFont);
	DeleteObject(hInfoFont);
	DeleteObject(hAtisFont);
	DeleteObject(hRvrFont);
	DeleteObject(hTrendFont);
	return true;
}
