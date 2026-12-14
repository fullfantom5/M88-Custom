// ---------------------------------------------------------------------------
//	M88-Custom: loading add-on modules (*.m88), with stand-ins for missing runtime DLLs
// ---------------------------------------------------------------------------

#pragma once

// LoadLibrary, and if that fails only because a DLL the add-on imports is missing and that DLL has a
// stand-in (MSVCR71.dll -> msvcrt.dll), the add-on is loaded with its imports connected by M88-Custom.
// The file itself is never changed. Free it with AddonFree
HMODULE AddonLoad(const char* path);
void AddonFree(HMODULE h);

// For an add-on AddonLoad loaded with stand-ins, "MSVCR71.dll -> msvcrt.dll"; false otherwise
bool AddonStandIns(HMODULE h, char* out, int len);
