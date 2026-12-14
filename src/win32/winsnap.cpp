// ---------------------------------------------------------------------------
//	M88-Custom: floating windows snap to each other, to the main window and to the screen's edges
// ---------------------------------------------------------------------------
//	Windows' own Snap doesn't take tool windows, so a subclass of each floating window adjusts the
//	rectangle of WM_MOVING / WM_SIZING: an edge within a few pixels of another window's edge goes to
//	it, leaving the gap between windows side by side, or lines up with it exactly (top with top...),
//	or goes to the edge of the screen's work area. Edges are the visible frame (DWM's extended frame
//	bounds), not the window rectangle with its invisible resize border. Shift held: no snapping.
//
//	Follow: when the main window starts being dragged, the windows touching it (within the gap) and
//	those touching them are noted with the side they hang on, and each move or resize of the main
//	window moves them by the change of that side.

#include "headers.h"
#include <commctrl.h>
#include "winsnap.h"
#include "dpi.h"
#include <vector>

namespace Snap
{
	namespace
	{
		bool snapon = true, followon = false;
		int gap96 = 4;
		HWND mainwnd = 0;
		const int threshold96 = 10;

		enum Side { right, left, below, above };
		struct Follower { HWND hwnd; RECT start; Side side; };
		std::vector<Follower> followers;
		RECT mainstart;
		bool mainmoving = false;

		// The visible frame of a window, in screen pixels
		RECT Frame(HWND hwnd)
		{
			typedef HRESULT (WINAPI* GetAttrFn)(HWND, DWORD, PVOID, DWORD);
			static HMODULE dwm = LoadLibrary("dwmapi.dll");
			static GetAttrFn get = dwm ? (GetAttrFn) GetProcAddress(dwm, "DwmGetWindowAttribute") : 0;
			RECT r;
			if (!get || FAILED(get(hwnd, 9, &r, sizeof(r))))		// DWMWA_EXTENDED_FRAME_BOUNDS
				GetWindowRect(hwnd, &r);
			return r;
		}

		int Scale(HWND hwnd, int v)
		{
			return MulDiv(v, Dpi::GetForWindow(hwnd), 96);
		}

		// M88's other windows to snap to: shown, top-level, with a title bar (not menus, tips, overlays)
		struct Collect { HWND self; std::vector<HWND>* list; };
		BOOL CALLBACK CollectProc(HWND h, LPARAM lp)
		{
			Collect* c = (Collect*) lp;
			DWORD pid = 0;
			GetWindowThreadProcessId(h, &pid);
			if (h == c->self || pid != GetCurrentProcessId() || !IsWindowVisible(h) || IsIconic(h))
				return TRUE;
			LONG st = GetWindowLong(h, GWL_STYLE);
			if ((st & WS_CHILD) || (st & WS_CAPTION) != WS_CAPTION)
				return TRUE;
			c->list->push_back(h);
			return TRUE;
		}

		std::vector<HWND> Others(HWND self)
		{
			std::vector<HWND> list;
			Collect c = { self, &list };
			EnumWindows(CollectProc, (LPARAM) &c);
			return list;
		}

		// The nearest of the candidates to v within th: the move to it, or 0
		void Nearest(int v, int cand, int th, int* best)
		{
			int d = cand - v;
			if (abs(d) <= th && (*best == INT_MAX || abs(d) < abs(*best)))
				*best = d;
		}

		// How far to move each edge of f (the frame being dragged or sized) to snap, INT_MAX for none.
		// Only the edges in use are asked for
		void Snaps(HWND hwnd, const RECT& f, int* dl, int* dr, int* dt, int* db)
		{
			int th = Scale(hwnd, threshold96), gap = Scale(hwnd, gap96);
			*dl = *dr = *dt = *db = INT_MAX;
			std::vector<HWND> others = Others(hwnd);
			for (size_t i = 0; i < others.size(); i++)
			{
				RECT o = Frame(others[i]);
				bool vnear = f.top < o.bottom + th + gap && f.bottom > o.top - th - gap;
				bool hnear = f.left < o.right + th + gap && f.right > o.left - th - gap;
				if (vnear)
				{
					Nearest(f.left, o.right + gap, th, dl);		// beside it, with the gap
					Nearest(f.right, o.left - gap, th, dr);
					Nearest(f.left, o.left, th, dl);			// lined up with it
					Nearest(f.right, o.right, th, dr);
				}
				if (hnear)
				{
					Nearest(f.top, o.bottom + gap, th, dt);
					Nearest(f.bottom, o.top - gap, th, db);
					Nearest(f.top, o.top, th, dt);
					Nearest(f.bottom, o.bottom, th, db);
				}
			}
			MONITORINFO mi;
			mi.cbSize = sizeof(mi);
			if (GetMonitorInfo(MonitorFromRect(&f, MONITOR_DEFAULTTONEAREST), &mi))
			{
				Nearest(f.left, mi.rcWork.left, th, dl);
				Nearest(f.right, mi.rcWork.right, th, dr);
				Nearest(f.top, mi.rcWork.top, th, dt);
				Nearest(f.bottom, mi.rcWork.bottom, th, db);
			}
		}

		int Pick(int a, int b)
		{
			if (a == INT_MAX) return b == INT_MAX ? 0 : b;
			if (b == INT_MAX) return a;
			return abs(a) <= abs(b) ? a : b;
		}

		// WM_MOVING / WM_SIZING: r is the window rectangle Windows proposes
		void Moving(HWND hwnd, RECT* r)
		{
			RECT wr, f = Frame(hwnd);
			GetWindowRect(hwnd, &wr);
			RECT p = { r->left + f.left - wr.left, r->top + f.top - wr.top, r->right + f.right - wr.right, r->bottom + f.bottom - wr.bottom };
			int dl, dr, dt, db;
			Snaps(hwnd, p, &dl, &dr, &dt, &db);
			OffsetRect(r, Pick(dl, dr), Pick(dt, db));
		}

		void Sizing(HWND hwnd, WPARAM edge, RECT* r)
		{
			RECT wr, f = Frame(hwnd);
			GetWindowRect(hwnd, &wr);
			RECT p = { r->left + f.left - wr.left, r->top + f.top - wr.top, r->right + f.right - wr.right, r->bottom + f.bottom - wr.bottom };
			int dl, dr, dt, db;
			Snaps(hwnd, p, &dl, &dr, &dt, &db);
			if ((edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT || edge == WMSZ_BOTTOMLEFT) && dl != INT_MAX)
				r->left += dl;
			if ((edge == WMSZ_RIGHT || edge == WMSZ_TOPRIGHT || edge == WMSZ_BOTTOMRIGHT) && dr != INT_MAX)
				r->right += dr;
			if ((edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT) && dt != INT_MAX)
				r->top += dt;
			if ((edge == WMSZ_BOTTOM || edge == WMSZ_BOTTOMLEFT || edge == WMSZ_BOTTOMRIGHT) && db != INT_MAX)
				r->bottom += db;
		}

		void (*draghook)(HWND, int) = 0;
		HWND dragging = 0;			// the window moved by its title bar now (for draghook)

		LRESULT CALLBACK SnapProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR)
		{
			switch (msg)
			{
			case WM_MOVING:
				if (snapon && GetKeyState(VK_SHIFT) >= 0)
					Moving(hwnd, (RECT*) lp);
				if (draghook)
					dragging = hwnd, draghook(hwnd, 0);
				break;
			case WM_SIZING:
				if (snapon && GetKeyState(VK_SHIFT) >= 0)
					Sizing(hwnd, wp, (RECT*) lp);
				break;
			case WM_EXITSIZEMOVE:
				if (dragging == hwnd)
				{
					dragging = 0;
					if (draghook)
						draghook(hwnd, 1);
				}
				break;
			case WM_NCDESTROY:
				RemoveWindowSubclass(hwnd, SnapProc, 2);
				break;
			}
			return DefSubclassProc(hwnd, msg, wp, lp);
		}

		// Does w hang on p: beside or under / over it, within the gap (and a little), and overlapping it along that side
		bool Touches(const RECT& p, const RECT& w, int gap, Side* side)
		{
			int slack = gap + 3;
			bool vover = w.top < p.bottom && w.bottom > p.top;
			bool hover = w.left < p.right && w.right > p.left;
			int d;
			if (vover && (d = w.left - p.right) >= -2 && d <= slack)	return *side = right, true;
			if (vover && (d = p.left - w.right) >= -2 && d <= slack)	return *side = left, true;
			if (hover && (d = w.top - p.bottom) >= -2 && d <= slack)	return *side = below, true;
			if (hover && (d = p.top - w.bottom) >= -2 && d <= slack)	return *side = above, true;
			return false;
		}
	}

	void SetOptions(bool on, bool follow, int gap)
	{
		snapon = on, followon = follow;
		gap96 = gap < 0 ? 0 : gap > 32 ? 32 : gap;
	}

	void SetMain(HWND hwnd)
	{
		mainwnd = hwnd;
	}

	void SetDragHook(void (*hook)(HWND, int))
	{
		draghook = hook;
	}

	void Attach(HWND hwnd)
	{
		if (hwnd)
			SetWindowSubclass(hwnd, SnapProc, 2, 0);
	}

	void MainBegin(bool fullscreen)
	{
		followers.clear();
		mainmoving = false;
		if (!followon || fullscreen || !mainwnd)
			return;
		mainstart = Frame(mainwnd);
		int gap = Scale(mainwnd, gap96);
		std::vector<HWND> others = Others(mainwnd);
		// the ones on the main window, then the ones on those, keeping the side of the first
		std::vector<RECT> frames(others.size());
		std::vector<bool> taken(others.size(), false);
		for (size_t i = 0; i < others.size(); i++)
			frames[i] = Frame(others[i]);
		std::vector<std::pair<RECT, Side> > queue;
		queue.push_back(std::make_pair(mainstart, right));
		for (size_t q = 0; q < queue.size(); q++)
		{
			for (size_t i = 0; i < others.size(); i++)
			{
				Side s;
				if (taken[i] || !Touches(queue[q].first, frames[i], gap, &s))
					continue;
				taken[i] = true;
				Follower f;
				f.hwnd = others[i];
				GetWindowRect(others[i], &f.start);
				f.side = q == 0 ? s : queue[q].second;
				followers.push_back(f);
				queue.push_back(std::make_pair(frames[i], f.side));
			}
		}
		mainmoving = !followers.empty();
	}

	void MainChanged()
	{
		if (!mainmoving || !mainwnd)
			return;
		RECT m = Frame(mainwnd);
		int dl = m.left - mainstart.left, dt = m.top - mainstart.top;
		int dr = m.right - mainstart.right, db = m.bottom - mainstart.bottom;
		HDWP dw = BeginDeferWindowPos(int(followers.size()));
		for (size_t i = 0; i < followers.size(); i++)
		{
			const Follower& f = followers[i];
			if (!IsWindow(f.hwnd) || !IsWindowVisible(f.hwnd) || (GetWindowLong(f.hwnd, GWL_STYLE) & WS_CHILD))
				continue;
			int dx = f.side == right ? dr : dl;
			int dy = f.side == below ? db : dt;
			if (dw)
				dw = DeferWindowPos(dw, f.hwnd, 0, f.start.left + dx, f.start.top + dy, 0, 0,
									SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
		}
		if (dw)
			EndDeferWindowPos(dw);
	}

	void MainEnd()
	{
		followers.clear();
		mainmoving = false;
	}
}
