// ---------------------------------------------------------------------------
//	M88-Custom: CD-ROM images for the CD-ROM interface (cdif.m88)
// ---------------------------------------------------------------------------

#include "headers.h"
#include "cdimage.h"
#include "misc.h"
#include <math.h>

// ---------------------------------------------------------------------------
//	Log: set CDIF_LOG to a file name to get the interface's commands there
//
static FILE* logfp = 0;

bool CDLogging()
{
	CDLog("");
	return logfp != 0;
}

void CDLog(const char* fmt, ...)
{
	FILE*& fp = logfp;
	static bool tried = false;
	if (!tried)
	{
		tried = true;
		char name[MAX_PATH];
		if (GetEnvironmentVariable("CDIF_LOG", name, sizeof(name)) && name[0])
			fp = fopen(name, "w");
	}
	if (!fp)
		return;
	va_list va;
	va_start(va, fmt);
	vfprintf(fp, fmt, va);
	va_end(va);
	fflush(fp);
}

// ---------------------------------------------------------------------------

static std::string DirOf(const std::string& p)
{
	size_t n = p.find_last_of("\\/");
	return n == std::string::npos ? std::string() : p.substr(0, n + 1);
}

static std::string ExtOf(const std::string& p)
{
	size_t n = p.find_last_of('.');
	size_t s = p.find_last_of("\\/");
	if (n == std::string::npos || (s != std::string::npos && n < s))
		return std::string();
	std::string e = p.substr(n);
	for (size_t i = 0; i < e.size(); i++)
		e[i] = (char) tolower((uchar) e[i]);
	return e;
}

static bool ReadText(const char* path, std::vector<std::string>& lines)
{
	FILE* fp = fopen(path, "rb");
	if (!fp)
		return false;
	std::string cur;
	int c;
	while ((c = fgetc(fp)) != EOF)
	{
		if (c == '\n' || c == '\r')
		{
			if (!cur.empty())
				lines.push_back(cur);
			cur.clear();
		}
		else
			cur += (char) c;
	}
	if (!cur.empty())
		lines.push_back(cur);
	fclose(fp);
	return true;
}

static uint ParseMSF(const char* s)
{
	int m = 0, sec = 0, f = 0;
	sscanf(s, "%d:%d:%d", &m, &sec, &f);
	return (m * 60 + sec) * 75 + f;
}

// ---------------------------------------------------------------------------

CDImage::CDImage()
: leadout(0)
{
}

CDImage::~CDImage()
{
	Close();
}

void CDImage::Close()
{
	for (size_t i = 0; i < files.size(); i++)
		if (files[i].h != INVALID_HANDLE_VALUE)
			CloseHandle(files[i].h);
	files.clear();
	tracks.clear();
	leadout = 0;
	path.clear();
}

int CDImage::AddFile(const std::string& name, bool swap)
{
	File f;
	f.h = CreateFile(name.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, 0);
	if (f.h == INVALID_HANDLE_VALUE)
	{
		CDLog("cdimage: can't open %s\n", name.c_str());
		return -1;
	}
	LARGE_INTEGER sz;
	GetFileSizeEx(f.h, &sz);
	f.size = sz.QuadPart;
	f.swap = swap;
	files.push_back(f);
	return (int) files.size() - 1;
}

bool CDImage::Open(const char* p)
{
	Close();
	std::string e = ExtOf(p);
	bool r;
	if (e == ".cue")
		r = OpenCue(p);
	else if (e == ".ccd")
		r = OpenCCD(p);
	else
		r = OpenISO(p);
	if (!r || tracks.empty())
	{
		Close();
		return false;
	}
	path = p;
	CDLog("cdimage: %s, %d tracks, lead-out %u\n", p, (int) tracks.size(), leadout);
	for (size_t i = 0; i < tracks.size(); i++)
	{
		const Track& t = tracks[i];
		CDLog("  track %2d: mode %d ctl %x start %6u (data from %6u, file %d @%I64d, %d bytes)\n",
			t.number, t.mode, t.control, t.start, t.datastart, t.file, t.offset, t.sectorsize);
	}
	return true;
}

// ---------------------------------------------------------------------------
//	.cue: FILE / TRACK / INDEX / PREGAP / POSTGAP
//
bool CDImage::OpenCue(const char* cue)
{
	std::vector<std::string> lines;
	if (!ReadText(cue, lines))
		return false;
	std::string dir = DirOf(cue);

	int file = -1;
	uint filebase = 0;			// disc LBA of the current file's first sector
	uint gaps = 0;				// sectors of PREGAP/POSTGAP so far (not in the files)
	// position in the current file: byte offset of a frame, and the sector size from there on
	uint lastframe = 0;
	__int64 lastbyte = 0;
	int lastsize = 2352;
	Track* cur = 0;
	bool index0 = false;

	for (size_t i = 0; i < lines.size(); i++)
	{
		const char* s = lines[i].c_str();
		while (*s == ' ' || *s == '\t')
			s++;
		char kw[16] = { 0 };
		sscanf(s, "%15s", kw);
		const char* arg = s + strlen(kw);
		while (*arg == ' ' || *arg == '\t')
			arg++;

		if (!_stricmp(kw, "FILE"))
		{
			// the end of the last file: its sectors follow on the disc
			if (file >= 0)
				filebase += lastframe + uint((files[file].size - lastbyte) / lastsize);
			std::string name, type;
			if (*arg == '"')
			{
				const char* q = strchr(arg + 1, '"');
				if (!q) return false;
				name.assign(arg + 1, q);
				type = q + 1;
			}
			else
			{
				const char* q = arg;
				while (*q && *q != ' ' && *q != '\t') q++;
				name.assign(arg, q);
				type = q;
			}
			bool swap = type.find("MOTOROLA") != std::string::npos;
			if (name.find(':') == std::string::npos && name[0] != '\\' && name[0] != '/')
				name = dir + name;
			file = AddFile(name, swap);
			if (file < 0)
				return false;
			lastframe = 0;
			lastbyte = 0;
			cur = 0;
		}
		else if (!_stricmp(kw, "TRACK"))
		{
			int n = 0;
			char mode[32] = { 0 };
			sscanf(arg, "%d %31s", &n, mode);
			if (file < 0 || n < 1 || n > maxtracks)
				return false;
			Track t;
			t.number = n;
			t.file = file;
			t.control = 4;
			if (!_stricmp(mode, "AUDIO"))
				t.mode = audio, t.sectorsize = 2352, t.control = 0;
			else if (!_stricmp(mode, "MODE1/2048"))
				t.mode = mode1_2048, t.sectorsize = 2048;
			else if (!_stricmp(mode, "MODE1/2352"))
				t.mode = mode1_2352, t.sectorsize = 2352;
			else if (!_stricmp(mode, "MODE2/2336"))
				t.mode = mode2_2336, t.sectorsize = 2336;
			else if (!_stricmp(mode, "MODE2/2352"))
				t.mode = mode2_2352, t.sectorsize = 2352;
			else
			{
				CDLog("cdimage: track %d: mode %s isn't supported\n", n, mode);
				return false;
			}
			t.start = t.datastart = ~0u;
			t.offset = 0;
			tracks.push_back(t);
			cur = &tracks.back();
			index0 = false;
		}
		else if (!_stricmp(kw, "INDEX") && cur)
		{
			int n = 0;
			char msf[32] = { 0 };
			sscanf(arg, "%d %31s", &n, msf);
			uint frame = ParseMSF(msf);
			if (n > 1)
				continue;
			// the byte offset of this frame: the sectors since the last index have the last track's size
			__int64 byte = lastbyte + __int64(frame - lastframe) * lastsize;
			if (n == 0 || !index0)
			{
				cur->datastart = filebase + frame + gaps;
				cur->offset = byte;
				index0 = (n == 0);
			}
			if (n == 1)
				cur->start = filebase + frame + gaps;
			lastframe = frame;
			lastbyte = byte;
			lastsize = cur->sectorsize;
		}
		else if ((!_stricmp(kw, "PREGAP") || !_stricmp(kw, "POSTGAP")) && cur)
		{
			gaps += ParseMSF(arg);
		}
	}
	if (file < 0 || tracks.empty())
		return false;
	leadout = filebase + gaps + lastframe + uint((files[file].size - lastbyte) / lastsize);
	for (size_t i = 0; i < tracks.size(); i++)
		if (tracks[i].start == ~0u)
			return false;
	return true;
}

// ---------------------------------------------------------------------------
//	CloneCD .ccd: the tracks of the .img beside it (raw 2352-byte sectors)
//
bool CDImage::OpenCCD(const char* ccd)
{
	std::vector<std::string> lines;
	if (!ReadText(ccd, lines))
		return false;
	std::string img = ccd;
	img = img.substr(0, img.size() - 4) + ".img";
	int file = AddFile(img, false);
	if (file < 0)
		return false;

	uint control[100];
	for (int i = 0; i < 100; i++)
		control[i] = ~0u;

	int section = 0;		// 1: [Entry n], 2: [TRACK n]
	int point = -1;
	Track* cur = 0;
	for (size_t i = 0; i < lines.size(); i++)
	{
		const char* s = lines[i].c_str();
		int n;
		if (sscanf(s, "[Entry %d]", &n) == 1)
		{
			section = 1;
			point = -1;
			continue;
		}
		if (sscanf(s, "[TRACK %d]", &n) == 1)
		{
			section = 2;
			Track t;
			t.number = n;
			t.file = file;
			t.mode = mode1_2352;
			t.control = 4;
			t.sectorsize = 2352;
			t.start = t.datastart = ~0u;
			t.offset = 0;
			tracks.push_back(t);
			cur = &tracks.back();
			continue;
		}
		if (s[0] == '[')
		{
			section = 0;
			continue;
		}
		const char* eq = strchr(s, '=');
		if (!eq)
			continue;
		std::string key(s, eq);
		uint v = strtoul(eq + 1, 0, 0);
		if (section == 1)
		{
			if (key == "Point")
				point = (int) v;
			else if (key == "Control" && point >= 1 && point <= 99)
				control[point] = v;
		}
		else if (section == 2 && cur)
		{
			if (key == "MODE")
				cur->mode = v == 0 ? audio : v == 1 ? mode1_2352 : mode2_2352;
			else if (key == "INDEX 0")
				cur->datastart = v;
			else if (key == "INDEX 1")
				cur->start = v;
		}
	}
	for (size_t i = 0; i < tracks.size(); i++)
	{
		Track& t = tracks[i];
		if (t.start == ~0u)
			return false;
		if (t.datastart == ~0u || t.datastart > t.start)
			t.datastart = t.start;
		t.offset = __int64(t.datastart) * 2352;
		if (control[t.number] != ~0u)
			t.control = control[t.number] & 0x0f;
		else
			t.control = t.mode == audio ? 0 : 4;
	}
	leadout = uint(files[file].size / 2352);
	return true;
}

// ---------------------------------------------------------------------------
//	.iso: one data track of 2048-byte sectors
//
bool CDImage::OpenISO(const char* iso)
{
	int file = AddFile(iso, false);
	if (file < 0)
		return false;
	Track t;
	t.number = 1;
	t.mode = mode1_2048;
	t.control = 4;
	t.start = t.datastart = 0;
	t.file = file;
	t.offset = 0;
	t.sectorsize = 2048;
	tracks.push_back(t);
	leadout = uint(files[file].size / 2048);
	return true;
}

// ---------------------------------------------------------------------------

const CDImage::Track* CDImage::GetTrack(int t) const
{
	for (size_t i = 0; i < tracks.size(); i++)
		if (tracks[i].number == t)
			return &tracks[i];
	return 0;
}

int CDImage::FindTrack(uint lba) const
{
	int r = 0;
	for (size_t i = 0; i < tracks.size(); i++)
		if (tracks[i].datastart <= lba)
			r = tracks[i].number;
	return lba < leadout ? r : 0;
}

// the sector as the file holds it (size: its size there); false outside the files (gaps: silence)
bool CDImage::ReadRaw(uint lba, uint8* dest, int& size, const Track*& tr)
{
	int n = FindTrack(lba);
	tr = n ? GetTrack(n) : 0;
	if (!tr || tr->file < 0)
		return false;
	size = tr->sectorsize;
	__int64 off = tr->offset + __int64(lba - tr->datastart) * size;
	const File& f = files[tr->file];
	if (off + size > f.size)
		return false;
	LARGE_INTEGER li;
	li.QuadPart = off;
	if (!SetFilePointerEx(f.h, li, 0, FILE_BEGIN))
		return false;
	DWORD got = 0;
	if (!ReadFile(f.h, dest, size, &got, 0) || got != (DWORD) size)
		return false;
	return true;
}

bool CDImage::ReadUser(uint lba, uint8* dest)
{
	uint8 raw[2352];
	int size;
	const Track* tr;
	if (!ReadRaw(lba, raw, size, tr))
		return false;
	switch (tr->mode)
	{
	case mode1_2048: memcpy(dest, raw, 2048); return true;
	case mode1_2352: memcpy(dest, raw + 16, 2048); return true;
	case mode2_2336: memcpy(dest, raw + 8, 2048); return true;
	case mode2_2352: memcpy(dest, raw + 24, 2048); return true;
	default: return false;
	}
}

bool CDImage::Read2340(uint lba, uint8* dest)
{
	uint8 raw[2352];
	int size;
	const Track* tr;
	if (!ReadRaw(lba, raw, size, tr))
		return false;
	if (size == 2352)
	{
		memcpy(dest, raw + 12, 2340);
		return true;
	}
	// rebuild the header: the sector's MSF in BCD and its mode
	uint a = lba + 150;
	memset(dest, 0, 2340);
	dest[0] = NtoBCD(a / 75 / 60);
	dest[1] = NtoBCD(a / 75 % 60);
	dest[2] = NtoBCD(a % 75);
	if (tr->mode == mode1_2048)
	{
		dest[3] = 1;
		memcpy(dest + 4, raw, 2048);
	}
	else
	{
		dest[3] = 2;
		memcpy(dest + 4, raw, 2336);
	}
	return true;
}

bool CDImage::ReadAudio(uint lba, uint8* dest)
{
	int size;
	const Track* tr;
	if (!ReadRaw(lba, dest, size, tr) || tr->mode != audio)
	{
		memset(dest, 0, 2352);
		return false;
	}
	if (files[tr->file].swap)
		for (int i = 0; i < 2352; i += 2)
		{
			uint8 t = dest[i];
			dest[i] = dest[i + 1];
			dest[i + 1] = t;
		}
	return true;
}

// ---------------------------------------------------------------------------
//	CD audio
//
CDDAPlayer::CDDAPlayer()
: image(0), sound(0), status(none), begin(0), end(0), pos(0), step(0), rate(0), gain(4096), peak(0), peakcount(0), meter(0), hold(0), preroll(0)
{
	framelba[0] = framelba[1] = ~0u;
}

CDDAPlayer::~CDDAPlayer()
{
	Disconnect();
}

void CDDAPlayer::Init(CDImage* img, ISoundControl* sc)
{
	image = img;
	if (sc && sc->Connect(this))
		sound = sc;
}

void CDDAPlayer::Disconnect()
{
	if (sound)
	{
		ISoundControl* s = sound;
		sound = 0;
		s->Disconnect(this);
	}
}

bool IFCALL CDDAPlayer::Connect(ISoundControl* sc)
{
	sound = sc;
	return true;
}

bool IFCALL CDDAPlayer::SetRate(uint r)
{
	CriticalSection::Lock lock(cs);
	rate = r;
	step = r ? (unsigned __int64(44100) << 32) / r : 0;
	return true;
}

void CDDAPlayer::SetVolume(int db)
{
	CriticalSection::Lock lock(cs);
	gain = db <= -40 ? 0 : int(4096.0 * pow(10.0, db / 20.0));
}

int CDDAPlayer::GetMeter()
{
	CriticalSection::Lock lock(cs);
	int m = meter;
	meter = 0;
	return m;
}

// bring the sound up to now before the state changes
void CDDAPlayer::Update()
{
	if (sound)
		sound->Update(this);
}

void CDDAPlayer::Play(uint b, uint e)
{
	Update();
	CDLog("cdda: play %u - %u\n", b, e);
	CriticalSection::Lock lock(cs);
	begin = b;
	end = e;
	pos = unsigned __int64(b) * 588 << 32;
	hold = (unsigned __int64(preroll) * 44100 / 100000) << 32;	// m88-custom: the seek
	preroll = 0;
	status = b < e ? playing : completed;
}

void CDDAPlayer::Pause(bool p)
{
	Update();
	CDLog("cdda: %s\n", p ? "pause" : "resume");
	CriticalSection::Lock lock(cs);
	if (p && status == playing)
		status = paused;
	else if (!p && status == paused)
		status = playing;
}

void CDDAPlayer::Stop(bool update)
{
	if (update)
		Update();
	CDLog("cdda: stop\n");
	CriticalSection::Lock lock(cs);
	status = none;
	hold = 0;
}

// m88-custom: a disc change. Under the player's lock, as it reads the image while it mixes, and its
// frames from the old disc are forgotten
bool CDDAPlayer::ChangeImage(const char* path)
{
	Stop(false);
	CriticalSection::Lock lock(cs);
	framelba[0] = framelba[1] = ~0u;
	if (!image)
		return false;
	image->Close();
	bool ok = path && path[0] && image->Open(path);
	CDLog("cdda: disc %s%s\n", path && path[0] ? path : "(none)", path && path[0] && !ok ? " - can't be read" : "");
	return ok;
}

void CDDAPlayer::GetState(State& s)
{
	Update();
	CriticalSection::Lock lock(cs);
	s.status = status, s.begin = begin, s.end = end, s.pos = pos, s.hold = hold;
}

void CDDAPlayer::SetState(const State& s)
{
	CriticalSection::Lock lock(cs);
	bool known = s.status == none || s.status == playing || s.status == paused || s.status == completed;
	status = known ? Status(s.status) : none;
	begin = s.begin, end = s.end, pos = s.pos, hold = s.hold;
	framelba[0] = framelba[1] = ~0u;
}

void CDDAPlayer::SetPreroll(int ticks)
{
	CriticalSection::Lock lock(cs);
	preroll = ticks > 0 ? ticks : 0;
}

uint CDDAPlayer::GetPosition()
{
	Update();
	CriticalSection::Lock lock(cs);
	return uint((pos >> 32) / 588);
}

CDDAPlayer::Status CDDAPlayer::GetStatus()
{
	Update();
	CriticalSection::Lock lock(cs);
	return status;
}

bool CDDAPlayer::LoadFrame(uint lba, int slot)
{
	framelba[slot] = lba;
	if (!image || !image->ReadAudio(lba, (uint8*) frame[slot]))
	{
		memset(frame[slot], 0, sizeof(frame[slot]));
		return false;
	}
	return true;
}

void IFCALL CDDAPlayer::Mix(int32* dest, int nsamples)
{
	CriticalSection::Lock lock(cs);
	if (status != playing || !step)
		return;
	static bool logpeak = CDLogging();
	unsigned __int64 last = unsigned __int64(end) * 588;
	for (int i = 0; i < nsamples; i++)
	{
		if (hold)		// m88-custom: still seeking
		{
			hold = hold > step ? hold - step : 0;
			continue;
		}
		unsigned __int64 s = pos >> 32;
		if (s + 1 >= last)
		{
			pos = last << 32;
			status = completed;
			CDLog("cdda: completed at %u\n", end);
			break;
		}
		uint f0 = uint(s / 588), k0 = uint(s % 588);
		uint f1 = uint((s + 1) / 588), k1 = uint((s + 1) % 588);
		int a = f0 & 1, b = f1 & 1;
		if (framelba[a] != f0) LoadFrame(f0, a);
		if (framelba[b] != f1) LoadFrame(f1, b);
		int fr = int((pos >> 20) & 0xfff);		// 12-bit fraction
		int l = frame[a][k0 * 2] + (((frame[b][k1 * 2] - frame[a][k0 * 2]) * fr) >> 12);
		int r = frame[a][k0 * 2 + 1] + (((frame[b][k1 * 2 + 1] - frame[a][k0 * 2 + 1]) * fr) >> 12);
		int ol = (l * gain) >> 12, or_ = (r * gain) >> 12;
		dest[i * 2] += ol;
		dest[i * 2 + 1] += or_;
		ol = abs(ol) > abs(or_) ? abs(ol) : abs(or_);
		if (ol > meter)
			meter = ol;
		pos += step;
		if (logpeak)
		{
			int a = abs(l) > abs(r) ? abs(l) : abs(r);
			if (a > peak) peak = a;
			if (++peakcount >= int(rate))
			{
				CDLog("cdda: lba %u, peak %d\n", uint((pos >> 32) / 588), peak);
				peak = 0, peakcount = 0;
			}
		}
	}
}
