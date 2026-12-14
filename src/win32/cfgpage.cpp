// ---------------------------------------------------------------------------
//  M88 - PC-8801 emulator
//	Copyright (C) cisc 1998, 1999.
// ---------------------------------------------------------------------------
//	$Id: cfgpage.cpp,v 1.14 2003/08/25 13:54:11 cisc Exp $

#include "headers.h"
#include "resource.h"
#include "cfgpage.h"
#include "misc.h"
#include "winvars.h"
#include "rashader.h"		// m88-custom
#include "machine.h"		// m88-custom
#include "lang.h"		// m88-custom

#define BSTATE(b) (b ? BST_CHECKED : BST_UNCHECKED)

using namespace PC8801;

// ---------------------------------------------------------------------------

ConfigPage::ConfigPage(Config& c, Config& oc)
: config(c), orgconfig(oc) 
{
}

bool ConfigPage::Init(HINSTANCE _hinst)
{
	hinst = _hinst;
	return true;
}

bool IFCALL ConfigPage::Setup(IConfigPropBase* _base, PROPSHEETPAGE* psp)
{
	base = _base;
	
	memset(psp, 0, sizeof(PROPSHEETPAGE));
	psp->dwSize = sizeof(PROPSHEETPAGE); // PROPSHEETPAGE_V1_SIZE
	psp->dwFlags = 0;
	psp->hInstance = hinst;
	psp->pszTemplate = GetTemplate();
	psp->pszIcon = 0;
	psp->pfnDlgProc = (DLGPROC) (void*) PageGate;
	psp->lParam = (LPARAM)this;
	return true;
}

BOOL ConfigPage::PageProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_INITDIALOG:
		InitDialog(hdlg);
		Lang::TranslateWindow(hdlg, L"settings");		// m88-custom
		Lang::Listen(hdlg);
		return TRUE;

	case WM_M88_LANGCHANGED:		// m88-custom
		LangChanged(hdlg);
		return TRUE;

	case WM_DESTROY:				// m88-custom
		Lang::Unlisten(hdlg);
		return FALSE;

	case WM_NOTIFY:
		switch (((NMHDR*) lp)->code)
		{
		case PSN_SETACTIVE:
			SetActive(hdlg);
			Update(hdlg);
			base->PageSelected(this);
			break;

		case PSN_APPLY:
			Apply(hdlg);
			base->Apply();
			return PSNRET_NOERROR;
		
		case PSN_QUERYCANCEL:
			base->_ChangeVolume(false);
			return FALSE;		
		}
		return TRUE;

	case WM_COMMAND:
		if (HIWORD(wp) == BN_CLICKED)
		{
			if (Clicked(hdlg, HWND(lp), LOWORD(wp)))
			{
				base->PageChanged(hdlg);
				return TRUE;
			}
		}
		return Command(hdlg, HWND(lp), HIWORD(wp), LOWORD(wp));
	
	case WM_HSCROLL:
		UpdateSlider(hdlg);
		base->PageChanged(hdlg);
		return TRUE;
	}
	return FALSE;
}

BOOL CALLBACK ConfigPage::PageGate
(HWND hwnd, UINT m, WPARAM w, LPARAM l)
{
	ConfigPage* config = 0;

	if ( m == WM_INITDIALOG ) {
		PROPSHEETPAGE* pPage = (PROPSHEETPAGE*)l;
		config = reinterpret_cast<ConfigPage*>(pPage->lParam);
		if (config) {
			::SetWindowLongPtr( hwnd, GWLP_USERDATA, (LONG)config );
		}
	} else {
		config = (ConfigPage*)::GetWindowLongPtr( hwnd, GWLP_USERDATA );
	}

	if ( config ) {
		return config->PageProc(hwnd, m, w, l);
	} else {
		return FALSE;
	}
}


// ---------------------------------------------------------------------------
//	CPU Page
//
LPCSTR ConfigCPU::GetTemplate()
{
	return MAKEINTRESOURCE(IDD_CONFIG_CPU);
}

bool ConfigCPU::Clicked(HWND hdlg, HWND hwctl, UINT id)
{
	switch (id)
	{
	case IDC_CPU_NOWAIT:
		config.flags ^= Config::fullspeed;
		if (config.flags & Config::fullspeed)
			config.flags &= ~Config::cpuburst;
		Update(hdlg);
		return true;

	case IDC_CPU_BURST:
		config.flags ^= Config::cpuburst;
		if (config.flags & Config::cpuburst)
			config.flags &= ~Config::fullspeed;
		Update(hdlg);
		return true;

	case IDC_CPU_CLOCKMODE:
		config.flags ^= Config::cpuclockmode;
		return true;

	case IDC_CPU_NOSUBCPUCONTROL:
		config.flags ^= Config::subcpucontrol;
		return true;

	case IDC_CPU_MS11:
		config.cpumode = Config::ms11;
		return true;
		
	case IDC_CPU_MS21:
		config.cpumode = Config::ms21;
		return true;
		
	case IDC_CPU_MSAUTO:
		config.cpumode = Config::msauto;
		return true;
	
	case IDC_CPU_ENABLEWAIT:
		config.flags ^= Config::enablewait;
		EnableWindow(GetDlgItem(hdlg, IDC_CPU_M88WAITS), !!(config.flags & Config::enablewait));	// m88-custom
		return true;

	case IDC_CPU_M88WAITS:			// m88-custom: M88's wait table instead of the FH measurements (V2 mode)
		config.flag2 ^= Config::m88waits;
		return true;

	case IDC_CPU_FDDNOWAIT:
		config.flag2 ^= Config::fddnowait;
		EnableWindow(GetDlgItem(hdlg, IDC_CPU_FDDROTATION), !(config.flag2 & Config::fddnowait));	// m88-custom
		EnableWindow(GetDlgItem(hdlg, IDC_CPU_FDCOVERRUN), !(config.flag2 & Config::fddnowait));
		return true;

	case IDC_CPU_FDCDELAY:				// m88-custom: FDC delay, the drive empty for 500 ms after a disk swap
		config.fdcdelay = !config.fdcdelay;
		return true;

	case IDC_CPU_FDCOVERRUN:			// m88-custom: FDC overrun (only with FDD wait)
		config.flag2 ^= Config::fdcnooverrun;
		return true;

	case IDC_CPU_FDDROTATION:		// m88-custom: D88 rotation (only with FDD wait)
		config.flag2 ^= Config::fddrotation;
		return true;

	case IDC_CPU_DEFAULT:			// m88-custom: the compatibility group and the CPU ratio as LoadConfig has them by default
		config.flags |= Config::subcpucontrol | Config::enablewait;
		config.flag2 &= ~(Config::m88waits | Config::fddnowait | Config::fddrotation | Config::fdcnooverrun);
		config.fdcdelay = 1;
		config.cpumode = Config::msauto;
		CheckRadioButton(hdlg, IDC_CPU_MS11, IDC_CPU_MSAUTO, IDC_CPU_MSAUTO);
		Update(hdlg);
		return true;
	}
	return false;
}

void ConfigCPU::InitDialog(HWND hdlg)
{
	config.clock = orgconfig.clock;
	config.speed = orgconfig.speed;
	SendDlgItemMessage(hdlg, IDC_CPU_SPEED, TBM_SETLINESIZE, 0, 1);
	SendDlgItemMessage(hdlg, IDC_CPU_SPEED, TBM_SETPAGESIZE, 0, 2);
	SendDlgItemMessage(hdlg, IDC_CPU_SPEED, TBM_SETRANGE, TRUE, MAKELONG(2, 20));
	SendDlgItemMessage(hdlg, IDC_CPU_SPEED, TBM_SETPOS, FALSE, config.speed / 100);
	FillMachines(hdlg);			// m88-custom
}

void ConfigCPU::FillMachines(HWND hdlg)
{

	// m88-custom: the machine presets (Control -> Machine), then Custom
	// with the menu's notes on their ROMs ("(no ROMs)", "(BASIC of FH)", Custom's "(ROMs: FH)")
	SendDlgItemMessage(hdlg, IDC_CPU_MACHINE, CB_RESETCONTENT, 0, 0);
	HWND combo = GetDlgItem(hdlg, IDC_CPU_MACHINE);
	HDC dc = GetDC(combo);
	HGDIOBJ oldfont = SelectObject(dc, (HFONT) SendMessage(combo, WM_GETFONT, 0, 0));
	int widest = 0;
	for (int i = 0; i <= Machine::Total(); i++)
	{
		const Machine::Model* m = i < Machine::Total() ? &Machine::Get(i) : 0;
		Machine::ROMStatus st;
		Machine::GetROMStatus(m ? m->id : Machine::CustomROMFolder(), m, &st);
		std::wstring text;
		if (m)
			for (const char* p = m->name; *p; p++)
				text += wchar_t((unsigned char) *p);
		else
			text = Lang::TW("Custom");
		std::wstring note = Machine::ROMNote(st, m);
		if (!note.empty())
			text += L"   " + note;
		SendDlgItemMessageW(hdlg, IDC_CPU_MACHINE, CB_ADDSTRING, 0, (LPARAM) text.c_str());
		SIZE sz;
		if (GetTextExtentPoint32W(dc, text.c_str(), int(text.size()), &sz) && sz.cx > widest)
			widest = sz.cx;
	}
	SelectObject(dc, oldfont);
	ReleaseDC(combo, dc);
	// the list as wide as its longest entry, so the notes aren't cut
	SendMessage(combo, CB_SETDROPPEDWIDTH, widest + GetSystemMetrics(SM_CXVSCROLL) + 2 * GetSystemMetrics(SM_CXEDGE) + 8, 0);
}

void ConfigCPU::SetActive(HWND hdlg)
{
	SetFocus(GetDlgItem(hdlg, config.flags & Config::fullspeed ? IDC_CPU_NOSUBCPUCONTROL : IDC_CPU_CLOCK));
	SendDlgItemMessage(hdlg, IDC_CPU_CLOCK_SPIN, UDM_SETRANGE, 0, MAKELONG(100, 1));
	SendDlgItemMessage(hdlg, IDC_CPU_CLOCK, EM_SETLIMITTEXT, 3, 0);
	SendDlgItemMessage(hdlg, IDC_CPU_SPEED, TBM_SETRANGE, TRUE, MAKELONG(2, 20));
}

BOOL ConfigCPU::Command(HWND hdlg, HWND hwctl, UINT nc, UINT id)
{
	switch (id)
	{
	case IDC_CPU_CLOCK:
		if (nc == EN_CHANGE)
		{
			int clock = Limit(GetDlgItemInt(hdlg, IDC_CPU_CLOCK, 0, false), 100, 1)*10; 
			if (clock != config.clock)
				base->PageChanged(hdlg);
			config.clock = clock;
			return TRUE;
		}
		break;
	case IDC_CPU_MACHINE:		// m88-custom: applied by WinUI (SelectMachine) with OK or Apply
		if (nc == CBN_SELCHANGE)
		{
			int sel = (int) SendDlgItemMessage(hdlg, IDC_CPU_MACHINE, CB_GETCURSEL, 0, 0);
			int m = (sel >= 0 && sel < Machine::Total()) ? sel : Machine::custom;
			// a preset M88 can't start with (no N88-BASIC or no font) isn't taken; the menu greys it
			Machine::ROMStatus st;
			Machine::GetROMStatus(m >= 0 ? Machine::Get(m).id : Machine::CustomROMFolder(), m >= 0 ? &Machine::Get(m) : 0, &st);
			if (!st.canstart && m != config.machine)
			{
				Lang::MessageBox(hdlg, Lang::T("M88 can't start with this machine's ROMs: N88-BASIC or a text font (KANJI1.rom or FONT.rom) isn't there, in its folder or the shared bios folder.\n\nExtra -> Find BIOS Files finds the ROMs in your files and copies them where M88 reads them."),
					"M88-Custom", MB_ICONINFORMATION | MB_OK);
				SendDlgItemMessage(hdlg, IDC_CPU_MACHINE, CB_SETCURSEL,
					(config.machine >= 0 && config.machine < Machine::Total()) ? config.machine : Machine::Total(), 0);
				return TRUE;
			}
			if (m != config.machine)
				base->PageChanged(hdlg);
			config.machine = m;
			return TRUE;
		}
		break;
	case IDC_ERAM:
		if (nc == EN_CHANGE)
		{
			int erambanks = Limit(GetDlgItemInt(hdlg, IDC_ERAM, 0, false), 256, 0);
			if (erambanks != config.erambanks)
				base->PageChanged(hdlg);
			config.erambanks = erambanks;
			return TRUE;
		}
		break;
	}
	return FALSE;
}

void ConfigCPU::Update(HWND hdlg)
{
	SetDlgItemInt(hdlg, IDC_CPU_CLOCK, config.clock/10, false);
	CheckDlgButton(hdlg, IDC_CPU_NOWAIT, BSTATE(config.flags & Config::fullspeed));
	
	EnableWindow(GetDlgItem(hdlg, IDC_CPU_CLOCK), !(config.flags & Config::fullspeed));
	
	EnableWindow(GetDlgItem(hdlg, IDC_CPU_SPEED), !(config.flags & Config::cpuburst));
	EnableWindow(GetDlgItem(hdlg, IDC_CPU_SPEED_TEXT), !(config.flags & Config::cpuburst));
	
	CheckDlgButton(hdlg, IDC_CPU_NOSUBCPUCONTROL, BSTATE(!(config.flags & Config::subcpucontrol)));
	CheckDlgButton(hdlg, IDC_CPU_CLOCKMODE, BSTATE(config.flags & Config::cpuclockmode));
	CheckDlgButton(hdlg, IDC_CPU_BURST, BSTATE(config.flags & Config::cpuburst));
	CheckDlgButton(hdlg, IDC_CPU_FDDNOWAIT, BSTATE(!(config.flag2 & Config::fddnowait)));
	CheckDlgButton(hdlg, IDC_CPU_FDDROTATION, BSTATE(config.flag2 & Config::fddrotation));		// m88-custom
	EnableWindow(GetDlgItem(hdlg, IDC_CPU_FDDROTATION), !(config.flag2 & Config::fddnowait));
	CheckDlgButton(hdlg, IDC_CPU_FDCOVERRUN, BSTATE(!(config.flag2 & Config::fdcnooverrun)));		// m88-custom
	CheckDlgButton(hdlg, IDC_CPU_FDCDELAY, BSTATE(config.fdcdelay));		// m88-custom
	EnableWindow(GetDlgItem(hdlg, IDC_CPU_FDCOVERRUN), !(config.flag2 & Config::fddnowait));
	UpdateSlider(hdlg);

	static const int item[4] = 
	{ IDC_CPU_MS11, IDC_CPU_MS21, IDC_CPU_MSAUTO, IDC_CPU_MSAUTO };
	CheckDlgButton(hdlg, item[config.cpumode & 3], BSTATE(true));
	CheckDlgButton(hdlg, IDC_CPU_ENABLEWAIT, BSTATE(config.flags & Config::enablewait));
	CheckDlgButton(hdlg, IDC_CPU_M88WAITS, BSTATE(config.flag2 & Config::m88waits));		// m88-custom
	EnableWindow(GetDlgItem(hdlg, IDC_CPU_M88WAITS), !!(config.flags & Config::enablewait));

	SetDlgItemInt(hdlg, IDC_ERAM, config.erambanks, false);
	SendDlgItemMessage(hdlg, IDC_CPU_MACHINE, CB_SETCURSEL,
		(config.machine >= 0 && config.machine < Machine::Total()) ? config.machine : Machine::Total(), 0);
}

void ConfigCPU::UpdateSlider(HWND hdlg)
{
	char buf[8];
	config.speed = SendDlgItemMessage(hdlg, IDC_CPU_SPEED, TBM_GETPOS, 0, 0) * 100;
	wsprintf(buf, "%d%%", config.speed/10);
	SetDlgItemText(hdlg, IDC_CPU_SPEED_TEXT, buf);
}


// ---------------------------------------------------------------------------
//	Screen Page
//
LPCSTR ConfigScreen::GetTemplate()
{
	return MAKEINTRESOURCE(IDD_CONFIG_SCREEN);
}

bool ConfigScreen::Clicked(HWND hdlg, HWND hwctl, UINT id)
{
	switch (id)
	{
	case IDC_SCREEN_REFRESH_1:
		config.refreshtiming = 1; 
		return true;

	case IDC_SCREEN_REFRESH_2:
		config.refreshtiming = 2; 
		return true;
	
	case IDC_SCREEN_REFRESH_3:
		config.refreshtiming = 3; 
		return true;
	
	case IDC_SCREEN_REFRESH_4:
		config.refreshtiming = 4; 
		return true;

	case IDC_SCREEN_ENABLEPCG:
		config.flags ^= Config::enablepcg;
		return true;

	case IDC_SCREEN_DIGITALPAL:
		config.flags ^= Config::digitalpalette;
		return true;

	case IDC_SCREEN_LOWPRIORITY:
		config.flags ^= Config::drawprioritylow;
		return true;
		}
	return false;
}

void ConfigScreen::Update(HWND hdlg)
{
	static const int item[4] = 
	{ IDC_SCREEN_REFRESH_1, IDC_SCREEN_REFRESH_2, IDC_SCREEN_REFRESH_3, IDC_SCREEN_REFRESH_4 }; 
	CheckDlgButton(hdlg, item[(config.refreshtiming-1) & 3], BSTATE(true));

	// misc. option
	CheckDlgButton(hdlg, IDC_SCREEN_ENABLEPCG, BSTATE(config.flags & Config::enablepcg));
	CheckDlgButton(hdlg, IDC_SCREEN_DIGITALPAL, BSTATE(config.flags & Config::digitalpalette));
	CheckDlgButton(hdlg, IDC_SCREEN_LOWPRIORITY, BSTATE(config.flags & Config::drawprioritylow));
	// 15kHz モニターモード・偶数ラインの表示は Screen → Monitor へ移した (m88-custom: 今は Display panel と Screen settings)。全画面時 640x480・VSync に同期・サイズを 2 倍は、
	// 効かなくなっていたので外した (M88gn)
}



// ---------------------------------------------------------------------------
//	Sound Page
//
LPCSTR ConfigSound::GetTemplate()
{
	return MAKEINTRESOURCE(IDD_CONFIG_SOUND);
}

bool ConfigSound::Clicked(HWND hdlg, HWND hwctl, UINT id)
{
	switch (id)
	{
	case IDC_SOUND44_OPN:
		config.flags &= ~Config::enableopna;
		config.flag2 &= ~Config::disableopn44;
		return true;

	case IDC_SOUND44_OPNA:
		config.flags |= Config::enableopna;
		config.flag2 &= ~Config::disableopn44;
		return true;

	case IDC_SOUND44_NONE:
		config.flags &= ~Config::enableopna;
		config.flag2 |= Config::disableopn44;
		return true;

	case IDC_SOUNDA8_OPN:
		config.flags = (config.flags & ~Config::opnaona8) | Config::opnona8;
		return true;

	case IDC_SOUNDA8_OPNA:
		config.flags = (config.flags & ~Config::opnona8) | Config::opnaona8;
		return true;

	case IDC_SOUNDA8_NONE:
		config.flags = config.flags & ~(Config::opnaona8 | Config::opnona8);
		return true;

	case IDC_SOUND_CMDSING:
		config.flags ^= Config::disablesing;
		return true;

	case IDC_SOUND_MIXALWAYS:
		config.flags ^= Config::mixsoundalways;
		return true;

	case IDC_SOUND_PRECISEMIX:
		config.flags ^= Config::precisemixing;
		return true;

	case IDC_SOUND_WAVEOUT:
		config.flag2 ^= Config::usewaveoutdrv;
		return true;

	case IDC_SOUND_NOSOUND:
		config.sound = 0; 
		return true;

//	case IDC_SOUND_11K:
//		config.sound = 11025; 
//		return true;

	case IDC_SOUND_22K:
		config.sound = 22050; 
		return true;

	case IDC_SOUND_44K:
		config.sound = 44100; 
		return true;
	
	case IDC_SOUND_48K:
		config.sound = 48000;
		return true;

	case IDC_SOUND_88K:
		config.sound = 88200; 
		return true;

	case IDC_SOUND_96K:
		config.sound = 96000;
		return true;

	case IDC_SOUND_55K:
		config.sound = 55467;
		return true;

	case IDC_SOUND_FMFREQ:
		config.flag2 ^= Config::usefmclock;
		return true;

	case IDC_SOUND_USENOTIFY:
		config.flag2 ^= Config::usedsnotify;
		return true;

	case IDC_SOUND_LEGACYBUF:	// m88-custom
		config.flag2 ^= Config::soundlegacy;
		return true;
	}
	return false;
}

void ConfigSound::InitDialog(HWND hdlg)
{
	config.soundbuffer = orgconfig.soundbuffer;
	CheckDlgButton(hdlg, 
		config.flag2 & Config::disableopn44 ? IDC_SOUND44_NONE : 
		(config.flags & Config::enableopna ? IDC_SOUND44_OPNA : IDC_SOUND44_OPN), 
		BSTATE(true));
	CheckDlgButton(hdlg, 
		config.flags & Config::opnaona8 ? IDC_SOUNDA8_OPNA : 
		(config.flags & Config::opnona8 ? IDC_SOUNDA8_OPN : IDC_SOUNDA8_NONE), 
		BSTATE(true));
}

void ConfigSound::SetActive(HWND hdlg)
{
	UDACCEL ud[2] = { { 0, 10 }, { 1, 100 } };
	SendDlgItemMessage(hdlg, IDC_SOUND_BUFFERSPIN, UDM_SETRANGE, 0, MAKELONG(1000, 50));
	SendDlgItemMessage(hdlg, IDC_SOUND_BUFFERSPIN, UDM_SETACCEL, 2, (LPARAM) ud);
	SendDlgItemMessage(hdlg, IDC_SOUND_BUFFER, EM_SETLIMITTEXT, 4, 0);
}

BOOL ConfigSound::Command(HWND hdlg, HWND hwctl, UINT nc, UINT id)
{
	switch (id)
	{
	case IDC_SOUND_BUFFER:
		if (nc == EN_CHANGE)
		{
			uint buf;
			buf = Limit(GetDlgItemInt(hdlg, IDC_SOUND_BUFFER, 0, false), 1000, 50) / 10 * 10; 
			if (buf != config.soundbuffer)
				base->PageChanged(hdlg);
			config.soundbuffer = buf;
			return TRUE;
		}
		break;
	}
	return FALSE;
}

void ConfigSound::Update(HWND hdlg)
{
	CheckDlgButton(hdlg, IDC_SOUND_NOSOUND,	BSTATE(config.sound ==     0));
//	CheckDlgButton(hdlg, IDC_SOUND_11K,		BSTATE(config.sound == 11025));
	CheckDlgButton(hdlg, IDC_SOUND_22K,		BSTATE(config.sound == 22050));
	CheckDlgButton(hdlg, IDC_SOUND_44K,		BSTATE(config.sound == 44100));
	CheckDlgButton(hdlg, IDC_SOUND_48K,		BSTATE(config.sound == 48000));
	CheckDlgButton(hdlg, IDC_SOUND_55K,		BSTATE(config.sound == 55467));
	CheckDlgButton(hdlg, IDC_SOUND_88K,		BSTATE(config.sound == 88200));
	CheckDlgButton(hdlg, IDC_SOUND_96K,		BSTATE(config.sound == 96000));

	CheckDlgButton(hdlg, IDC_SOUND_CMDSING,	   BSTATE(!(config.flags & Config::disablesing)));
	CheckDlgButton(hdlg, IDC_SOUND_MIXALWAYS,  BSTATE(  config.flags & Config::mixsoundalways));
	CheckDlgButton(hdlg, IDC_SOUND_PRECISEMIX, BSTATE(  config.flags & Config::precisemixing));
	CheckDlgButton(hdlg, IDC_SOUND_WAVEOUT,    BSTATE(  config.flag2 & Config::usewaveoutdrv));
	CheckDlgButton(hdlg, IDC_SOUND_FMFREQ,     BSTATE(  config.flag2 & Config::usefmclock));
	CheckDlgButton(hdlg, IDC_SOUND_USENOTIFY,     BSTATE(  config.flag2 & Config::usedsnotify));
	CheckDlgButton(hdlg, IDC_SOUND_LEGACYBUF,     BSTATE(  config.flag2 & Config::soundlegacy));	// m88-custom
	
	SetDlgItemInt(hdlg, IDC_SOUND_BUFFER, config.soundbuffer, false);
}

// ---------------------------------------------------------------------------
//	Volume Page
//
LPCSTR ConfigVolume::GetTemplate()
{
	return MAKEINTRESOURCE(IDD_CONFIG_SOUNDVOL);
}

bool ConfigVolume::Clicked(HWND hdlg, HWND hwctl, UINT id)
{
	switch (id)
	{
	case IDC_SOUND_RESETVOL:
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLFM,     TBM_SETPOS, TRUE, 0);
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLSSG,    TBM_SETPOS, TRUE, -3);
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLADPCM,  TBM_SETPOS, TRUE, 0);
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLRHYTHM, TBM_SETPOS, TRUE, 0);
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLBEEP,   TBM_SETPOS, TRUE, 0);		// m88-custom
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLCD,     TBM_SETPOS, TRUE, 0);		// m88-custom
		UpdateSlider(hdlg);
		break;

	case IDC_SOUND_RESETRHYTHM:
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLBD,     TBM_SETPOS, TRUE, 0);
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLSD,     TBM_SETPOS, TRUE, 0);
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLTOP,    TBM_SETPOS, TRUE, 0);
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLHH,     TBM_SETPOS, TRUE, 0);
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLTOM,    TBM_SETPOS, TRUE, 0);
		SendDlgItemMessage(hdlg, IDC_SOUND_VOLRIM,    TBM_SETPOS, TRUE, 0);
		UpdateSlider(hdlg);
		break;
	}
	return true;
}

void ConfigVolume::InitVolumeSlider(HWND hdlg, UINT id, int val)
{
	SendDlgItemMessage(hdlg, id, TBM_SETLINESIZE, 0, 1);
	SendDlgItemMessage(hdlg, id, TBM_SETPAGESIZE, 0, 5);
	SendDlgItemMessage(hdlg, id, TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, id, TBM_SETPOS, FALSE, val);
}

void ConfigVolume::InitDialog(HWND hdlg)
{
	InitVolumeSlider(hdlg, IDC_SOUND_VOLMASTER, orgconfig.volmaster);
	InitVolumeSlider(hdlg, IDC_SOUND_VOLFM,     orgconfig.volfm);
	InitVolumeSlider(hdlg, IDC_SOUND_VOLSSG,    orgconfig.volssg);
	InitVolumeSlider(hdlg, IDC_SOUND_VOLADPCM,  orgconfig.voladpcm);
	InitVolumeSlider(hdlg, IDC_SOUND_VOLRHYTHM, orgconfig.volrhythm);
	InitVolumeSlider(hdlg, IDC_SOUND_VOLBEEP,   orgconfig.volbeep);		// m88-custom
	InitVolumeSlider(hdlg, IDC_SOUND_VOLCD,     orgconfig.volcd);		// m88-custom: CD audio (cdif.m88)
	InitVolumeSlider(hdlg, IDC_SOUND_VOLBD,     orgconfig.volbd);
	InitVolumeSlider(hdlg, IDC_SOUND_VOLSD,     orgconfig.volsd);
	InitVolumeSlider(hdlg, IDC_SOUND_VOLTOP,    orgconfig.voltop);
	InitVolumeSlider(hdlg, IDC_SOUND_VOLHH,     orgconfig.volhh);
	InitVolumeSlider(hdlg, IDC_SOUND_VOLTOM,    orgconfig.voltom);
	InitVolumeSlider(hdlg, IDC_SOUND_VOLRIM,    orgconfig.volrim);
}

void ConfigVolume::SetActive(HWND hdlg)
{
	UpdateSlider(hdlg);
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLMASTER, TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLFM,     TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLSSG,    TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLADPCM,  TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLRHYTHM, TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLBEEP,   TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLCD,     TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLBD,     TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLSD,     TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLTOP,    TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLHH,     TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLTOM,    TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
	SendDlgItemMessage(hdlg, IDC_SOUND_VOLRIM,    TBM_SETRANGE, TRUE, MAKELONG(-40, 20));
}

void ConfigVolume::Apply(HWND hdlg)
{
	config.volmaster = SendDlgItemMessage(hdlg, IDC_SOUND_VOLMASTER, TBM_GETPOS, 0, 0);
	config.volbeep   = SendDlgItemMessage(hdlg, IDC_SOUND_VOLBEEP,   TBM_GETPOS, 0, 0);	// m88-custom
	config.volcd     = SendDlgItemMessage(hdlg, IDC_SOUND_VOLCD,     TBM_GETPOS, 0, 0);	// m88-custom
	config.volfm     = SendDlgItemMessage(hdlg, IDC_SOUND_VOLFM,     TBM_GETPOS, 0, 0);
	config.volssg    = SendDlgItemMessage(hdlg, IDC_SOUND_VOLSSG,    TBM_GETPOS, 0, 0);
	config.voladpcm  = SendDlgItemMessage(hdlg, IDC_SOUND_VOLADPCM,  TBM_GETPOS, 0, 0);
	config.volrhythm = SendDlgItemMessage(hdlg, IDC_SOUND_VOLRHYTHM, TBM_GETPOS, 0, 0);
	config.volbd     = SendDlgItemMessage(hdlg, IDC_SOUND_VOLBD,     TBM_GETPOS, 0, 0);
	config.volsd     = SendDlgItemMessage(hdlg, IDC_SOUND_VOLSD,     TBM_GETPOS, 0, 0);
	config.voltop    = SendDlgItemMessage(hdlg, IDC_SOUND_VOLTOP,    TBM_GETPOS, 0, 0);
	config.volhh     = SendDlgItemMessage(hdlg, IDC_SOUND_VOLHH,     TBM_GETPOS, 0, 0);
	config.voltom    = SendDlgItemMessage(hdlg, IDC_SOUND_VOLTOM,    TBM_GETPOS, 0, 0);
	config.volrim    = SendDlgItemMessage(hdlg, IDC_SOUND_VOLRIM,    TBM_GETPOS, 0, 0);
}

void ConfigVolume::UpdateSlider(HWND hdlg)
{
	config.volmaster = SendDlgItemMessage(hdlg, IDC_SOUND_VOLMASTER, TBM_GETPOS, 0, 0);
	config.volbeep   = SendDlgItemMessage(hdlg, IDC_SOUND_VOLBEEP,   TBM_GETPOS, 0, 0);	// m88-custom
	config.volcd     = SendDlgItemMessage(hdlg, IDC_SOUND_VOLCD,     TBM_GETPOS, 0, 0);	// m88-custom
	config.volfm     = SendDlgItemMessage(hdlg, IDC_SOUND_VOLFM,     TBM_GETPOS, 0, 0);
	config.volssg    = SendDlgItemMessage(hdlg, IDC_SOUND_VOLSSG,    TBM_GETPOS, 0, 0);
	config.voladpcm  = SendDlgItemMessage(hdlg, IDC_SOUND_VOLADPCM,  TBM_GETPOS, 0, 0);
	config.volrhythm = SendDlgItemMessage(hdlg, IDC_SOUND_VOLRHYTHM, TBM_GETPOS, 0, 0);
	config.volbd     = SendDlgItemMessage(hdlg, IDC_SOUND_VOLBD,     TBM_GETPOS, 0, 0);
	config.volsd     = SendDlgItemMessage(hdlg, IDC_SOUND_VOLSD,     TBM_GETPOS, 0, 0);
	config.voltop    = SendDlgItemMessage(hdlg, IDC_SOUND_VOLTOP,    TBM_GETPOS, 0, 0);
	config.volhh     = SendDlgItemMessage(hdlg, IDC_SOUND_VOLHH,     TBM_GETPOS, 0, 0);
	config.voltom    = SendDlgItemMessage(hdlg, IDC_SOUND_VOLTOM,    TBM_GETPOS, 0, 0);
	config.volrim    = SendDlgItemMessage(hdlg, IDC_SOUND_VOLRIM,    TBM_GETPOS, 0, 0);
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTMASTER, config.volmaster);
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTFM,     config.volfm);
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTSSG,    config.volssg);
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTADPCM,  config.voladpcm);
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTRHYTHM, config.volrhythm);
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTBEEP,   config.volbeep);		// m88-custom
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTCD,     config.volcd);		// m88-custom
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTBD,     config.volbd);
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTSD,     config.volsd);
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTTOP,    config.voltop);
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTHH,     config.volhh);
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTTOM,    config.voltom);
	SetVolumeText(hdlg, IDC_SOUND_VOLTXTRIM,    config.volrim);
	base->_ChangeVolume(true);
}

void ConfigVolume::SetVolumeText(HWND hdlg, int id, int val)
{
	if (val > -40)
		SetDlgItemInt(hdlg, id, val, TRUE);
	else
		SetDlgItemText(hdlg, id, "Mute");
}

// ---------------------------------------------------------------------------
//	Function Page
//
LPCSTR ConfigFunction::GetTemplate()
{
	return MAKEINTRESOURCE(IDD_CONFIG_FUNCTION);
}

bool ConfigFunction::Clicked(HWND hdlg, HWND hwctl, UINT id)
{
	switch (id)
	{
	case IDC_FUNCTION_SAVEPOS:
		config.flag2 ^= Config::saveposition;
		return true;

	case IDC_FUNCTION_ASKBEFORERESET:
		config.flags ^= Config::askbeforereset;
		return true;

	case IDC_FUNCTION_SUPPRESSMENU:
		config.flags ^= Config::suppressmenu;
		if (config.flags & Config::suppressmenu)
			config.flags &= ~Config::enablemouse;
		Update(hdlg);
		return true;
	
	case IDC_FUNCTION_USEARROWFOR10:
		config.flags ^= Config::usearrowfor10;
		return true;
	
	case IDC_FUNCTION_SWAPPADBUTTONS:
		config.flags ^= Config::swappadbuttons;
		return true;

	case IDC_FUNCTION_ENABLEPAD:
		config.flags ^= Config::enablepad;
		if (config.flags & Config::enablepad)
			config.flags &= ~Config::enablemouse;
		Update(hdlg);
		return true;

	case IDC_FUNCTION_RESETF12:
		config.flags ^= Config::disablef12reset;
		return true;

	case IDC_FUNCTION_SCREENSHOT_NAME:
		config.flag2 ^= Config::genscrnshotname;
		return true;

	case IDC_FUNCTION_APPSHORTCUT:
		config.flag2 ^= Config::appshortcut;
		return true;

	case IDC_FUNCTION_COMPSNAP:
		config.flag2 ^= Config::compresssnapshot;
		return true;

	case IDC_FUNCTION_AUTORESET:		// m88-custom (M88 kai AutoReset)
		config.autoreset = !config.autoreset;
		return true;

	case IDC_FUNCTION_RESUME:			// m88-custom (M88 kai Resume)
		config.resume = !config.resume;
		return true;

	case IDC_FUNCTION_EXTDISKSOUND:		// m88-custom: DiskSoundType, 1 = headup/headdown/seek.wav when present
		config.fddsoundtype = !config.fddsoundtype;
		return true;

	case IDC_FUNCTION_DEBUGMENU:		// m88-custom: DebugMenu, shows the Debug menu on the menu bar
		config.debugmenu = !config.debugmenu;
		return true;
	}
	return false;
}

void ConfigFunction::Update(HWND hdlg)
{
	CheckDlgButton(hdlg, IDC_FUNCTION_SAVEPOS, BSTATE(config.flag2 & Config::saveposition));
	CheckDlgButton(hdlg, IDC_FUNCTION_ASKBEFORERESET, BSTATE(config.flags & Config::askbeforereset));
	CheckDlgButton(hdlg, IDC_FUNCTION_SUPPRESSMENU, BSTATE(config.flags & Config::suppressmenu));
	CheckDlgButton(hdlg, IDC_FUNCTION_USEARROWFOR10, BSTATE(config.flags & Config::usearrowfor10));
	CheckDlgButton(hdlg, IDC_FUNCTION_ENABLEPAD, BSTATE(config.flags & Config::enablepad) != 0);
	EnableWindow(GetDlgItem(hdlg, IDC_FUNCTION_SWAPPADBUTTONS), (config.flags & Config::enablepad));
	CheckDlgButton(hdlg, IDC_FUNCTION_SWAPPADBUTTONS, BSTATE(config.flags & Config::swappadbuttons));
	CheckDlgButton(hdlg, IDC_FUNCTION_RESETF12, BSTATE(!(config.flags & Config::disablef12reset)));
	CheckDlgButton(hdlg, IDC_FUNCTION_SCREENSHOT_NAME, BSTATE(config.flag2 & Config::genscrnshotname));
	CheckDlgButton(hdlg, IDC_FUNCTION_COMPSNAP, BSTATE(config.flag2 & Config::compresssnapshot));
	CheckDlgButton(hdlg, IDC_FUNCTION_APPSHORTCUT, BSTATE(config.flag2 & Config::appshortcut));
	CheckDlgButton(hdlg, IDC_FUNCTION_AUTORESET, BSTATE(config.autoreset));
	CheckDlgButton(hdlg, IDC_FUNCTION_RESUME, BSTATE(config.resume));
	CheckDlgButton(hdlg, IDC_FUNCTION_EXTDISKSOUND, BSTATE(config.fddsoundtype == 1));
	CheckDlgButton(hdlg, IDC_FUNCTION_DEBUGMENU, BSTATE(config.debugmenu));
}


// ---------------------------------------------------------------------------
//	Switch Page
//
LPCSTR ConfigSwitch::GetTemplate()
{
	return MAKEINTRESOURCE(IDD_CONFIG_SWITCHES);
}

bool ConfigSwitch::Clicked(HWND hdlg, HWND hwctl, UINT id)
{
	if (IDC_DIPSW_1H <= id && id <= IDC_DIPSW_CL)
	{
		int n = (id - IDC_DIPSW_1H) / 2;
		int s = (id - IDC_DIPSW_1H) & 1;

		if (!s)	// ON
			config.dipsw &= ~(1 << n);
		else
			config.dipsw |= 1 << n;
		return true;
	}

	switch (id)
	{
	case IDC_DIPSW_DEFAULT:
		config.dipsw = 1829;
		Update(hdlg);
		return true;
	}
	return false;
}

void ConfigSwitch::Update(HWND hdlg)
{
	for (int i=0; i<12; i++)
	{
		CheckDlgButton(hdlg, IDC_DIPSW_1L + i*2, BSTATE(0 != (config.dipsw & (1 << i))));
		CheckDlgButton(hdlg, IDC_DIPSW_1H + i*2, BSTATE(0 == (config.dipsw & (1 << i))));
	}
}

// ---------------------------------------------------------------------------
//	Env Page
//
LPCSTR ConfigEnv::GetTemplate()
{
	return MAKEINTRESOURCE(IDD_CONFIG_ENV);
}

bool ConfigEnv::Clicked(HWND hdlg, HWND hwctl, UINT id)
{
	switch (id)
	{
	case IDC_ENV_KEY98:
		config.keytype = Config::PC98;
		return true;

	case IDC_ENV_KEY101:
		config.keytype = Config::AT101;
		return true;

	case IDC_ENV_KEY106:
		config.keytype = Config::AT106;
		return true;
	}
	return false;
}

void ConfigEnv::Update(HWND hdlg)
{
	static const int item[3] = 
	{ IDC_ENV_KEY106, IDC_ENV_KEY98, IDC_ENV_KEY101 };
	CheckDlgButton(hdlg, item[(config.keytype) & 3], BSTATE(true));
}



// ---------------------------------------------------------------------------
//	ROMEO Page
//
LPCSTR ConfigROMEO::GetTemplate()
{
	return MAKEINTRESOURCE(IDD_CONFIG_ROMEO);
}

bool ConfigROMEO::Clicked(HWND hdlg, HWND hwctl, UINT id)
{
	return true;
}

void ConfigROMEO::InitSlider(HWND hdlg, UINT id, int val)
{
	SendDlgItemMessage(hdlg, id, TBM_SETLINESIZE, 0, 1);
	SendDlgItemMessage(hdlg, id, TBM_SETPAGESIZE, 0, 10);
	SendDlgItemMessage(hdlg, id, TBM_SETRANGE, TRUE, MAKELONG(0, 500));
	SendDlgItemMessage(hdlg, id, TBM_SETPOS, FALSE, val);
}

void ConfigROMEO::InitDialog(HWND hdlg)
{
	InitSlider(hdlg, IDC_ROMEO_LATENCY,    orgconfig.romeolatency);
}

void ConfigROMEO::SetActive(HWND hdlg)
{
	UpdateSlider(hdlg);
	SendDlgItemMessage(hdlg, IDC_ROMEO_LATENCY, TBM_SETRANGE, TRUE, MAKELONG(0, 500));
}

void ConfigROMEO::Apply(HWND hdlg)
{
	config.romeolatency     = SendDlgItemMessage(hdlg, IDC_ROMEO_LATENCY,     TBM_GETPOS, 0, 0);
}

void ConfigROMEO::UpdateSlider(HWND hdlg)
{
	config.romeolatency     = SendDlgItemMessage(hdlg, IDC_ROMEO_LATENCY,     TBM_GETPOS, 0, 0);
	SetText(hdlg, IDC_ROMEO_LATENCY_TEXT, config.romeolatency);
	base->_ChangeVolume(true);
}

void ConfigROMEO::SetText(HWND hdlg, int id, int val)
{
	char buf[16];
	wsprintf(buf, "%d ms", val);
	SetDlgItemText(hdlg, id, buf);
}

// ---------------------------------------------------------------------------
//	Shader Page (m88-custom)
//	librashader のプリセット (RetroArch の .slangp) の一覧。一覧で選んだものを使う (先頭の「なし」で使わない)
//
LPCSTR ConfigShader::GetTemplate()
{
	return MAKEINTRESOURCE(IDD_CONFIG_SHADER);
}

int ConfigShader::Count()
{
	// 一覧を詰める (INI で間が空いていても)。使うものの番号も合わせる
	int n = 0, sel = 0;
	for (int i = 0; i < Config::shadermax; i++)
	{
		if (!config.shaderlist[i][0])
			continue;
		if (config.shadersel == i + 1)
			sel = n + 1;
		if (n != i)
		{
			memcpy(config.shaderlist[n], config.shaderlist[i], Config::shaderpathlen);
			memset(config.shaderlist[i], 0, Config::shaderpathlen);
		}
		n++;
	}
	config.shadersel = sel;
	return n;
}

void ConfigShader::Fill(HWND hdlg)
{
	int n = Count();
	HWND hlist = GetDlgItem(hdlg, IDC_SHADER_LIST);
	SendMessage(hlist, LB_RESETCONTENT, 0, 0);
	SendMessageW(hlist, LB_ADDSTRING, 0, (LPARAM) Lang::TC(L"settings", L"(none)").c_str());	// m88-custom
	for (int i = 0; i < n; i++)
	{
		char name[Config::shaderpathlen];
		RAShader::DisplayName(config.shaderlist[i], name, sizeof(name));
		SendMessage(hlist, LB_ADDSTRING, 0, (LPARAM) name);
	}
	SendMessage(hlist, LB_SETCURSEL, config.shadersel, 0);
	ShowPath(hdlg);
}

void ConfigShader::ShowPath(HWND hdlg)
{
	int s = config.shadersel;
	SetDlgItemText(hdlg, IDC_SHADER_PATH, s > 0 ? config.shaderlist[s - 1] : "");
	int n = Count();
	EnableWindow(GetDlgItem(hdlg, IDC_SHADER_REMOVE), s > 0);
	EnableWindow(GetDlgItem(hdlg, IDC_SHADER_UP), s > 1);
	EnableWindow(GetDlgItem(hdlg, IDC_SHADER_DOWN), s > 0 && s < n);
	EnableWindow(GetDlgItem(hdlg, IDC_SHADER_ADD), n < Config::shadermax);
}

void ConfigShader::Update(HWND hdlg)
{
	Fill(hdlg);
	CheckDlgButton(hdlg, IDC_SHADER_RASTER, BSTATE(config.shaderraster));
	SetDlgItemTextW(hdlg, IDC_SHADER_DLL, Lang::TC(L"settings", RAShader::Get()		// m88-custom: either language
				   ? L"librashader.dll is loaded (used with Direct3D 11 only)"
				   : L"Put librashader.dll (32-bit) next to M88.exe").c_str());
}

BOOL ConfigShader::Command(HWND hdlg, HWND hwctl, UINT nc, UINT id)
{
	if (id == IDC_SHADER_LIST && nc == LBN_SELCHANGE)
	{
		int s = (int) SendDlgItemMessage(hdlg, IDC_SHADER_LIST, LB_GETCURSEL, 0, 0);
		if (s >= 0)
		{
			config.shadersel = s;
			ShowPath(hdlg);
			base->PageChanged(hdlg);
		}
		return TRUE;
	}
	return FALSE;
}

bool ConfigShader::Clicked(HWND hdlg, HWND hwctl, UINT id)
{
	int n = Count();
	int s = config.shadersel;
	switch (id)
	{
	case IDC_SHADER_RASTER:
		config.shaderraster = IsDlgButtonChecked(hdlg, IDC_SHADER_RASTER) == BST_CHECKED;
		return true;

	case IDC_SHADER_ADD:
		{
			if (n >= Config::shadermax)
				return false;
			char path[Config::shaderpathlen] = "";
			OPENFILENAME ofn;
			memset(&ofn, 0, sizeof(ofn));
			ofn.lStructSize = sizeof(ofn);
			ofn.hwndOwner = hdlg;
			// m88-custom: either language
			std::string filter = std::string(Lang::T("Shader presets (*.slangp)")) + '\0' + "*.slangp" + '\0'
							   + Lang::T("All files (*.*)") + '\0' + "*.*" + '\0';
			ofn.lpstrFilter = filter.c_str();
			ofn.lpstrFile = path;
			ofn.nMaxFile = sizeof(path);
			ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
			if (!GetOpenFileName(&ofn))
				return false;
			memset(config.shaderlist[n], 0, Config::shaderpathlen);
			strncpy(config.shaderlist[n], path, Config::shaderpathlen - 1);
			config.shadersel = n + 1;		// 足したものを使う
			Fill(hdlg);
		}
		return true;

	case IDC_SHADER_REMOVE:
		if (s < 1)
			return false;
		memset(config.shaderlist[s - 1], 0, Config::shaderpathlen);
		config.shadersel = 0;
		Fill(hdlg);
		return true;

	case IDC_SHADER_UP:
	case IDC_SHADER_DOWN:
		{
			int t = id == IDC_SHADER_UP ? s - 1 : s + 1;
			if (s < 1 || t < 1 || t > n)
				return false;
			char tmp[Config::shaderpathlen];
			memcpy(tmp, config.shaderlist[s - 1], Config::shaderpathlen);
			memcpy(config.shaderlist[s - 1], config.shaderlist[t - 1], Config::shaderpathlen);
			memcpy(config.shaderlist[t - 1], tmp, Config::shaderpathlen);
			config.shadersel = t;
			Fill(hdlg);
		}
		return true;
	}
	return false;
}
