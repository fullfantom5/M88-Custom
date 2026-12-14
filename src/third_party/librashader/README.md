# librashader C header

`librashader.h` is from librashader v0.12.0 (https://github.com/SnowflakePowered/librashader,
tag `librashader-v0.12.0`, `include/`). It is MIT-licensed; see the notice at the top of the file.
`win32/rashader.cpp` uses it to load `librashader.dll` at run time.

The DLL itself (MPL-2.0 or GPL-3.0) is not part of this repository. M88 is a 32-bit program, so it
needs a 32-bit (i686) build of the DLL, which the project's releases don't provide. Build it from
the same tag with Rust and the `i686-pc-windows-msvc` target:

    rustup target add i686-pc-windows-msvc
    set CARGO_TARGET_I686_PC_WINDOWS_MSVC_RUSTFLAGS=-C target-feature=+crt-static
    cargo run -p librashader-build-script -- --profile release --target i686-pc-windows-msvc -- --no-default-features --features runtime-d3d11

Then put `target/i686-pc-windows-msvc/release/librashader.dll` next to `M88.exe`. It has to match
C ABI 2 (`LIBRASHADER_CURRENT_ABI`).

Why these options:

- `--features runtime-d3d11` builds only the Direct3D 11 runtime, which is all M88 uses. With the
  default features, the 32-bit DLL imports `_D3DXGetShaderConstantTable@8` from `D3DX9_43.dll` for
  the D3D9 runtime. `D3DX9_43.dll` doesn't export that decorated name, so `LoadLibrary` fails with
  error 127.
- `+crt-static` links the C and C++ runtimes into the DLL. The shader compilers in it (glslang,
  SPIRV-Cross) are C++, and when they're built with MSVC 17.10 or later they crash on an older
  `MSVCP140.dll`. Many PCs still have an old 32-bit one (14.15 here), even when the 64-bit one is
  current.
