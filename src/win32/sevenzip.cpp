// ---------------------------------------------------------------------------
//	m88-custom: reading .7z archives (see sevenzip.h)
// ---------------------------------------------------------------------------
//	Follows the LZMA SDK's own example, C/Util/7z/7zMain.c.

#include "headers.h"
#include "sevenzip.h"
#include "third_party/lzma/7z.h"
#include "third_party/lzma/7zAlloc.h"
#include "third_party/lzma/7zCrc.h"
#include "third_party/lzma/7zFile.h"

namespace SevenZip
{

static const size_t inputbufsize = size_t(1) << 18;
static const ISzAlloc allocator = { SzAlloc, SzFree };

struct Archive::Impl
{
	CFileInStream file;
	CLookToRead2 look;
	CSzArEx db;
	bool fileopen, dbopen;
	UInt32 block;			// the solid block in out (0xffffffff: none yet)
	Byte* out;
	size_t outsize;
};

static Result FromSRes(SRes r)
{
	switch (r)
	{
	case SZ_OK:					return ok;
	case SZ_ERROR_NO_ARCHIVE:	return notarchive;
	case SZ_ERROR_UNSUPPORTED:	return unsupported;
	case SZ_ERROR_MEM:			return nomemory;
	case SZ_ERROR_READ:			return readerror;
	default:					return corrupt;
	}
}

Archive::Archive()
{
	impl = new Impl;
	memset(impl, 0, sizeof(*impl));
	impl->block = 0xffffffff;
}

Archive::~Archive()
{
	if (impl->out)
		ISzAlloc_Free(&allocator, impl->out);
	if (impl->dbopen)
		SzArEx_Free(&impl->db, &allocator);
	if (impl->look.buf)
		ISzAlloc_Free(&allocator, impl->look.buf);
	if (impl->fileopen)
		File_Close(&impl->file.file);
	delete impl;
}

Result Archive::Open(const char* path)
{
	items.clear();
	if (impl->fileopen)
		return cantopen;		// one archive per object

	wchar_t wpath[MAX_PATH];
	if (!MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, MAX_PATH))
		return cantopen;
	if (InFile_OpenW(&impl->file.file, wpath) != 0)
		return cantopen;
	impl->fileopen = true;
	FileInStream_CreateVTable(&impl->file);
	impl->file.wres = 0;

	LookToRead2_CreateVTable(&impl->look, False);
	impl->look.buf = (Byte*) ISzAlloc_Alloc(&allocator, inputbufsize);
	if (!impl->look.buf)
		return nomemory;
	impl->look.bufSize = inputbufsize;
	impl->look.realStream = &impl->file.vt;
	LookToRead2_INIT(&impl->look)

	static bool crctable = false;
	if (!crctable)
	{
		CrcGenerateTable();
		crctable = true;
	}

	SzArEx_Init(&impl->db);
	impl->dbopen = true;
	SRes r = SzArEx_Open(&impl->db, &impl->look.vt, &allocator, &allocator);
	if (r != SZ_OK)
		return FromSRes(r);

	const CSzArEx& db = impl->db;
	std::vector<UInt16> name;
	for (UInt32 i = 0; i < db.NumFiles; i++)
	{
		if (SzArEx_IsDir(&db, i))
			continue;
		size_t len = SzArEx_GetFileNameUtf16(&db, i, 0);		// with the closing 0
		name.resize(len + 1);
		SzArEx_GetFileNameUtf16(&db, i, &name[0]);
		char a[MAX_PATH * 2];
		int al = WideCharToMultiByte(CP_ACP, 0, (const wchar_t*) &name[0], -1, a, sizeof(a), 0, 0);
		Item item;
		item.name = al > 0 ? std::string(a, al - 1) : std::string();
		item.hascrc = SzBitWithVals_Check(&db.CRCs, i);
		item.crc = item.hascrc ? db.CRCs.Vals[i] : 0;
		item.size = SzArEx_GetFileSize(&db, i);
		item.index = i;
		items.push_back(item);
	}
	return ok;
}

Result Archive::Extract(const Item& item, std::vector<uint8>& out)
{
	out.clear();
	if (!impl->dbopen || item.index >= impl->db.NumFiles)
		return corrupt;
	UInt32 folder = impl->db.FileToFolder[item.index];
	if (folder != 0xffffffff && SzAr_GetFolderUnpackSize(&impl->db.db, folder) > maxblock)
		return toolarge;
	if (item.size > maxblock)
		return toolarge;

	size_t offset = 0, processed = 0;
	SRes r = SzArEx_Extract(&impl->db, &impl->look.vt, item.index, &impl->block, &impl->out, &impl->outsize,
		&offset, &processed, &allocator, &allocator);
	if (r != SZ_OK)
	{
		// a failed block is not kept
		if (impl->out)
			ISzAlloc_Free(&allocator, impl->out);
		impl->out = 0, impl->outsize = 0, impl->block = 0xffffffff;
		return FromSRes(r);
	}
	if (processed)
		out.assign(impl->out + offset, impl->out + offset + processed);
	return ok;
}

}	// namespace SevenZip
