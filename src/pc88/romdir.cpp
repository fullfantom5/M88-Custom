// ---------------------------------------------------------------------------
//	M88-Custom: where the ROMs are read from (machine presets). See romdir.h
// ---------------------------------------------------------------------------

#include "headers.h"
#include "pc88/romdir.h"

namespace
{
	char modeldir[MAX_PATH];
	char pathbuf[4][MAX_PATH];		// a few in flight at once (Path results are used right away)
	int pathidx;
}

void ROMDir::SetModelDir(const char* dir)
{
	modeldir[0] = 0;
	if (dir && dir[0])
	{
		strncpy_s(modeldir, sizeof(modeldir), dir, _TRUNCATE);
		size_t n = strlen(modeldir);
		if (n && modeldir[n - 1] != '\\' && modeldir[n - 1] != '/' && n + 1 < sizeof(modeldir))
			modeldir[n] = '\\', modeldir[n + 1] = 0;
	}
}

const char* ROMDir::GetModelDir()
{
	return modeldir;
}

bool ROMDir::InModel(const char* name)
{
	if (!modeldir[0])
		return false;
	char path[MAX_PATH];
	_snprintf_s(path, sizeof(path), _TRUNCATE, "%s%s", modeldir, name);
	DWORD a = GetFileAttributes(path);
	return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

const char* ROMDir::Path(const char* name)
{
	if (!InModel(name))
		return name;
	char* p = pathbuf[pathidx++ & 3];
	_snprintf_s(p, MAX_PATH, _TRUNCATE, "%s%s", modeldir, name);
	return p;
}

namespace
{
	bool (*eromfinder)(int, char*, int) = 0;
}

void ROMDir::SetERomFinder(bool (*finder)(int n, char* path, int size))
{
	eromfinder = finder;
}

bool ROMDir::FindERom(int n, char* path, int size)
{
	if (eromfinder)
		return eromfinder(n, path, size);
	char name[] = "e0.rom";
	name[1] = char('0' + n);
	strncpy_s(path, size, Path(name), _TRUNCATE);
	return true;
}
