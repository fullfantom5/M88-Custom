// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	m88-custom: RetroArch slang shader presets through librashader (Direct3D 11)
// ---------------------------------------------------------------------------
//	librashader.dll is loaded at run time from M88's folder. It isn't part of M88:
//	see src/third_party/librashader/README.md. Without it, Get() returns 0 and the
//	picture is drawn as before.

#pragma once

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11ShaderResourceView;
struct ID3D11RenderTargetView;

class RAShader
{
public:
	// The loaded DLL, or 0 if librashader.dll is missing or has the wrong ABI.
	static RAShader* Get();

	// Load a .slangp preset and build a filter chain for the device. On failure, err gets the reason.
	void* Create(const char* preset, ID3D11Device* device, char* err, int errlen);
	void Free(void** chain);
	// Run the chain on image (the emulator's picture) and draw into out, in the given rectangle.
	// rotation turns the output right by 90 degrees per step.
	bool Frame(void* chain, ID3D11DeviceContext* ctx, unsigned frame, ID3D11ShaderResourceView* image,
			   ID3D11RenderTargetView* out, float x, float y, unsigned w, unsigned h, int rotation);

	// A preset path from the INI or the Options page: relative paths are taken from M88's folder.
	static void ResolvePath(const char* path, char* out, int outlen);
	// The name to show in menus: the file name without its folder and ".slangp".
	static void DisplayName(const char* path, char* out, int outlen);

	struct Funcs;

private:
	RAShader() {}
	bool Load();
	Funcs* f;
};
