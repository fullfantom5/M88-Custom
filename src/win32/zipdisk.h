// ---------------------------------------------------------------------------
//	m88-custom: disk and tape images in zip and 7z archives
// ---------------------------------------------------------------------------
//	An archive (.zip or .7z, called "the zip" below) is never written. The first time it is opened,
//	its disk images (.d88, .fdx) and tape images (.t88, .cmt) are copied to a working folder,
//	Saves\<zip name> [<key>] next to M88.exe, and M88 runs on the copies, so the game's saves go
//	there. The key is made from the CRC32s the zip records for its disk images (for its tape images
//	when it has no disks), so the folder is found again when the zip is opened next time, even
//	renamed or moved. m88zip.ini in
//	the folder records the zip and each copy's CRC32. When no drive uses the folder any more and every
//	copy is still the same as in the zip, with nothing else put in the folder (a snapshot, say), the
//	folder is removed: only games that were saved into keep one.

#pragma once

#include <functional>
#include <string>
#include <vector>

namespace ZipDisk
{
	// One disk of a zip: an image in one of its working copies
	struct Disk
	{
		std::string file;		// the working copy (full path)
		int image;				// the image in that file (a .d88 can hold several)
		std::string label;		// for the drive menu
	};

	// True for a path ending in .zip or .7z
	bool IsArchive(const char* path);

	// How many disk and tape image files a zip holds, read from its directory without copying
	// anything. On failure returns false with a message for the status bar in error.
	bool Peek(const char* zip, int& disks, int& tapes, std::string& error);
	// The same, with how many memory images (.n80) it holds
	bool Peek(const char* zip, int& disks, int& tapes, int& memories, std::string& error);

	// The first memory image (.n80, in name order) of a zip, read without copying it anywhere (it is only
	// read, so it needs no working copy). name is its name in the zip.
	bool ReadMemoryImage(const char* zip, std::vector<unsigned char>& data, std::string& name, std::string& error);

	// m88-custom: the files of an archive read into memory, nothing written (Extra -> Find BIOS Files).
	// want(name, size) chooses them (name: its whole name in the archive, in the ANSI code page);
	// got(name, data) gets each, and stops the reading by returning false. An encrypted file, or one in a
	// method that can't be read, is left out. On failure returns false with a message in error.
	bool ReadFiles(const char* archive, const std::function<bool(const std::string&, unsigned __int64)>& want,
		const std::function<bool(const std::string&, const std::vector<unsigned char>&)>& got, std::string& error);

	// Finds or makes the working copies of a zip's disk and tape images (in name order).
	// On failure returns false with a message for the status bar in error.
	bool Open(const char* zip, std::string& folder, std::vector<std::string>& files, std::string& error);

	// The working folder holding file (with its m88zip.ini), or "" for any other file
	std::string FolderOf(const char* file);

	// The archive's own data for file, a working copy, when the copy has changed since (a game saved into it):
	// current is the copy's data now. False when it hasn't changed, isn't a working copy, or the archive can't be read
	bool Original(const char* file, const std::string& current, std::vector<unsigned char>& data);

	// The zip a working folder came from, as last opened ("" when unknown)
	std::string SourceOf(const std::string& folder);

	// Every disk of a working folder: each image of each copy, in name order
	std::vector<Disk> Disks(const std::string& folder);

	// The tape images of a working folder (full paths), in name order
	std::vector<std::string> Tapes(const std::string& folder);

	// Removes the folder when every copy still matches the zip and nothing else is in it.
	// Returns true when it was removed.
	bool Release(const std::string& folder);
}
