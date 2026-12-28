# Building b2d on Windows

`b2d` is designed so its native C layer (`native/net.c`, `native/http.c`, `native/files.c`, `native/shim.c`, Box2D, Box3D) compiles cleanly with `#ifdef _WIN32` portability paths using Winsock2 (`ws2_tcpip.h`, `iphlpapi.h`), Windows CNG (`bcrypt.h`), and SDL3.

## Prerequisites (MSYS2 / MinGW-w64 or LLVM-MinGW)

Install the native dependencies (SDL3, FreeType, libvorbisfile, libmpg123):

```powershell
# MSYS2 UCRT64 shell
pacman -S mingw-w64-ucrt-x86_64-clang mingw-w64-ucrt-x86_64-sdl3 \
          mingw-w64-ucrt-x86_64-freetype mingw-w64-ucrt-x86_64-libvorbis \
          mingw-w64-ucrt-x86_64-mpg123
```

## Windows Link Libraries

When linking on Windows (`_WIN32`), link against:

- `SDL3`
- `opengl32`
- `freetype`
- `vorbisfile`
- `mpg123`
- `ws2_32` (Winsock2 UDP/TCP networking & dual-stack IPv6)
- `iphlpapi` (LAN interface discovery via `GetAdaptersAddresses`)
- `bcrypt` (CSPRNG for X25519 keys & nonces via `BCryptGenRandom`)

## Platform Notes

- **Single-file packing (`B2D_PACK`)**: Uses `GetModuleFileNameA` on Windows instead of `/proc/self/exe` so self-contained `.exe` bundles unpack assets identically to Linux `.b2d` binaries.
- **Networking**: Dual-stack IPv6+IPv4 UDP (`IPV6_V6ONLY = 0`), DNS resolution, X25519 + ChaCha20-Poly1305 AEAD, STUN, and NAT relay work identically on Windows, Linux, Android, and WebAssembly.
- **File dialogs & multi-monitor**: Handled directly by SDL3 (`SDL_ShowOpenFileDialog`, `SDL_ShowSaveFileDialog`, `SDL_GetDisplays`).
- **Graphics**: Uses OpenGL 4.5 (or OpenGL ES 3.1 via ANGLE with `B2D_ES=1`).
