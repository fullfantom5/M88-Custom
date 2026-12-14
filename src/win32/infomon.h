// ---------------------------------------------------------------------------
//	M88-Custom: Extra -> Overview, a window with the machine's mode, speed, drives, tape and
//	keyboard locks, and every option of Configure as it's set now
// ---------------------------------------------------------------------------

#pragma once

#include "winmon.h"
#include "pc88/config.h"
#include <vector>

namespace PC8801
{

class InfoMonitor : public WinMonitor
{
public:
	// What WinUI tells the window, each time it's drawn
	struct Drive
	{
		bool mounted;
		char file[MAX_PATH];
		char title[32];			// the disk's name in the image
		int disk, ndisks;		// the disk in the drive (0-), how many the image holds
		bool readonly;
	};
	struct Data
	{
		Config cfg;
		bool stopped;
		Drive drive[2];
		bool tape;
		char tapefile[MAX_PATH];
		uint tapepos, tapelen;	// ms
		bool tapeplay, taperec;
		bool caps, kana;
		char addons[256];		// the add-ons loaded, "PcgSound.m88, jastsnd.m88"
		bool depoff;
		// the sound sources worth showing: the FM chips, BEEP and the add-ons' own; playing = its output changed in the last second
		struct SoundSrc { char name[40]; bool addon, playing; };
		SoundSrc sound[12];
		int nsound;
	};
	typedef void (*Source)(void* ctx, Data* d);

	InfoMonitor();
	~InfoMonitor();

	bool Init(Source src, void* ctx);

private:
	void UpdateText();
	void Start();
	void DrawMain(HDC, bool);
	BOOL DlgProc(HWND, UINT, WPARAM, LPARAM);
	void LoadMonitorConfig();
	void SaveMonitorConfig();
	void SetShowAll(bool all);

	// The Configure part, as a list drawn three to a line (a long one takes more than one place).
	// Unless showall, a setting at M88's default is left out, and so is a page with nothing left
	struct Setting
	{
		enum Kind { head, check, choice } kind;
		char label[64];			// Shift-JIS when japanese
		char value[96];			// a choice's value
		bool on;				// a check's state
	};
	void Head(const char* jp, const char* en);
	void Check(const char* jp, const char* en, bool on, bool defon);
	void Choice(const char* jp, const char* en, const char* value, bool isdefault);
	const char* L(const char* jp, const char* en) { return japanese ? jp : en; }
	void Configure(const Config& c, const Config& def);

	Source source;
	void* ctx;
	Data* data;
	Data* seen;			// what the last tick read: redrawn only when it changes
	Data* probe;		// (read into this, to compare)
	Config* defcfg;		// M88's defaults (LoadConfig without an INI), what the current settings are compared with
	bool japanese;		// the monitor font can show Japanese: Configure's own labels, else English
	bool showall;		// every Configure setting, not only the ones away from the default (INI ShowAll)
	int shown;			// Configure settings shown
	std::vector<Setting> settings;
	ULONG_PTR gdiplus;	// GDI+ (part of Windows), for the drawing
	struct Fonts;
	Fonts* fonts;		// its fonts, kept while the size and the language stay
	int scroll;			// how far the wheel has scrolled it (pixels)
	int contenth;		// how tall it all was when last drawn (pixels)
};

}
