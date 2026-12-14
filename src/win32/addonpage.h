// ---------------------------------------------------------------------------
//	M88-Custom: Configure pages of add-on modules (*.m88)
// ---------------------------------------------------------------------------

#pragma once

// Wraps the page's dialog procedure, so that once the add-on's own WM_INITDIALOG has run, the
// layout adjustments known for that add-on (addonpage.cpp) are made. The add-on gets its own
// PROPSHEETPAGE lParam and every message as before
void AddonPageWrap(PROPSHEETPAGE* psp);
