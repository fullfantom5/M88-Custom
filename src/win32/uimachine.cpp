// ---------------------------------------------------------------------------
//	M88-Custom: machine presets, Control -> Machine. See machine.h and docs/machine-presets.md
// ---------------------------------------------------------------------------
//	The INI keeps the selection ("Machine" in M88p2 for Windows: a model id, or "custom") and the
//	user's Custom set ([Custom]). The live settings stay where they always were; a model only
//	overrides the few settings it owns (Machine::Apply). Picking a model or Custom power-cycles the
//	machine with that model's ROMs (bios\<id>\ first, then the shared bios folder).

#include "headers.h"
#include "resource.h"
#include "ui.h"
#include "status.h"
#include "pc88/romdir.h"
#include "apiserver.h"
#include "apijson.h"
#include "lang.h"

extern char m88ini[MAX_PATH];

using namespace PC8801;

static const char* machinekey = "Machine";
static const char* appname = "M88p2 for Windows";

void WinUI::SetMachineROMDir(const char* id)
{
	char dir[MAX_PATH];
	Machine::ModelDir(biosdir, id, dir, sizeof(dir));
	ROMDir::SetModelDir(dir);
	strncpy_s(machinerom, sizeof(machinerom), id ? id : "", _TRUNCATE);
}

// at startup, after UseCustomFolders (biosdir) and before the core reads the ROMs
void WinUI::InitMachine()
{
	char id[32];
	GetPrivateProfileString(appname, machinekey, "", id, sizeof(id), m88ini);
	machine = id[0] ? Machine::Find(id) : Machine::custom;
	config.machine = machine;
	Machine::LoadCustom(&customset, m88ini);
	if (!customset.valid)
	{
		// the first start with presets: today's settings become Custom, so nothing changes
		Machine::Take(&customset, config, "");
		Machine::SaveCustom(customset, m88ini);
	}
	// once: an empty ROM folder for each model in the ROM folder (bios\<id>\), ready for its own ROMs.
	// An empty one changes nothing (Machine::ModelDir needs a .rom in it), and one the user deletes
	// stays deleted (MachineFolders=1)
	if (!GetPrivateProfileInt(appname, "MachineFolders", 0, m88ini) && biosdir[0])
	{
		for (int i = 0; i < Machine::Count(); i++)
		{
			char dir[MAX_PATH];
			_snprintf_s(dir, sizeof(dir), _TRUNCATE, "%s\\%s", biosdir, Machine::Get(i).id);
			CreateDirectory(dir, 0);		// does nothing if it's already there
		}
		WritePrivateProfileString(appname, "MachineFolders", "1", m88ini);
	}
	if (machine == Machine::custom)
		SetMachineROMDir(customset.romfolder);
	else
	{
		const Machine::Model& m = Machine::Get(machine);
		if (!Machine::Matches(m, config))
			Machine::Apply(m, &config, false);		// the INI was changed by hand
		SetMachineROMDir(m.id);
	}
}

void WinUI::SaveMachine()
{
	if (machine == Machine::custom)
	{
		Machine::Take(&customset, config, machinerom);
		Machine::SaveCustom(customset, m88ini);
	}
	WritePrivateProfileString(appname, machinekey,
		machine == Machine::custom ? "custom" : Machine::Get(machine).id, m88ini);
}

// false: the user cancelled (nothing changed)
bool WinUI::SelectMachine(int idx, bool ask)
{
	if (idx == machine)
		return true;

	char msg[1024];
	if (idx == Machine::custom)
	{
		_snprintf_s(msg, sizeof(msg), _TRUNCATE,
			"Switch to your Custom settings?\n\n"
			"The machine is switched off and on again: memory is cleared, the disks stay in their drives.");
	}
	else
	{
		const Machine::Model& m = Machine::Get(idx);
		char dir[MAX_PATH], missing[256];
		Machine::ModelDir(biosdir, m.id, dir, sizeof(dir));
		Machine::MissingROMs(m, dir, biosdir, missing, sizeof(missing));
		char roms[MAX_PATH + 128];
		if (dir[0])
			_snprintf_s(roms, sizeof(roms), _TRUNCATE, "ROMs: %s, then the shared bios folder.", dir);
		else
			_snprintf_s(roms, sizeof(roms), _TRUNCATE,
				"ROMs: the shared bios folder (put this model's own ROMs in bios\\%s).", m.id);
		_snprintf_s(msg, sizeof(msg), _TRUNCATE,
			"Switch to the %s?\n\n"
			"The machine is switched off and on again: memory is cleared, the disks stay in their drives.\n\n"
			"%s%s%s%s",
			m.name, roms,
			missing[0] ? "\n\nNot found for this model: " : "", missing,
			missing[0] ? ". It starts without them." : "");
	}
	if (ask)
	{
		SetGUIFlag(true);
		int res = MessageBox(hwnd, msg, "Machine", MB_ICONQUESTION | MB_OKCANCEL);
		SetGUIFlag(false);
		if (res != IDOK)
			return false;
	}

	// leaving Custom keeps it, as it is now
	if (machine == Machine::custom)
	{
		Machine::Take(&customset, config, machinerom);
		Machine::SaveCustom(customset, m88ini);
	}
	if (idx == Machine::custom)
	{
		Machine::Restore(customset, &config);
		SetMachineROMDir(customset.romfolder);
	}
	else
	{
		Machine::Apply(Machine::Get(idx), &config, true);
		SetMachineROMDir(Machine::Get(idx).id);
	}
	machine = idx;
	config.machine = machine;
	gameinfoswapfrom = gameinfonone;		// the user's own choice now
	WritePrivateProfileString(appname, machinekey,
		machine == Machine::custom ? "custom" : Machine::Get(machine).id, m88ini);
	MachineReload();
	return true;
}

void WinUI::MachineReload()
{
	gameinforeload = false;
	ApplyConfig();
	// the ROMs are opened by name from the shared bios folder: make sure that's the current one
	char cwd[MAX_PATH];
	GetCurrentDirectory(MAX_PATH, cwd);
	SetCurrentDirectory(biosdir);
	ApiKeysClear();
	keyif.ApplyConfig(&config);
	core.ApplyConfig(&config);
	core.PowerCycle(true);
	ApiOnReset(true);
	SetCurrentDirectory(cwd);
}

// ---------------------------------------------------------------------------
//	Game info and the ROMs. M88's BASIC mode is only the DIP switch the BASIC ROM reads; the
//	PC-8801's and mkII's N88.rom have no V1H or V2 code and ignore it, so a game set to V2 on them
//	(Custom made from one of those models keeps its ROM folder) finds V1 BASIC. When Game info sets
//	a mode the ROMs in use don't have, and they are those two models' own (bios\8801, bios\mkII),
//	it switches to the SR (the FH when it also sets 8 MHz), as if picked in Control -> Machine,
//	without asking. Restore my settings, a disk the database doesn't know and exit put the machine back.

int WinUI::GameInfoROMModel()
{
	int m = Machine::Find(machinerom);
	if (m == Machine::custom)
		return m;
	char dir[MAX_PATH];
	Machine::ModelDir(biosdir, machinerom, dir, sizeof(dir));
	return dir[0] ? m : Machine::custom;		// an empty model folder: the shared ROMs are used
}

// a model folder's ROMs have that model's modes; the shared folder's are taken as a PC-8801's or
// mkII's when N88_1-3 aren't there, else as any
uint WinUI::GameInfoROMModes(const char** name)
{
	int rm = GameInfoROMModel();
	if (rm != Machine::custom)
	{
		*name = Machine::Get(rm).name;
		return Machine::Get(rm).modes;
	}
	*name = "shared bios folder";
	return Machine::HasV2ROMs(biosdir, biosdir) ? 0 : Machine::preSR;
}

int WinUI::GameInfoROMs8001()
{
	return (core.IsN80Supported() ? GameDB::mode_n80 : 0) | (core.IsN80V2Supported() ? GameDB::mode_n80sr : 0);
}

int WinUI::GameInfoSwapModel(int clock)
{
	int to = Machine::Find(clock > 40 ? "FH" : "SR");
	char dir[MAX_PATH];
	Machine::ModelDir(biosdir, Machine::Get(to).id, dir, sizeof(dir));
	return Machine::HasV2ROMs(dir, biosdir) ? to : Machine::custom;
}

// only from ROMs without V1H and V2 (the PC-8801's, the mkII's), and only to ROMs that have them
int WinUI::GameInfoSwapTarget(int basicmode, int clock)
{
	const char* name;
	uint modes = GameInfoROMModes(&name);
	uint bit = Machine::ModeBit(Config::BASICMode(basicmode));
	if (!bit || !modes || (modes & bit) || modes != Machine::preSR)
		return Machine::custom;
	return GameInfoSwapModel(clock);
}

bool WinUI::GameInfoFitROMs(int basicmode, int clock)
{
	int to = GameInfoSwapTarget(basicmode, clock);
	if (to == Machine::custom)
		return false;
	const char* fromname;
	GameInfoROMModes(&fromname);
	if (gameinfoswapfrom == gameinfonone)
	{
		gameinfoswapfrom = machine;
		if (machine == Machine::custom)
		{
			// Custom is kept as the user has it: their mode and clock, not the game's
			Machine::Take(&customset, config, machinerom);
			if (gameinfosaved)
				customset.basicmode = gameinfomode, customset.clock = gameinfoclock;
			Machine::SaveCustom(customset, m88ini);
		}
	}
	const Machine::Model& m = Machine::Get(to);
	Machine::Apply(m, &config, false);		// its hardware; the mode and clock stay (it has them)
	SetMachineROMDir(m.id);
	machine = to;
	config.machine = machine;
	gameinfoswapto = to;
	gameinforeload = true;
	// not written to the INI: exit (SaveMachine) writes the user's machine, and a crash leaves it as it was
	statusdisplay.Show(80, 5000, "Game info: the %s's ROMs have no V1H or V2 BASIC, switched to the %s", fromname, m.name);
	return true;
}

bool WinUI::GameInfoRestoreROMs()
{
	if (gameinfoswapfrom == gameinfonone)
		return false;
	int from = gameinfoswapfrom;
	gameinfoswapfrom = gameinfonone;
	if (machine != gameinfoswapto)
		return false;
	// the mode and clock are the caller's to set
	int mode = config.basicmode, clock = config.clock;
	if (from == Machine::custom)
	{
		Machine::Restore(customset, &config);
		SetMachineROMDir(customset.romfolder);
	}
	else
	{
		Machine::Apply(Machine::Get(from), &config, false);
		SetMachineROMDir(Machine::Get(from).id);
		mode = config.basicmode, clock = config.clock;	// ones that model has
	}
	config.basicmode = Config::BASICMode(mode), config.clock = clock;
	machine = from;
	config.machine = machine;
	gameinforeload = true;
	return true;
}

// the PC-8001mkII and mkII SR ran at 4 MHz, and their BASIC counts the delay before a held key repeats in
// passes of its keyboard loop, not in time: at 8 MHz an ordinary key press in N80SR types the letter twice
// or more. So choosing one of their modes sets 4 MHz, and leaving for a PC-8801 mode puts back the clock
// from before (kept in the INI, as M88 may be closed in between). 8 MHz can still be chosen after it
static const char clockbefore8001[] = "ClockBeforeN80";

void WinUI::SelectBASICMode(Config::BASICMode mode)
{
	bool was = Is8001Mode(config.basicmode), is = Is8001Mode(mode);
	config.basicmode = mode;
	if (is && !was)
	{
		char buf[16];
		wsprintf(buf, "%d", config.clock);
		bool faster = config.clock > 40;
		WritePrivateProfileString(appname, clockbefore8001, faster ? buf : 0, m88ini);
		if (faster)
		{
			config.clock = 40;
			statusdisplay.Show(80, 5000, "%s mode: 4 MHz, as on the real machine", mode == Config::N80V2 ? "N80SR" : "N80");
		}
	}
	else if (was && !is)
		RestoreClockAfter8001();
}

void WinUI::RestoreClockAfter8001()
{
	int clock = GetPrivateProfileInt(appname, clockbefore8001, 0, m88ini);
	if (clock > 40 && clock <= 1000 && config.clock == 40)
		config.clock = clock;
	WritePrivateProfileString(appname, clockbefore8001, 0, m88ini);
}

// called before a changed setting is applied. True when the settings fit the selected model
// (or Custom is selected); otherwise asks, then either makes the settings Custom or undoes them
bool WinUI::MachineGuard()
{
	if (!machineready || inguard || machine == Machine::custom)
		return true;
	const Machine::Model& m = Machine::Get(machine);
	if (Machine::Matches(m, config))
		return true;
	// a PC-8001mkII's or SR's mode that Game info set for a game: no PC-8801 has it, and the user's
	// own comes back with the next disk, Restore my settings or exit
	if (gameinfosaved && config.basicmode == gameinfoautomode && (GameDB::ModeBit(config.basicmode) & GameDB::mode_pc8001))
	{
		Config c = config;
		c.basicmode = m.defmode;
		if (Machine::Matches(m, c))
			return true;
	}

	inguard = true;
	char msg[512];
	_snprintf_s(msg, sizeof(msg), _TRUNCATE,
		"This setting doesn't match the %s.\n\n"
		"Replace your Custom settings with these, and switch to Custom?\n\n"
		"Yes: these become your Custom settings.\n"
		"No: stay on the %s; the change is undone.",
		m.name, m.name);
	SetGUIFlag(true);
	int res = MessageBox(hwnd, msg, "Machine", MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2);
	SetGUIFlag(false);
	if (res == IDYES)
	{
		// Custom keeps this model's ROM folder, so the ROMs in use don't change
		Machine::Take(&customset, config, machinerom);
		Machine::SaveCustom(customset, m88ini);
		machine = Machine::custom;
		config.machine = machine;
		gameinfoswapfrom = gameinfonone;
		WritePrivateProfileString(appname, machinekey, "custom", m88ini);
	}
	else
	{
		bool was = Is8001Mode(config.basicmode);
		Machine::Apply(m, &config, false);
		if (was && !Is8001Mode(config.basicmode) && m.can8mhz)
			RestoreClockAfter8001();
	}
	inguard = false;
	return res == IDYES;
}

// the submenu that holds Custom: the models above it, ticked, with the ROMs each one lacks
static HMENU FindMenuWith(HMENU hmenu, UINT id)
{
	int n = GetMenuItemCount(hmenu);
	for (int i = 0; i < n; i++)
	{
		if (GetMenuItemID(hmenu, i) == id)
			return hmenu;
		HMENU sub = GetSubMenu(hmenu, i);
		if (sub)
		{
			HMENU r = FindMenuWith(sub, id);
			if (r)
				return r;
		}
	}
	return 0;
}

void WinUI::UpdateMachineMenu(HMENU hmenu)
{
	HMENU hm = FindMenuWith(hmenu, IDM_MACHINE_CUSTOM);
	if (!hm)
		return;
	while (GetMenuItemCount(hm) > 0 && GetMenuItemID(hm, 0) != IDM_MACHINE_CUSTOM)
		DeleteMenu(hm, 0, MF_BYPOSITION);

	// a model M88 can't start with (no N88-BASIC or no font, the shared folder included) is greyed;
	// one running another model's BASIC (an empty folder borrowing the shared ROMs) says whose
	PublishMachineROMs();
	int n = Machine::Total(), at = 0;
	for (int i = 0; i < n; i++)
	{
		if (i == Machine::Count())			// the pseudo BIOS, apart from the models
			InsertMenu(hm, at++, MF_BYPOSITION | MF_SEPARATOR, 0, 0);
		const Machine::Model& m = Machine::Get(i);
		Machine::ROMStatus st;
		Machine::GetROMStatus(m.id, &m, &st);
		std::wstring note = Machine::ROMNote(st, &m), text;
		for (const char* p = m.name; *p; p++)
			text += wchar_t((unsigned char) *p);
		if (!note.empty())
			text += L"\t" + note;
		UINT flags = MF_STRING | (i == machine ? MF_CHECKED : MF_UNCHECKED) | (st.canstart ? 0 : MF_GRAYED);
		InsertMenuW(hm, at++, MF_BYPOSITION | flags, IDM_MACHINE_FIRST + i, text.c_str());
	}
	InsertMenu(hm, at, MF_BYPOSITION | MF_SEPARATOR, 0, 0);
	// Custom: the ROMs it uses, named
	Machine::ROMStatus st;
	Machine::GetROMStatus(Machine::CustomROMFolder(), 0, &st);
	std::wstring text = Lang::TW("&Custom") + L"\t" + Machine::ROMNote(st, 0);
	ModifyMenuW(hm, IDM_MACHINE_CUSTOM, MF_BYCOMMAND | MF_STRING | (st.canstart ? 0 : MF_GRAYED), IDM_MACHINE_CUSTOM, text.c_str());
	CheckMenuItem(hm, IDM_MACHINE_CUSTOM, machine == Machine::custom ? MF_CHECKED : MF_UNCHECKED);
}

// what Machine's ROM checks need from here: the shared folder, and the one Custom uses (the running
// one while Custom is on, else the one it was left with)
void WinUI::PublishMachineROMs()
{
	Machine::SetBiosRoot(biosdir);
	Machine::SetCustomROMFolder(machine == Machine::custom ? machinerom : customset.romfolder);
}

// ---------------------------------------------------------------------------
//	GET /machine: the selected machine and the list. POST {"id": "MA"} (or "custom") switches
//	to it without asking, as the menu does after OK (a power cycle)
//
void WinUI::ApiMachine(ApiCall* call)
{
	const ApiRequest& req = *call->req;
	ApiResponse& res = *call->res;
	if (req.method == "POST")
	{
		JsonValue body;
		std::string err;
		if (!JsonValue::Parse(req.body.data(), req.body.size(), &body, &err) || !body.IsObject())
			return res.Error(400, "bad_request", err.empty() ? "request body must be a JSON object" : err.c_str());
		const JsonValue* iv = body.Find("id");
		if (!iv || iv->type != JsonValue::t_string)
			return res.Error(400, "bad_request", "give id: a model id from GET /machine, or \"custom\"");
		int idx = Machine::Find(iv->str.c_str());
		if (idx == Machine::custom && _stricmp(iv->str.c_str(), "custom"))
			return res.Error(400, "bad_request", "unknown machine id");
		SelectMachine(idx, false);
	}
	else if (req.method != "GET")
		return res.Error(405, "method_not_allowed", "use POST (or GET to read)");

	JsonWriter w;
	w.BeginObject();
	w.Key("machine").Str(machine == Machine::custom ? "custom" : Machine::Get(machine).id);
	w.Key("romfolder").Str(ROMDir::GetModelDir());
	// each with what its ROMs give, as the menu shows it (the note in English)
	PublishMachineROMs();
	auto note = [](const Machine::ROMStatus& st, const Machine::Model* m)
	{
		std::wstring w = Machine::ROMNote(st, m);
		std::string s(w.size() * 3 + 1, 0);
		s.resize(WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), &s[0], int(s.size()), 0, 0));
		return s;
	};
	w.Key("models").BeginArray();
	for (int i = 0; i < Machine::Total(); i++)
	{
		const Machine::Model& m = Machine::Get(i);
		char dir[MAX_PATH];
		Machine::ModelDir(biosdir, m.id, dir, sizeof(dir));
		Machine::ROMStatus st;
		Machine::GetROMStatus(m.id, &m, &st);
		w.BeginObject().Key("id").Str(m.id).Key("name").Str(m.name)
			.Key("folder").Str(dir).Key("missing").Str(st.missing)
			.Key("can_start").Bool(st.canstart).Key("own_basic").Bool(st.ownbasic).Key("basic_of").Str(st.basicof)
			.Key("note").Str(note(st, &m)).EndObject();
	}
	w.EndArray();
	{
		Machine::ROMStatus st;
		Machine::GetROMStatus(Machine::CustomROMFolder(), 0, &st);
		w.Key("custom").BeginObject().Key("romfolder").Str(st.source).Key("can_start").Bool(st.canstart)
			.Key("basic_of").Str(st.basicof).Key("note").Str(note(st, 0)).EndObject();
	}
	w.EndObject();
	res.Json(w.Get());
}
