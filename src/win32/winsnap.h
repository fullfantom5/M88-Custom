// ---------------------------------------------------------------------------
//	M88-Custom: floating windows snap to each other, to the main window and to the screen's edges
//	while they're dragged, and (optionally) the windows snapped to the main window move with it
// ---------------------------------------------------------------------------

#pragma once

#include <windows.h>

namespace Snap
{
	// on: snap while dragging or sizing; follow: windows snapped to the main window move with it;
	// gap: the space left between windows snapped side by side (96-DPI pixels, scaled for the screen)
	void SetOptions(bool on, bool follow, int gap);

	// The main window, as a target and for follow
	void SetMain(HWND hwnd);
	// A floating window (a debug window, Tape, Software keyboard...): it snaps while it's dragged or
	// sized. Called once after it's created; nothing happens while it's docked (a child window)
	void Attach(HWND hwnd);

	// From the main window's WM_ENTERSIZEMOVE, WM_MOVE / WM_SIZE and WM_EXITSIZEMOVE: the windows
	// snapped to it (and those snapped to them) are noted when a drag starts and moved along with it.
	// fullscreen: nothing follows
	void MainBegin(bool fullscreen);
	void MainChanged();
	void MainEnd();

	// A floating window being dragged by its title bar: phase 0 while it moves, 1 when it's let go (for
	// docking it where it's dropped: WinUI)
	void SetDragHook(void (*hook)(HWND hwnd, int phase));
}
