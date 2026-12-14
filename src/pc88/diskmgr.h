// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	Copyright (C) cisc 1999.
// ---------------------------------------------------------------------------
//	$Id: diskmgr.h,v 1.8 1999/06/19 14:06:22 cisc Exp $

#pragma once

#include <string>
#include "floppy.h"
#include "file.h"
#include "fdu.h"
#include "critsect.h"
#include "schedule.h"

namespace D88
{
	struct ImageHeader
	{
		char title[17];
		uint8 reserved[9];
		uint8 readonly;
		uint8 disktype;
		uint32 disksize;
		uint32 trackptr[164];
	};

	struct SectorHeader
	{
		FloppyDisk::IDR id;
		uint16 sectors;
		uint8 density;
		uint8 deleted;
		uint8 status;
		uint8 reserved[5];
		uint16 length;
	};
}

// ---------------------------------------------------------------------------

class DiskImageHolder
{
public:
	enum
	{
		max_disks = 64,
	};

public:
	DiskImageHolder();
	~DiskImageHolder();

	bool Open(const char* filename, bool readonly, bool create);
	bool Connect(const char* filename);
	bool Disconnect();

	const char* GetTitle(int index);
	FileIO* GetDisk(int index);
	uint GetNumDisks() { return ndisks; }
	bool SetDiskSize(int index, int newsize);
	bool IsReadOnly() { return readonly; }
	bool IsProtected(int index) { return 0 <= index && index < ndisks && disks[index].protect; }	// m88-custom: the image's own write-protect flag
	bool SetProtect(int index, bool on);	// m88-custom: sets that flag in the file
	uint IsOpen() { return ref > 0; }
	bool AddDisk(const char* title, uint type);
	bool ReadAll(std::string* out);		// ファイル全体を読む (開いているハンドルから。API。M88gn)

private:
	struct DiskInfo
	{
		char title[20];
		int32 pos;
		int32 size;
		bool protect;		// m88-custom: write-protect flag in the image header (D88 byte 1Ah, FDX writeprotect)
	};
	bool ReadHeaders();
	void Close();
	bool IsValidHeader(D88::ImageHeader&);
	
	FileIO fio;
	int ndisks;
	int ref;
	bool readonly;
	DiskInfo disks[max_disks];
	char diskname[MAX_PATH];

	// FDXサポート
	bool AddDiskFDX(const char *title, uint type);
};

// ---------------------------------------------------------------------------

class DiskManager
{
public:
	enum
	{
		max_drives = 2,
	};

public:
	DiskManager();
	~DiskManager();
	bool Init(Scheduler *scheduler);

	bool Mount(uint drive, const char* diskname, bool readonly, int index, bool create);
	bool Unmount(uint drive);
	bool ReadImageFile(uint drive, std::string* out);	// 入っているイメージのファイル全体 (API。M88gn)
	const char* GetImageTitle(uint dr, uint index);
	bool IsImageProtected(uint dr, uint index);	// m88-custom: the image's header says write-protected
	bool IsWriteProtected(uint dr);				// m88-custom: the disk in the drive is write-protected (header, file or "open read-only")
	// m88-custom: Disk -> Drive n -> Write-protect: sets the flag in the image file's header and what the drive sees
	enum ProtectResult { wp_done, wp_nodisk, wp_readonlyfile, wp_failed };
	ProtectResult SetWriteProtect(uint dr, bool on);
	bool IsReadOnlyFile(uint dr) { return dr < max_drives && drive[dr].holder && drive[dr].holder->IsReadOnly(); }
	void WriteRefused(int dr);					// m88-custom: the FDC was refused a write by the tab: tells the UI
	// m88-custom: called (on the emulation thread) when a write is refused, with the drive; at most once in 10 s a drive
	void SetNotify(void (*func)(void*, int), void* ctx) { notify = func, notifyctx = ctx; }
	// m88-custom: called as a disk that was written comes out of a drive (also when M88 ends), after the file has
	// it: the drive, the image's place in the file, the whole file as it is now, and how many of the disk's tracks
	// were written, of how many
	typedef void (*Saved)(void* ctx, int drive, int index, const std::string& file, int written, int tracks);
	void SetSavedNotify(Saved func, void* ctx) { saved = func, savedctx = ctx; }
	uint GetNumDisks(uint dr);
	int GetCurrentDisk(uint dr); 
	bool AddDisk(uint dr, const char* title, uint type);
	bool IsImageOpen(const char* filename);
	bool FormatDisk(uint dr);
	// ドライブに入れずに、空のディスクイメージ (1 枚) を作る。format なら N88-BASIC のフォーマットを掛ける (2D だけ。M88gn)
	bool CreateImage(const char* filename, const char* title, uint type, bool format);

	void Update();

	void Modified(int drive=-1, int track=-1);
	CriticalSection& GetCS() { return cs; }

	PC8801::FDU* GetFDU(int dr) { return dr < max_drives ? &drive[dr].fdu : 0; }

private:
	struct Drive
	{
		FloppyDisk disk;
		PC8801::FDU fdu;
		DiskImageHolder* holder;
		int index;
		bool sizechanged;
		uint32 wplast;		// m88-custom: when the refused-write notice was last given for this drive (0: not yet)

		uint32 trackpos[168];
		int tracksize[168];
		bool modified[168];
		bool written[168];	// m88-custom: tracks written since the disk went in (modified is cleared as they go to the file)
	};

	Scheduler *scheduler;
	void (*notify)(void*, int);		// m88-custom: SetNotify
	void* notifyctx;
	Saved saved;					// m88-custom: SetSavedNotify
	void* savedctx;

	bool ReadDiskImage(FileIO* fio, Drive* drive);
	bool FormatDrive(Drive* drv);
	bool ReadDiskImageRaw(FileIO* fio, Drive* drive);
	bool WriteDiskImage(FileIO* fio, Drive* drive);
	bool WriteTrackImage(FileIO* fio, Drive* drive, int track);
	uint GetDiskImageSize(Drive* drive);
	void UpdateDrive(Drive* drive);

	DiskImageHolder holder[max_drives];
	Drive drive[max_drives];

	CriticalSection cs;

	// FDXサポート
	bool ReadDiskImageFdx(FileIO* fio, Drive* drive);
	bool WriteDiskImageFdx(FileIO* fio, Drive* drive);
	bool WriteTrackImageFdx(FileIO* fio, Drive* drive, int track);
};
