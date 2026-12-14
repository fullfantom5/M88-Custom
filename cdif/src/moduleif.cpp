//	$Id: moduleif.cpp,v 1.2 1999/11/26 10:12:48 cisc Exp $

#include "headers.h"
#include "if/ifcommon.h"
#include "if/ifguid.h"
#include "cdif.h"
#include "config.h"

#define EXTDEVAPI	__declspec(dllexport)

using namespace PC8801;

static HINSTANCE hinst;

// ---------------------------------------------------------------------------

enum SpecialPort
{
	pint0 = 0x100, 
	pint1, pint2, pint3, pint4, pint5, pint6, pint7,
	pres,			// reset
	pirq,			// IRQ
	piack,			// interrupt acknowledgement
	vrtc,			// vertical retrace
	popnio,			// OPN の入出力ポート 1
	popnio2,		// OPN の入出力ポート 2 (連番)
	portend
};

// ---------------------------------------------------------------------------

// m88-custom: also the drive's image for M88's menus (ICDImage)
class CDROMModule : public IModule, public ICDImage
{
public:
	CDROMModule();
	~CDROMModule() {}

	bool Init(ISystem* system);
	void IFCALL Release();
	void* IFCALL QueryIF(REFIID iid);

	bool IFCALL Mount(const char* path);
	const char* IFCALL GetPath();
	int IFCALL GetNumTracks();
	void IFCALL SetVolume(int db) { cdif.GetCDROM()->GetPlayer()->SetVolume(db); }
	int IFCALL GetPeak() { return cdif.GetCDROM()->GetPlayer()->GetMeter(); }
	void IFCALL SetWait(bool w) { cdif.SetWait(w); }
	bool IFCALL GetWait() { return cdif.GetWait(); }

private:
	CDIF cdif;
	ConfigCDIF cfg;
	
	ISystem* sys;
	IIOBus* bus;
	IConfigPropBase* pb;
};

CDROMModule::CDROMModule()
: cdif(DEV_ID('c', 'd', 'i', 'f'))
{
	cfg.Init(hinst);
}

bool CDROMModule::Init(ISystem* _sys)
{
	IDMAAccess* dmac;

	sys = _sys;

	// m88-custom: [CDIF] in M88's ini. Image= is the disc image (.cue, .ccd, .iso) in the drive;
	// Drive=1 uses a real CD-ROM drive as before
	char ini[MAX_PATH], image[MAX_PATH];
	GetModuleFileName(0, ini, MAX_PATH);
	char* dot = strrchr(ini, '.');
	if (dot && !strchr(dot, '\\'))
		strcpy(dot, ".ini");
	GetPrivateProfileString("CDIF", "Image", "", image, MAX_PATH, ini);
	bool usedrive = GetPrivateProfileInt("CDIF", "Drive", 0, ini) != 0;
	cdif.SetWait(GetPrivateProfileInt("CDIF", "Wait", 1, ini) != 0);		// the drive's time (1x)
	IScheduler* sched = (IScheduler*) sys->QueryIF(M88IID_Scheduler);
	ISoundControl* sc = (ISoundControl*) sys->QueryIF(M88IID_SoundControl);
	
	bus = (IIOBus*) sys->QueryIF(M88IID_IOBus1);
	dmac = (IDMAAccess*) sys->QueryIF(M88IID_DMA);
	pb = (IConfigPropBase*) sys->QueryIF(M88IID_ConfigPropBase);
	if (!bus || !dmac || !pb) return false;

	const static IIOBus::Connector c_cdif[] =
	{
		{ pres,  IIOBus::portout, CDIF::reset },
		{ 0x90,  IIOBus::portout, CDIF::out90 },
		{ 0x91,  IIOBus::portout, CDIF::out91 },
		{ 0x94,  IIOBus::portout, CDIF::out94 },
		{ 0x97,  IIOBus::portout, CDIF::out97 },
		{ 0x98,  IIOBus::portout, CDIF::out98 },
		{ 0x99,  IIOBus::portout, CDIF::out99 },
		{ 0x9f,  IIOBus::portout, CDIF::out9f },
		{ 0x90,  IIOBus::portin,  CDIF::in90 },
		{ 0x91,  IIOBus::portin,  CDIF::in91 },
		{ 0x92,  IIOBus::portin,  CDIF::in92 },
		{ 0x93,  IIOBus::portin,  CDIF::in93 },
		{ 0x96,  IIOBus::portin,  CDIF::in96 },
		{ 0x98,  IIOBus::portin,  CDIF::in98 },
		{ 0x99,  IIOBus::portin,  CDIF::in99 },
		{ 0x9b,  IIOBus::portin,  CDIF::in9b },
		{ 0x9d,  IIOBus::portin,  CDIF::in9d },
		{ 0, 0, 0 }
	};
	static const IIOBus::Connector c_none[] = { { 0, 0, 0 } };
	if (!cdif.Init(dmac, !usedrive, image, sc, sched) || !bus->Connect(&cdif, c_cdif))
		return false;
	bus->Connect(cdif.GetDriveState(), c_none);		// m88-custom: the drive's state in snapshots
	cdif.Enable(true);
	pb->Add(&cfg);
	
	return true;
}

void* CDROMModule::QueryIF(REFIID iid)
{
	// (a real drive, Drive=1, has no image to change)
	if (iid == M88IID_CDImage && cdif.GetCDROM()->IsImage())
		return static_cast<ICDImage*>(this);
	return 0;
}

bool CDROMModule::Mount(const char* path)
{
	return cdif.GetCDROM()->Mount(path);
}

const char* CDROMModule::GetPath()
{
	CDImage* img = cdif.GetCDROM()->GetImage();
	return img->IsOpen() ? img->GetPath() : "";
}

int CDROMModule::GetNumTracks()
{
	return cdif.GetCDROM()->GetImage()->GetNumTracks();
}

void CDROMModule::Release()
{
	cdif.GetCDROM()->GetPlayer()->Disconnect();
	if (bus)
	{
		bus->Disconnect(cdif.GetDriveState());
		bus->Disconnect(&cdif);
	}
	if (pb)
		pb->Remove(&cfg);
	delete this;
}

// ---------------------------------------------------------------------------

//	Module を作成
extern "C" EXTDEVAPI IModule* __cdecl M88CreateModule(ISystem* system)
{
	CDROMModule* module = new CDROMModule;
	
	if (module)
	{
		if (module->Init(system))
			return module;
		delete module;
	}
	return 0;
}

BOOL APIENTRY DllMain(HANDLE hmod, DWORD rfc, LPVOID)
{
	switch (rfc)
	{
	case DLL_PROCESS_ATTACH:
		hinst = (HINSTANCE) hmod;
		break;
	
	case DLL_THREAD_ATTACH:
		break;
	
	case DLL_THREAD_DETACH:
		break;
	
	case DLL_PROCESS_DETACH:
		break;
	}
	return true;
}
