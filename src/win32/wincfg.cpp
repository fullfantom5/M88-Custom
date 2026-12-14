// ---------------------------------------------------------------------------
//  M88 - PC-8801 emulator
//	Copyright (C) cisc 1998, 2000.
// ---------------------------------------------------------------------------
//	$Id: wincfg.cpp,v 1.8 2003/05/12 22:26:35 cisc Exp $

#include "headers.h"
#include "resource.h"
#include "wincfg.h"
#include "addonpage.h"
#include "misc.h"
#include "messages.h"
#include "lang.h"		// m88-custom

using namespace PC8801;

WinConfig* WinConfig::instance = 0;

// ---------------------------------------------------------------------------
//	構築/消滅
//
WinConfig::WinConfig()
: pplist(0), npages(0),
  ccpu(config, orgconfig),
  cscrn(config, orgconfig),
  csound(config, orgconfig),
  cvol(config, orgconfig),
  cfunc(config, orgconfig),
  cswitch(config, orgconfig),
  cenv(config, orgconfig),
  cshader(config, orgconfig),
  cromeo(config, orgconfig)
{
	page = 0;
	hwndps = 0;
	live = 0;

	Add(&ccpu);
	Add(&cscrn);
	Add(&csound);
	Add(&cvol);
	Add(&cswitch);
	Add(&cfunc);
	Add(&cenv);
	Add(&cshader);		// m88-custom
	Add(&cromeo);
	instance = this;
}

WinConfig::~WinConfig()
{
	propsheets.clear();
	instance = 0;
}

// ---------------------------------------------------------------------------
//	設定ダイアログの実行
//
bool WinConfig::Show(HINSTANCE hinstance, HWND hwnd, Config* conf)
{
	if (!hwndps)
	{
		orgconfig = config = *conf;
		live = conf;			// m88-custom: Apply merges into it
		hinst = hinstance;
		hwndparent = hwnd;

		PROPSHEETHEADER psh;
		PROPSHEETPAGE* psp = new PROPSHEETPAGE[propsheets.size()];
		if (!psp)
			return false;

		ccpu.Init(hinst);
		cscrn.Init(hinst);
		csound.Init(hinst);
		cvol.Init(hinst);
		cfunc.Init(hinst);
		cswitch.Init(hinst);
		cenv.Init(hinst);
		cshader.Init(hinst);
		cromeo.Init(hinst);

		// 拡張モジュールの場合、headerのバージョンによって PROPSHEETPAGE のサイズが違ったりする
		PROPSHEETPAGE tmppage[2];	// 2個分確保するのは、拡張側の PROPSHEETPAGE のサイズが 
									// M88 の PROPSHEETPAGE より大きいケースに備えている

		int i=0;
		for (PropSheets::iterator n = propsheets.begin(); n != propsheets.end() && i < MAXPROPPAGES; ++n)
		{
			memset(tmppage, 0, sizeof(tmppage));
			tmppage[0].dwSize = sizeof(PROPSHEETPAGE);

			if ((*n)->Setup(this, tmppage))
			{
				memcpy(&psp[i], tmppage, sizeof(PROPSHEETPAGE));
				psp[i].dwSize = sizeof(PROPSHEETPAGE);
				if (psp[i].hInstance != hinst)		// m88-custom: an add-on's page (addonpage.cpp)
					AddonPageWrap(&psp[i]);
				i++;
			}
		}

		if (i > 0)
		{
			memset(&psh, 0, sizeof(psh));
#if _WIN32_IE > 0x200
			psh.dwSize = PROPSHEETHEADER_V1_SIZE;
#else
			psh.dwSize = sizeof(psh);
#endif
			psh.dwFlags = PSH_PROPSHEETPAGE | PSH_MODELESS; 
			psh.hwndParent = hwndparent;
			psh.hInstance = hinst;
			psh.pszCaption = "設定";
			psh.nPages = i;
			psh.nStartPage = Min(page, i-1);
			psh.ppsp = psp;
			psh.pfnCallback = (PFNPROPSHEETCALLBACK) (void*)PropProcGate;

			hwndps = (HWND) PropertySheet(&psh);
			if (hwndps && hwndps != (HWND) -1)
				Lang::TranslateWindow(hwndps, L"settings");		// m88-custom: the title, the tabs and the buttons
		}
		delete[] psp;
	}
	else
	{
		SetFocus(hwndps);
	}
	return false;
}

// m88-custom: the next Show starts on the Shader page; an open sheet turns to it
void WinConfig::SelectShaderPage()
{
	for (PropSheets::iterator i = propsheets.begin(); i != propsheets.end(); ++i)
	{
		if (*i == &cshader)
		{
			page = int(i - propsheets.begin());
			if (hwndps)
				PropSheet_SetCurSel(hwndps, 0, page);
			break;
		}
	}
}

void WinConfig::Close()
{
	if (hwndps)
	{
		DestroyWindow(hwndps);
		hwndps = 0;
	}
}

// ---------------------------------------------------------------------------
//	PropSheetProc
//
bool WinConfig::ProcMsg(MSG& msg)
{
	if (hwndps)
	{
		if (PropSheet_IsDialogMessage(hwndps, &msg))
		{
			if (!PropSheet_GetCurrentPageHwnd(hwndps))
				Close();
			return true;
		}
	}
	return false;
}

int WinConfig::PropProc(HWND hwnd, UINT m, LPARAM)
{
	switch (m)
	{
	case PSCB_INITIALIZED:
		hwndps = hwnd;
		break;
	}
	return 0;
}

int CALLBACK WinConfig::PropProcGate
(HWND hwnd, UINT m, LPARAM l)
{
	if (instance) {
		return instance->PropProc(hwnd, m, l);
	} else {
		return 0;
	}
}

// ---------------------------------------------------------------------------

bool IFCALL WinConfig::Add(IConfigPropSheet* sheet)
{
	propsheets.push_back(sheet);
//	propsheets.insert(propsheets.begin(), sheet);
	return true;
}

bool IFCALL WinConfig::Remove(IConfigPropSheet* sheet)
{
	PropSheets::iterator i = find(propsheets.begin(), propsheets.end(), sheet);
	if (i != propsheets.end())
	{
		propsheets.erase(i);
		return true;
	}
	return false;
}

bool IFCALL WinConfig::PageSelected(IConfigPropSheet* sheet)
{
	PropSheets::iterator i = find(propsheets.begin(), propsheets.end(), sheet);
	if (i == propsheets.end())
	{
		page = 0;
		return false;
	}
	page = i - propsheets.begin();
	return true;
}

bool IFCALL WinConfig::PageChanged(HWND hdlg)
{
	if (hwndps)
		PropSheet_Changed( hwndps, hdlg );
	return true;
}

// m88-custom: only the settings changed here go back. The menus change settings too while this sheet is
// open (Always on top, snapping, F11/F12...), and copying back the whole copy made when it opened undid
// them. Each 4-byte field changed here is taken whole; the flag words bit by bit (menus and pages share them)
bool IFCALL WinConfig::Apply()
{
	if (live)
	{
		static_assert(sizeof(Config) % 4 == 0, "Config is a list of 4-byte fields");
		Config merged = *live;
		const uint32* d = (const uint32*) &config;
		const uint32* o = (const uint32*) &orgconfig;
		uint32* m = (uint32*) &merged;
		for (size_t i = 0; i < sizeof(Config) / 4; i++)
			if (d[i] != o[i])
				m[i] = d[i];
		int f = config.flags ^ orgconfig.flags, f2 = config.flag2 ^ orgconfig.flag2;
		merged.flags = (live->flags & ~f) | (config.flags & f);
		merged.flag2 = (live->flag2 & ~f2) | (config.flag2 & f2);
		config = merged;
	}
	orgconfig = config;
	// m88-custom: sent, not posted. Every page that was opened gets PSN_APPLY and comes here; a posted
	// message left live unchanged for the next page, whose merge then undid the changes
	SendMessage(hwndparent, WM_M88_APPLYCONFIG, (WPARAM) &config, 0);
	return true;
}

void IFCALL WinConfig::_ChangeVolume(bool current)
{
	PostMessage(hwndparent, 
				WM_M88_CHANGEVOLUME, 
				(WPARAM) (current ? &config : &orgconfig), 
				0);
}

