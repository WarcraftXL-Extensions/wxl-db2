<div align="center">

<img src="docs/assets/banner.svg" alt="wxl-db2" width="100%">

[![License](https://img.shields.io/badge/license-GPLv3-d49a45?style=flat-square&labelColor=0a0a0a)](LICENSE)
[![Client](https://img.shields.io/badge/client-3.3.5a%20·%2012340-c9ccd1?style=flat-square&labelColor=0a0a0a)](#-install)
[![SDK](https://img.shields.io/badge/SDK-1.3-d49a45?style=flat-square&labelColor=0a0a0a)](https://github.com/WarcraftXL/wxl-sdk)
[![Services](https://img.shields.io/badge/services-5-c9ccd1?style=flat-square&labelColor=0a0a0a)](#%EF%B8%8F-for-developers)

[Install](#-install) · [Settings](#%EF%B8%8F-settings) · [For developers](#%EF%B8%8F-for-developers) · [Build](#-build-from-source) · [Troubleshooting](#-troubleshooting)

</div>

---

## ✨ What it does

wxl-db2 is a [WarcraftXL](https://github.com/WarcraftXL/wxl-core) extension that reads the data
tables (`.db2` files) of newer clients: some of the client's own tables load from them directly, and
other extensions' questions are answered from the rest.

- **The client's liquid tables.** When your data holds `DBFilesClient\LiquidType.db2` and
  `DBFilesClient\LiquidMaterial.db2`, the liquid types and materials they add load beside the client's
  own, so the water, lava and slime of newer maps have their own types. Every type the client's own
  tables already have stays exactly as they load it. Without the `.db2` files the client's own tables
  load as always.
- **The client's ground effect tables.** When your data holds `DBFilesClient\GroundEffectTexture.db2`
  and `DBFilesClient\GroundEffectDoodad.db2`, the ground effects (the grass, flowers and pebbles a
  terrain texture scatters) and the doodads they add load beside the client's own, so newer maps'
  textures find theirs. A doodad's model, named by number in the `.db2`, gets its file's path from the
  name tables below (a model no table names yet keeps the name `fdid\<number>.m2`).
- **Asset numbers to file names.** Newer content names its textures and models by number; wxl-db2
  turns that number into the file's path from two small tables in your data, no `listfile.csv` needed
  (see *Where the names come from*). One lookup serves every extension.
- **Lighting.** The light, sky and fog colours at a place and time of day, worked out from the
  lighting tables (the 12.1.7 layouts of `Light`, `LightData`, `LightParams` and `LightSkybox`, whole or
  reduced to a map), and kept up to date at the camera every frame. Light positions are the game coordinates
  of the table, yards, as the client's own rows are once it has transformed them.
- **Model facts.** For a model: how many levels of detail it has, its bounds and its resources.
- **Appearances.** For a character or a creature: which parts show, which textures are painted where,
  which extra models are worn, and the customization options a character offers.
- **Any other table.** An extension can describe a table of its own and read its rows by field name.

Nothing is converted or written to disk: the tables are read from the client's files, the liquid
and ground effect tables at start, the others when first needed.

## 📦 Install

1. Install [WarcraftXL](https://github.com/WarcraftXL/wxl-core#-install).
2. Copy the `wxl-db2` folder (`wxl-db2.dll` and `wxl.json`) into `Extensions\`, next to `Wow.exe`.
3. Start the game.

The `.db2` files themselves come from your own data: in the client's archives under `DBFilesClient\`,
or loose next to `Wow.exe` (`DBFilesClient\<name>.db2`).

```
World of Warcraft\
├── Wow.exe
├── WarcraftXL.dll
└── Extensions\
    └── wxl-db2\
        ├── wxl-db2.dll
        └── wxl.json
```

## ⚙️ Settings

| Setting | Default | What it does |
|---|---|---|
| `NativeTables` | on | The liquid types and materials, ground effects and their doodads `.db2` files add, when your data holds them, beside the client's own (which stay as they load). Off: the client's own tables, untouched. |

| `ListfileFallback` | off | Developer. Also read the content packs' `listfile.csv` files (`World\Maps\<map>\listfile.csv`, then a root `listfile.csv`) for the numbers the name tables do not name. Off: no `listfile.csv` is read. |

A change takes effect on the next launch.

### Where the names come from

A FileDataID is turned into a path from two `.db2` tables keyed by FileDataID, each record holding the
number and its path (the layout DB2Gen writes, WDC1 with an inline id):

| Table | Holds |
|---|---|
| `DBFilesClient\TextureFilePath.db2` | `.blp` paths |
| `DBFilesClient\ModelFilePath.db2` | `.m2 .wmo .skin .anim .phys .bone .skel` paths |

- They are read on the first lookup, through the client's archives like any other table, then again, per
  map, from `World\Maps\<map>\DBFilesClient\` when a map's folder carries its own.
- Tables are **merged**: a later table wins on a conflict (logged once, with the count), the ids it does not
  name still answer from the earlier ones. The client's archives show one copy of a file per name, so
  tables meant to add to each other must sit under different names (the data's, and each map's folder).
- Paths come out with `\` separators whatever the table holds (`/` is turned into `\`); the case is the
  table's own. A number no table names gives `fdid\<number>.<extension>`.
- A table that is not of this shape (wrong magic, record size, truncated, a path offset or string block that
  does not fit) is refused with a `names: <path> refused: <why>` line and the others are kept.
- Memory: a table is its file's bytes as read, kept as one block (records sorted by number are searched in
  place; an unsorted table gets one array of positions), with no allocation per row. Looking a model path up by
  name (`ResolveModelId`) builds, on first use, one sorted array of 12-byte entries.

## 🛠️ For developers

| | |
|---|---|
| Services | the five below, each declared in its header under [src/api/](src/api) (a consumer keeps a copy) |
| Formats | WDC1, WDC2 and WDC3 (fixed-record tables) and WDC5 (declared tables; sparse WDC5 tables are refused) |
| Events | `OnFrame` (a render script that refreshes the light at the camera) |
| Hooks and patches | none |
| Permissions | none (no `low_level`) |
| Load stage | `engine` (the default) |

| Service | Version | Header | What it answers |
|---|---|---|---|
| `wxl.db2` | 1 | [Db2Api.h](src/api/Db2Api.h) | Load a WDC5 table from a declaration (fields, relations) and read its rows by field name |
| `wxl.fdid` | 3 | [FdidApi.h](src/api/FdidApi.h) | FileDataID to the path the client opens (the TextureFilePath / ModelFilePath tables), with a fallback name; MaterialResourcesID to a texture path (TextureFileData) |
| `wxl.light` | 1 | [LightApi.h](src/api/LightApi.h) | The light at a map position and time of day (Light, LightData, LightParams, LightSkybox), and at the camera each frame |
| `wxl.modeldata` | 1 | [ModelDataApi.h](src/api/ModelDataApi.h) | ModelFileData rows (LOD count, bounds, resources) by FileDataID or model path |
| `wxl.appearance` | 2 | [AppearanceApi.h](src/api/AppearanceApi.h) | Character and creature appearance recipes: geosets, texture layers, attached models, customization options |

A consumer copies the header it uses and asks for the service: `wxl.fdid` has a C++ side
(`src/api/Fdid.hpp`), the other tables their traits (`src/api/Services.hpp`), so
`Service<WXL_LightApi>` finds them.

```cpp
#include "api/Fdid.hpp"

#include <wxl/wxl.hpp>

using namespace wxl;

namespace
{
    const Service<Fdid> g_fdid;

    // The texture's path, or nullptr when wxl-db2 is absent or no table names the id.
    const char* TexturePath(uint32_t fileDataId)
    {
        if (!g_fdid)
            return nullptr;

        return g_fdid->Name(fileDataId);
    }
}
```

Tables load on first use. A missing or refused table is logged, and the calls that need it answer
"not found". A declared table is read from a loose file first (`DBFilesClient\<name>.db2`, then
`Data\Patch-Z.MPQ\DBFilesClient\<name>.db2`, an unpacked patch archive), then from the client's
archives; the WDC1/2/3 path tables from a loose file, then the archives.

```
src/
├── Module.cpp       the extension entry: publishes the services, starts the light refresh
├── api/             the published service headers
├── services/        one file per service: the C tables over the stores
├── decode/          WDC5 and WDC1/2/3 decoders (no client code)
├── table/           declared tables (Db2Table) and fixed-record tables (Wdc123File)
├── io/              whole-file reads from disk and from the client's archives
└── schemas/         the stores: fdid, model, light, appearance
tests/               the decoder, string and flat-storage tests, the footprint tool
```

### Memory: flat storage

A decoded table is one contiguous block, not one allocation per row:

- **Values**: one block with a fixed record stride. Each physical column (each element of an array) is stored
  as wide as its largest value needs, 0 (always zero), 1, 2 or 4 bytes, and is read back widened to the 32-bit
  value the API returns, so no value changes.
- **Strings**: one blob per table, shared by every row (and every copy).
- **Rows**: 12-byte handles (`id`, `parentId`, `record`) in one vector. The `void*` row handles of `wxl.db2`
  point into it and stay valid until the table is released; the C API and its ABI are unchanged.
- **Copy table**: a copy is a handle of its own that points at its source's record: no values are duplicated.
  Copies resolve in destination-id order.
- **id to row**: a dense array when the ids span at most twice the row count (`wdc5::kDenseRatio`, at most
  8 bytes a row, one read per lookup); otherwise a sorted `uint32` id array searched by bisection (4 bytes a
  row when the file lists its rows by ascending id, plus a 4-byte row number each when it does not). Ids at 0,
  2^31 and 2^32-1 are plain values. When an id repeats, the last row wins, as before.

The 4-byte widening is kept at the API only: nothing in storage is wider than its data. Every physical
column is still decoded (a declaration must list them all); dropping the undeclared ones is not done.

`wxl-db2-footprint` loads real files twice, in the previous layout (a vector per row and a hash of ids,
kept in `tests/ReferenceTable.hpp`) and flat, checks that every row, value, string and lookup reads back
identical, and prints the heap each holds. It reads the `DBFilesClient\` folder named by
`WXL_DB2_CLIENT_DBFILES` and the 12.1.7 `TextureFileData`, `ModelFileData` and `CreatureDisplayInfo`
in the folder named by `WXL_DB2_REFERENCE_12_1_7`, or the folders and files named on its command line; it is skipped when none exist.

The liquid tables' loads are also installed as a static library with a CMake package:
`find_package(wxl-db2-tables CONFIG)` gives `wxl-db2::tables`; `tables/LiquidTables.hpp` loads a client
table object, `tables/StockFiles.hpp` serves the client's file reads from folders in a test that lays the
stock `Wow.exe` (the SDK's stock test kit).

## ⚡ Build from source

An x86 (Win32) DLL, against an installed [WarcraftXL SDK](https://github.com/WarcraftXL/wxl-sdk) 1.3
(`find_package(WarcraftXL 1.3)`):

```sh
cmake -S . -B build -A Win32 -DCMAKE_PREFIX_PATH=<sdk prefix>
cmake --build build --config Release
ctest --test-dir build -C Release
```

From Linux, configure with an x86 Windows toolchain file (clang-cl) and Ninja in place of `-A Win32`,
and set `CMAKE_CROSSCOMPILING_EMULATOR` to wine before configuring so ctest runs the tests. The result
is `build/Extensions/wxl-db2/`; `-DCLIENT_PATH=<client folder>` copies it into a client after each
build, and `cmake --install build --prefix <client>` puts it in `<client>/Extensions/wxl-db2/`.

The tests, declared in the root `CMakeLists.txt`:

- `wxl-db2-load` loads the DLL in the SDK's fake host and checks what it publishes;
- `wxl-db2-decode-test` decodes WDC5 and WDC3 tables built in memory and checks the lookups;
- `wxl-db2-string-test` reads the string fields of tables built in memory;
- `wxl-db2-flat-test` checks the flat storage on tables built in memory (dense and sorted indexes, ids at 0, 1, 2^31
  and 2^32-1, duplicate ids, copy tables, strings, column widths) against the previous layout;
- `wxl-db2-footprint` is the parity check and the byte count on real tables (above);
- `wxl-db2-liquid-stock` runs the liquid tables' loads beside the stock `Wow.exe`'s own (`WXL_WOW_EXE`):
  the client's `.dbc` files give the same tables byte for byte, made-up `.db2` files fill every field,
  and beside a `.dbc` they only add the ids it lacks;
- `wxl-db2-liquid-bindings` loads a newer client's liquid tables (`WXL_DB2_DIR`) and compares each row
  with another reader's dump (`WXL_DB2_ORACLE`), alone and beside the client's own `.dbc`
  (`WXL_DB2_STOCK_DBC`); `wxl-db2-bindings` checks the committed bindings
  against the table definitions (`WXL_DBD_DIR`). Both are skipped without those folders;
- `wxl-db2-liquid-export` loads a map's reduced liquid tables (`WXL_DB2_EXPORT_DIR`) beside the full retail files
  (`WXL_DB2_REFERENCE_DIR`): every row equal, then beside the client's `.dbc` (`WXL_DB2_STOCK_DBC`) every type found;
  `wxl-db2-light-test` evaluates the lighting of a `DBFilesClient\` folder (`WXL_DB2_LIGHT_ROOT`, `WXL_DB2_LIGHT_EXPECT`
  `full` or `export`) against values an independent reader gave. Both are skipped without those folders;
- `wxl-db2-baseline` checks that the replaced loads still start from the client functions they copy;
- `wxl-db2-abi` holds the published tables' layouts and versions to `abi.lock` (it needs LuaJIT and
  clang); `cmake --build build --target wxl-db2-abi-update` rewrites the lock once the versions moved.

## 🩺 Troubleshooting

wxl-db2's lines are in `Logs\wxl-core.log`, tagged `wxl-db2`.

| Symptom | Look at |
|---|---|
| Newer textures or models do not show | the `names:` lines: which tables were found (`DBFilesClient\TextureFilePath.db2`, `ModelFilePath.db2`), how many rows and bytes each holds, `names: ... refused: <why>` for a malformed one, `names: no TextureFilePath.db2 or ModelFilePath.db2 ...` when the data holds neither. Developer: `ListfileFallback = true` reads `listfile.csv` files again |
| A table does not load | `DB2: <name> not found`, `DB2: unable to read <path>`, or the decoder's reason (`not a supported DB2`, `layout hash does not match`) |
| Lighting, model or appearance answers are empty | the `lightdb:`, `db2-modeldata:` or `appearance:` line names the table that failed |

## 📄 License

Released under the **GNU General Public License v3.0 or later** - see [LICENSE](LICENSE).
