# uv.dll for Release and Test builds

The `uv.dll` that cocos2d ships (`cocos2d/external/uv/prebuilt/win32`) is a Debug build: it needs `VCRUNTIME140D.dll` and `ucrtbased.dll`, which only exist where Visual Studio is installed. A Release package fails to start elsewhere.

This one is libuv v1.23.1 (the version of the bundled headers) built Release, x86, `/MD`:

```
cmake -S libuv -B build -G "Visual Studio 17 2022" -A Win32 -DBUILD_TESTING=OFF -DBUILD_SHARED_LIBS=ON
cmake --build build --config Release
```

`tools\make_dist.ps1` copies it over the engine one for the Test and Release configurations (Debug keeps the Debug DLL).
