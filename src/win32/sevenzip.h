// ---------------------------------------------------------------------------
//	m88-custom: reading .7z archives, with the LZMA SDK's 7z decoder (src/third_party/lzma)
// ---------------------------------------------------------------------------
//	Only reading: the files of an archive are listed and taken out whole into memory. The SDK
//	decodes a solid block as a whole, so the block that holds a file must fit in memory (maxblock);
//	the last block decoded is kept, so files of the same block come out without decoding it again.

#pragma once

#include <string>
#include <vector>

namespace SevenZip
{
	struct Item
	{
		std::string name;		// the name in the archive, folders included, in the ANSI code page
		uint32 crc;				// CRC32 of the data, when hascrc
		bool hascrc;
		unsigned __int64 size;
		uint32 index;			// the file's number in the archive
	};

	enum Result
	{
		ok,
		cantopen,		// the file cannot be opened
		notarchive,		// not a 7z archive
		unsupported,	// a method the decoder lacks (Deflate, BZip2...), or encrypted
		corrupt,		// broken data, or a CRC that does not match
		toolarge,		// the solid block is larger than maxblock
		nomemory,
		readerror,
	};

	class Archive
	{
	public:
		Archive();
		~Archive();

		// Opens the archive and lists its files (not its folders)
		Result Open(const char* path);
		const std::vector<Item>& Items() const { return items; }

		// The whole of a file into out (the CRC is checked when the archive has one)
		Result Extract(const Item& item, std::vector<uint8>& out);

		static const unsigned __int64 maxblock = 0x10000000;		// 256 MB

	private:
		struct Impl;
		Impl* impl;
		std::vector<Item> items;

		Archive(const Archive&);
		void operator=(const Archive&);
	};
}
