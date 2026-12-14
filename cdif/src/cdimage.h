// ---------------------------------------------------------------------------
//	M88-Custom: CD-ROM images for the CD-ROM interface (cdif.m88)
//
//	Reads a disc image instead of a CD-ROM drive: a .cue sheet (with its BIN
//	files), a CloneCD .ccd (with its .img) or a plain .iso. The tracks are kept
//	in disc LBAs: track 1's INDEX 01 is LBA 0, which is MSF 00:02:00.
//
//	CDDAPlayer plays the audio tracks through M88's own sound (ISoundSource),
//	so their position moves with the emulated time.
// ---------------------------------------------------------------------------

#pragma once

#include "types.h"
#include "if/ifcommon.h"
#include "CritSect.h"
#include <string>
#include <vector>

void CDLog(const char* fmt, ...);
bool CDLogging();

class CDImage
{
public:
	enum { maxtracks = 99 };
	enum Mode { audio = 0, mode1_2048, mode1_2352, mode2_2336, mode2_2352 };

	struct Track
	{
		int number;
		Mode mode;
		uint control;		// b2: data track
		uint start;			// LBA of INDEX 01
		uint datastart;		// LBA of the first sector the file holds (INDEX 00 if there is one)
		int file;			// index into files, or -1
		__int64 offset;		// byte offset in the file of datastart
		int sectorsize;
	};

public:
	CDImage();
	~CDImage();

	bool Open(const char* path);
	void Close();
	bool IsOpen() const { return !tracks.empty(); }
	const char* GetPath() const { return path.c_str(); }

	int GetNumTracks() const { return (int) tracks.size(); }
	const Track* GetTrack(int t) const;			// t: 1..n
	uint GetLeadOut() const { return leadout; }
	int FindTrack(uint lba) const;				// track number holding lba (1..n), 0 if none

	bool ReadUser(uint lba, uint8* dest);		// 2048 bytes of user data
	bool Read2340(uint lba, uint8* dest);		// header + user data + EDC/ECC (the raw sector without its sync)
	bool ReadAudio(uint lba, uint8* dest);		// 2352 bytes, 16-bit little-endian stereo

private:
	struct File
	{
		HANDLE h;
		__int64 size;
		bool swap;			// MOTOROLA: big-endian audio
	};

	bool OpenCue(const char* path);
	bool OpenCCD(const char* path);
	bool OpenISO(const char* path);
	int AddFile(const std::string& name, bool swap);
	bool ReadRaw(uint lba, uint8* dest, int& size, const Track*& tr);

	std::string path;
	std::vector<File> files;
	std::vector<Track> tracks;
	uint leadout;
};

// ---------------------------------------------------------------------------

class CDDAPlayer : public ISoundSource
{
public:
	enum Status { none = 0x15, playing = 0x11, paused = 0x12, completed = 0x13 };

	CDDAPlayer();
	~CDDAPlayer();

	void Init(CDImage* img, ISoundControl* sc);
	void Disconnect();

	void Play(uint begin, uint end);
	void Pause(bool p);
	void Stop(bool update = true);	// update: bring the sound up to now first (not in a machine reset, where its time jumps)
	bool ChangeImage(const char* path);	// stops, then opens path in the image ("" or 0: closes it); false if it can't be read
	// what it plays and where (snapshots)
	struct State { uint status, begin, end; unsigned __int64 pos, hold; };
	void SetPreroll(int ticks);		// the next Play is silent this long first (10 us ticks: the drive's seek)
	void GetState(State& s);
	void SetState(const State& s);
	uint GetPosition();
	Status GetStatus();
	void SetVolume(int db);			// -40 or below: silent
	int GetMeter();					// the peak mixed since the last call (0-32767), for the Volume mixer

	bool IFCALL Connect(ISoundControl* sc);
	bool IFCALL SetRate(uint rate);
	void IFCALL Mix(int32* dest, int nsamples);

private:
	bool LoadFrame(uint lba, int slot);
	void Update();

	CDImage* image;
	ISoundControl* sound;
	CriticalSection cs;

	Status status;
	uint begin, end;
	unsigned __int64 pos;		// position in 44.1 kHz samples, 32.32 fixed point
	unsigned __int64 hold;		// silence before it plays, as pos (the seek)
	int preroll;				// SetPreroll's, for the next Play (10 us ticks)
	unsigned __int64 step;
	uint rate;
	int gain;					// 1/4096

	int peak, peakcount;		// for the log
	int meter;					// for GetMeter
	uint framelba[2];
	int16 frame[2][1176];
};
