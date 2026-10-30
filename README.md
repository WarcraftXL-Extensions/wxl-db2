# wxl-db2

A WarcraftXL extension that reads modern DB2 tables (WDC1, WDC2, WDC3 and WDC5) from the client's
archives and publishes what other extensions need from them. Nothing is converted or written to disk.

## Services

| Service | Version | Header | What it answers |
|---|---|---|---|
| `wxl.db2` | 1 | `src/api/Db2Api.h` | Load any WDC5 table from a declaration (fields, relations) and read its rows by field name |
| `wxl.fdid` | 2 | `src/api/FdidApi.h` | FileDataID or MaterialResourcesID to client path (TextureFilePath, ModelFilePath, TextureFileData) |
| `wxl.light` | 1 | `src/api/LightApi.h` | The light at a map position and time of day (Light, LightData, LightParams, LightSkybox), and at the camera each frame |
| `wxl.modeldata` | 1 | `src/api/ModelDataApi.h` | ModelFileData rows (LOD count, bounds, resources) by FileDataID or model path |
| `wxl.appearance` | 2 | `src/api/AppearanceApi.h` | Character and creature appearance recipes: geosets, texture layers, attached models, customization options |

A consumer copies the header it uses and asks for the service:

```cpp
static wxl::Service<WXL_FdidApi> g_fdid("wxl.fdid", WXL_FDID_API_VERSION);
const char* path = g_fdid ? g_fdid->ResolveTexture(fileDataId) : nullptr;
```

Tables load on first use. A missing or refused table is logged and the calls that need it answer
"not found".

## Requirements

- The 3.3.5a client (build 12340) with WarcraftXL 1.3.
- The DB2 files in the client's archives under `DBFilesClient\`, or loose beside the client
  (`DBFilesClient\<name>.db2`, `Data\Patch-Z.MPQ\DBFilesClient\<name>.db2`).

## Build

Against an installed WarcraftXL SDK, as a Win32 (x86) DLL:

```sh
cmake -S . -B build -A Win32 -DCMAKE_PREFIX_PATH=<sdk-prefix>   # find_package(WarcraftXL 1.3)
cmake --build build --config Release
```

From Linux, use the xwin x86 toolchain (`-DCMAKE_TOOLCHAIN_FILE=.../windows-x86.cmake -G Ninja`).

## Test

```sh
ctest --test-dir build -C Release
```

- `wxl-db2-load` loads the DLL in the SDK's fake host and checks what it publishes.
- `wxl-db2-decode-test` decodes WDC5 and WDC3 tables built in memory and checks the lookups.
- `wxl-db2-string-test` reads the string fields of tables built in memory.
- `wxl-db2-abi` holds the published tables' layouts and versions to `abi.lock` (it needs LuaJIT and
  clang); `cmake --build build --target wxl-db2-abi-update` rewrites the lock once the versions moved.

Cross-compiled, set `CMAKE_CROSSCOMPILING_EMULATOR` to a wine runner.

## Install

`cmake --install build --prefix <client>` puts `wxl-db2.dll` and `wxl.json` in
`<client>/Extensions/wxl-db2/`, where the core loads them. `-DCLIENT_PATH=<client>` copies them there
after each build.

## Layout

```
src/
├── Module.cpp       the extension entry: publishes the services, starts the light refresh
├── api/             the published service headers
├── services/        one file per service: the C tables over the stores
├── decode/          WDC5 and WDC1/2/3 decoders (no client code)
├── table/           declared tables (Db2Table) and fixed-record tables (Wdc123File)
├── io/              whole-file reads from disk and from the client's archives
└── schemas/         the stores: fdid, model, light, appearance
tests/               the decoder and string tests
```

## License

GPL-3.0-or-later.
