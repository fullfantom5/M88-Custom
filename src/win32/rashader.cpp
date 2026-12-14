// ---------------------------------------------------------------------------
//	M88 - PC-8801 Emulator
//	m88-custom: RetroArch slang shader presets through librashader (Direct3D 11)
// ---------------------------------------------------------------------------

#include "headers.h"
#include <d3d11.h>
#define LIBRA_RUNTIME_D3D11
#include "../third_party/librashader/librashader.h"
#include "rashader.h"

struct RAShader::Funcs
{
	PFN_libra_instance_abi_version abi_version;
	PFN_libra_preset_create preset_create;
	PFN_libra_preset_free preset_free;
	PFN_libra_error_write error_write;
	PFN_libra_error_free_string error_free_string;
	PFN_libra_error_free error_free;
	PFN_libra_d3d11_filter_chain_create create;
	PFN_libra_d3d11_filter_chain_frame frame;
	PFN_libra_d3d11_filter_chain_free free;
};

static void ExeDir(char* dir, int len)
{
	GetModuleFileName(0, dir, len);
	char* p = strrchr(dir, '\\');
	if (p)
		p[1] = 0;
	else
		dir[0] = 0;
}

// ---------------------------------------------------------------------------

RAShader* RAShader::Get()
{
	static RAShader* inst = 0;
	static bool tried = false;
	if (!tried)
	{
		tried = true;
		RAShader* s = new RAShader;
		if (s->Load())
			inst = s;
		else
			delete s;
	}
	return inst;
}

bool RAShader::Load()
{
	char path[MAX_PATH];
	ExeDir(path, MAX_PATH);
	strncat(path, "librashader.dll", MAX_PATH - strlen(path) - 1);
	HMODULE h = LoadLibrary(path);
	if (!h)
		return false;
	static Funcs fn;
#define GETPROC(m, name) fn.m = (PFN_libra_##name) GetProcAddress(h, "libra_" #name)
	GETPROC(abi_version, instance_abi_version);
	GETPROC(preset_create, preset_create);
	GETPROC(preset_free, preset_free);
	GETPROC(error_write, error_write);
	GETPROC(error_free_string, error_free_string);
	GETPROC(error_free, error_free);
	GETPROC(create, d3d11_filter_chain_create);
	GETPROC(frame, d3d11_filter_chain_frame);
	GETPROC(free, d3d11_filter_chain_free);
#undef GETPROC
	if (!fn.abi_version || fn.abi_version() != LIBRASHADER_CURRENT_ABI || !fn.preset_create || !fn.preset_free
		|| !fn.create || !fn.frame || !fn.free)
	{
		FreeLibrary(h);		// a 64-bit DLL doesn't load at all; an older one has another ABI
		return false;
	}
	f = &fn;
	return true;
}

// ---------------------------------------------------------------------------

static void ErrorText(RAShader::Funcs* f, libra_error_t e, const char* what, char* err, int errlen)
{
	if (!err || errlen <= 0)
		return;
	char* msg = 0;
	if (e && f->error_write && f->error_write(e, &msg) == 0 && msg)
	{
		_snprintf(err, errlen, "%s: %s", what, msg);
		if (f->error_free_string)
			f->error_free_string(&msg);
	}
	else
		_snprintf(err, errlen, "%s failed", what);
	err[errlen - 1] = 0;
	if (e && f->error_free)
		f->error_free(&e);
}

void* RAShader::Create(const char* preset, ID3D11Device* device, char* err, int errlen)
{
	char path[MAX_PATH];
	ResolvePath(preset, path, MAX_PATH);
	libra_shader_preset_t p = 0;
	libra_error_t e = f->preset_create(path, &p);
	if (e)
	{
		ErrorText(f, e, "preset", err, errlen);
		return 0;
	}
	filter_chain_d3d11_opt_t opt;
	memset(&opt, 0, sizeof(opt));
	opt.version = LIBRASHADER_CURRENT_VERSION;
	libra_d3d11_filter_chain_t chain = 0;
	e = f->create(&p, device, &opt, &chain);	// takes the preset, even on failure
	if (e)
	{
		ErrorText(f, e, "shader", err, errlen);
		return 0;
	}
	return chain;
}

void RAShader::Free(void** chain)
{
	if (*chain)
	{
		libra_d3d11_filter_chain_t c = (libra_d3d11_filter_chain_t) *chain;
		f->free(&c);
		*chain = 0;
	}
}

bool RAShader::Frame(void* chain, ID3D11DeviceContext* ctx, unsigned frame, ID3D11ShaderResourceView* image,
					 ID3D11RenderTargetView* out, float x, float y, unsigned w, unsigned h, int rotation)
{
	libra_d3d11_filter_chain_t c = (libra_d3d11_filter_chain_t) chain;
	libra_viewport_t vp = { x, y, w, h };
	// librashader's default MVP for the last pass (column-major): the quad's 0..1 positions to clip space.
	// Rotating the clip space turns the picture; the viewport already has the turned size
	float mvp[16] =
	{
		2, 0, 0, 0,
		0, 2, 0, 0,
		0, 0, 0, 0,
		-1, -1, 0, 1,
	};
	for (int r = rotation & 3; r > 0; r--)
	{
		// right by 90 degrees with y up: (x, y) -> (y, -x)
		for (int col = 0; col < 4; col++)
		{
			float cx = mvp[col * 4], cy = mvp[col * 4 + 1];
			mvp[col * 4] = cy, mvp[col * 4 + 1] = -cx;
		}
	}
	frame_d3d11_opt_t opt;
	memset(&opt, 0, sizeof(opt));
	opt.version = LIBRASHADER_CURRENT_VERSION;
	opt.total_subframes = 1;
	opt.current_subframe = 1;
	opt.frames_per_second = 60;
	libra_error_t e = f->frame(&c, ctx, frame, image, out, &vp, mvp, &opt);
	if (e)
	{
		if (f->error_free)
			f->error_free(&e);
		return false;
	}
	return true;
}

// ---------------------------------------------------------------------------

void RAShader::ResolvePath(const char* path, char* out, int outlen)
{
	bool abs = (path[0] && path[1] == ':') || path[0] == '\\' || path[0] == '/';
	if (abs)
		out[0] = 0;
	else
		ExeDir(out, outlen);
	strncat(out, path, outlen - strlen(out) - 1);
}

void RAShader::DisplayName(const char* path, char* out, int outlen)
{
	const char* n = path;
	for (const char* p = path; *p; p++)
	{
		if (IsDBCSLeadByte((BYTE) *p) && p[1])
			p++;
		else if (*p == '\\' || *p == '/')
			n = p + 1;
	}
	strncpy(out, n, outlen - 1);
	out[outlen - 1] = 0;
	char* dot = strrchr(out, '.');
	if (dot && !_stricmp(dot, ".slangp"))
		*dot = 0;
}
