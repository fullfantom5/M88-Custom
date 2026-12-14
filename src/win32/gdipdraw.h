// ---------------------------------------------------------------------------
//	M88-Custom: what the windows drawn with GDI+ share (Debug panel, Disk browser, Display panel,
//	Overview, Memory & CPU, Quick buttons, Shortcuts, Sound meter): GDI+ itself, and small drawing
//	helpers. A window takes the helpers it uses with using-declarations, so its own variants of the
//	same names (other arguments) stay beside them
// ---------------------------------------------------------------------------

#pragma once

// GDI+ wants min and max as functions (headers.h makes them macros for old STL)
#undef min
#undef max
#include <algorithm>
namespace Gdiplus
{
	using std::min;
	using std::max;
}
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

#include "uitheme.h"

namespace GdipDraw
{
	using namespace Gdiplus;

	// a COLORREF with alpha a as a GDI+ colour
	inline Color C(COLORREF c, int a = 255)
	{
		return Color(BYTE(a), GetRValue(c), GetGValue(c), GetBValue(c));
	}

	using Theme::Mix;		// t/256 of the way from a to b

	// a rectangle with round corners of radius rad (square ones when it's under a quarter pixel)
	inline void RoundRect(GraphicsPath* p, const RectF& r, REAL rad)
	{
		rad = (std::min)(rad, (std::min)(r.Width, r.Height) / 2);
		REAL d = rad * 2;
		if (d <= 0.5f)
		{
			p->AddRectangle(r);
			return;
		}
		p->AddArc(r.X, r.Y, d, d, 180, 90);
		p->AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
		p->AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
		p->AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
		p->CloseFigure();
	}

	inline void FillRound(Graphics& g, const RectF& r, REAL rad, const Brush& b)
	{
		GraphicsPath p;
		RoundRect(&p, r, rad);
		g.FillPath(&b, &p);
	}

	inline void DrawRound(Graphics& g, const RectF& r, REAL rad, const Color& c, REAL width = 1)
	{
		GraphicsPath p;
		RoundRect(&p, r, rad);
		Pen pen(c, width);
		g.DrawPath(&pen, &p);
	}

	// text in the ANSI code page (Shift-JIS) to UTF-16
	inline void Wide(const char* s, WCHAR* w, int n)
	{
		MultiByteToWideChar(CP_ACP, 0, s, -1, w, n);
	}
}
