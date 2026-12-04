<div align="center">

<img src="docs/assets/banner.svg" alt="wxl-db2" width="100%">

[![License](https://img.shields.io/badge/license-GPLv3-d49a45?style=flat-square&labelColor=0a0a0a)](LICENSE)
[![Client](https://img.shields.io/badge/client-3.3.5a%20Â·%2012340-c9ccd1?style=flat-square&labelColor=0a0a0a)](#-install)
[![SDK](https://img.shields.io/badge/SDK-1.2-d49a45?style=flat-square&labelColor=0a0a0a)](https://github.com/WarcraftXL/wxl-sdk)
[![Services](https://img.shields.io/badge/services-6-c9ccd1?style=flat-square&labelColor=0a0a0a)](#%EF%B8%8F-for-developers)

[Install](#-install) Â· [Settings](#%EF%B8%8F-settings) Â· [For developers](#%EF%B8%8F-for-developers) Â· [Build](#-build-from-source) Â· [Troubleshooting](#-troubleshooting)

</div>

---

## âœ¨ What it does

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
- **Sounds.** A sound id is a `SoundKit` id (Blizzard kept the `SoundEntries` ids when it made
  `SoundKit`). When the client's sound engine asks for an id its own `SoundEntries.dbc` lacks, the kit of
  that id in `DBFilesClient\SoundKit.db2` and its files in `SoundKitEntry.db2` become one of the engine's
  own kits, built once: zone music, ambiences, intros, footsteps, spell and Lua sounds play retail ids as
  they are. The sound tables (`ZoneMusic`, `SoundAmbience`, `ZoneIntroMusicTable`, `TerrainType`,
  `TerrainTypeSounds`, `FootstepTerrainLookup`) add the retail rows of the ids the client's files lack,
  so an area or a WMO naming a retail music, ambience, intro or ground type finds it. An id the client's
  own tables hold keeps the client's row.
- **Creatures, game objects and emotes.** The display tables (`CreatureDisplayInfo`, `CreatureModelData`,
  `CreatureDisplayInfoExtra`, `GameObjectDisplayInfo`) and `Emotes` add the retail rows of the ids the client's
  files lack, in the client's own record layout: a server can spawn a retail creature or game object by its retail
  display id, and play a retail emote. A creature's skins are written as the client writes its own (the file's
  name, in the model's folder), a model's path comes from the name tables below, a humanoid's baked texture from
  its material (`TextureFileData`, the HD one when it has one). The columns that name rows of tables wxl-db2 does
  not add to (creature sounds, blood, particle colours, effect packages, camera effects, the retail
  customization and worn items) keep the record's empty value. Two kinds of added rows the client could not draw
  leave the index: a `CreatureDisplayInfoExtra` row of a race its `ChrRaces` lacks (the character code reads its
  variations by race with no bound), and a `CreatureDisplayInfo` row whose model `CreatureModelData` lacks; a
  display whose extra row went shows without one. An id the client's own tables hold keeps the client's row (and
  its files). An emote's animation past the client's 506 (0..505) is skipped by its animation code.
- **Races.** `ChrRaces` adds a row for each race your data's `chrraces.db2` holds and the client lacks (the Kul
  Tirans' 32, the Mechagnomes' 37), so an NPC of that race is drawn with its own look. A race past 32 is added only
  when its retail row gives it a bit of a 32-bit race mask (`PlayableRaceBit`): the client makes a race's bit as
  `1 << (race - 1)` wherever it tests one, and past 32 that folds onto another race's bit unless an extension makes
  the client read `PlayableRaceBit` there (wxl-db2 does not). **An added race is never a player's**: its row holds the
  client's own flag for a race no player takes, as its rows of Fel Orcs or Skeletons do, so the creation screen never lists
  it and no item tooltip names it. `CharBaseInfo` (which class a race may be) adds the retail rows of the races
  `ChrRaces` holds and the client's file gives no class retail gives them too, less the classes the client does not
  know: what an extension that opens such a race to players needs for its class buttons and its spells' skill lines. A
  file row retail does not have (a class of your own, past retail's) leaves the race its retail classes.
- **Spell visuals.** When your data holds the retail spell visual tables (`SpellVisual`, `SpellVisualEvent`,
  `SpellVisualKit`, `SpellVisualKitEffect`, `SpellVisualKitModelAttach`, `SpellVisualEffectName`, `SpellVisualAnim`,
  and `SpellVisualMissile` for the projectiles), their visuals become the client's own `SpellVisual`, `SpellVisualKit`, `SpellVisualKitModelAttach` and
  `SpellVisualEffectName` rows (see *Spell visuals: what a retail visual becomes*), so a spell naming a retail visual
  plays it with the client's own visual code. Here the retail row **replaces** the client's row of its id (Blizzard
  kept the ids, and most shared ids hold the same content), and a retail kit's model attaches replace the client's
  rows of that kit; every other row stays as the client loads it. An effect name the client already holds keeps the
  client's name (the client finds some by name, `HARDCODED Mount Poof`).
- **Weapon enchantment visuals.** When your data holds the retail `ItemVisuals` and `SpellItemEnchantment` tables,
  their visuals become the client's own `ItemVisuals` rows, each naming one `ItemVisualEffects` row per retail model
  (rows wxl-db2 makes, ids after the client's own, the model's path from the name tables), so an enchantment shown on
  a weapon draws the retail glow with the client's own code. The retail row wins: a retail visual **replaces** the
  client's row of its id; an enchantment the client holds takes the retail visual and keeps the rest of its row (what
  a server's enchantment does, its name); an enchantment only retail holds is added with its name and visual alone (a
  visual a server can show, never an enchantment it applies). A visual whose models hold more particle and ribbon
  emitters than `ItemVisualMaxEmitters` is left out (see *Weapon enchantment visuals: what a retail visual becomes*).
- **Particle colours.** When your data holds the retail `ParticleColor` table, its rows join the client's own
  `ParticleColor`, the retail row **replacing** the client's row of its id (Blizzard kept the client's 106 ids; 103
  hold the same colours) and the ids only retail holds added. An item display's `ParticleColorID` recolours the
  particles of the item's model (colour indices 11 to 13); the client paints them **green** when the id is not 0 and
  the table has no row for it, so a retail display's id needs this table (see *Particle colours*).
- **Asset numbers to file names.** Newer content names its textures, models and sounds by number; wxl-db2
  turns that number into the file's path from small tables in your data, no `listfile.csv` needed
  (see *Where the names come from*). One lookup serves every extension.
- **Lighting.** The light, sky and fog colours at a place and time of day, worked out from the
  lighting tables (the 12.1.7 layouts of `Light`, `LightData`, `LightParams` and `LightSkybox`, whole or
  reduced to a map), and kept up to date at the camera every frame. Light positions are the game coordinates
  of the table, yards, as the client's own rows are once it has transformed them.
- **Model facts.** For a model: how many levels of detail it has, its bounds and its resources.
- **Appearances.** For a character or a creature: which parts show, which textures are painted where,
  which extra models are worn, and the customization options a character offers.
- **Any other table.** An extension can describe a table of its own and read its rows by field name.

Nothing is converted or written to disk: the tables are read from the client's files, the liquid,
ground effect, sound, display, emote, spell visual and weapon enchantment visual tables at start, the others when
first needed.

## ðŸ“¦ Install

1. Install [WarcraftXL](https://github.com/WarcraftXL/wxl-core#-install).
2. Copy the `wxl-db2` folder (`wxl-db2.dll` and `wxl.json`) into `Extensions\`, next to `Wow.exe`.
3. Start the game.

The `.db2` files themselves come from your own data: in the client's archives under `DBFilesClient\`,
or loose next to `Wow.exe` (`DBFilesClient\<name>.db2`).

```
World of Warcraft\
â”œâ”€â”€ Wow.exe
â”œâ”€â”€ WarcraftXL.dll
â””â”€â”€ Extensions\
    â””â”€â”€ wxl-db2\
        â”œâ”€â”€ wxl-db2.dll
        â””â”€â”€ wxl.json
```

## âš™ï¸ Settings

| Setting | Default | What it does |
|---|---|---|
| `NativeTables` | on | The liquid types and materials, ground effects and their doodads, the sound tables and the sound kits, the creature and game object displays and the emotes `.db2` files add, when your data holds them, beside the client's own (which stay as they load). Off: the client's own tables and sounds, untouched. |

| `RetailSpellVisuals` | on | With `NativeTables`: the retail spell visuals your data holds made into the client's `SpellVisual`, `SpellVisualKit`, `SpellVisualKitModelAttach` and `SpellVisualEffectName` rows, each replacing the client's row of its id. Off: the client's own spell visuals. |
| `RetailSpellAnimations` | on | With `RetailSpellVisuals`: a kit animation the client could not play as retail names it: by `AnimKitID` (no animation of its own), the animation kit's first `AnimKitSegment` (by `OrderIndex`); past the client's `AnimationData` (505), the first of its retail `AnimationData.Fallback` the client has (Stand is none). Off: only the ids the client holds (a retail kit then often plays no cast animation): to compare. |
| `RetailSpellAttachments` | on | With `RetailSpellVisuals`: the model attaches the client would draw on the unit's feet: an origin (-1) attach a positioner places on an attachment of the unit goes on that attachment (the first state's source: `Positioner`, `PositionerState`, `PositionerStateEntry`), without the positioner's motion or transform; an attach on the virtual attachment 56 (`VirtualSpellDirected`, which no model holds) goes on 38 (`SpellHandDirected`). Off: as retail names them: to compare. |
| `RetailSpellMoments` | on | With `RetailSpellVisuals`: a moment's second kit joins its first (effects, sound and animation where the first has none), a visual without a channel kit plays its precast kit while the spell channels (a spell the client channels and retail does not, Blizzard), a persistent area kit's first model becomes its world effect (what the area's dynamic object draws). Off: the first kit of each moment: to compare. |
| `RetailLoneKits` | on | With `RetailSpellVisuals`: the kits of the files no visual reaches (an export's `spell_visual_kits`) made too, as kits that last on a unit (an origin attach on Base, 19): the prop kits an emote names (`Emotes.SpellVisualKitID`: 29521 the scroll of 483 STATE_READ, 87008 the hammer and nail of 887) or stands for (84024 the crate), which wxl-modern-m2 (`EmoteProps`) plays on a unit in that emote. An effect name only their attaches name, all at one scale, takes that scale in its `Scale`, `MinAllowedScale` and `MaxAllowedScale` (the client's attach has no scale: `CEffect::UpdateAttachment` 0x006F8C50 scales by the name, within its window): the crate at 0.5, the barrel at 0.6. Off: no kit beyond what the visuals reach (no prop then): to compare. |
| `RetailSpellMissiles` | on | With `RetailSpellVisuals`: each retail visual's projectile (the first row of its `SpellVisualMissile` set: model, sound, follow-ground, motion, attachments) and the visual flags the client reads, as the client's `SpellVisual` row holds them. Off: a retail visual has no projectile and no flag (one in place of a client's visual then loses its projectile): to compare. |
| `RetailItemVisuals` | on | With `NativeTables`: the retail weapon enchantment visuals your data holds (`ItemVisuals`, `SpellItemEnchantment`) made into the client's `ItemVisualEffects`, `ItemVisuals` and `SpellItemEnchantment` rows, the retail row winning. Off: the client's own weapon enchantment visuals. |
| `ItemVisualMaxEmitters` | 15 | With `RetailItemVisuals`: the most particle and ribbon emitters a retail visual may hold over its five weapon attachments (the models' headers, read once at start); a heavier visual is left out and the client's row of its id stays. 0: no limit. |
| `RetailParticleColors` | on | With `NativeTables`: the retail particle colours your data holds (`ParticleColor.db2`) joined to the client's `ParticleColor`, each replacing the client's row of its id. Off: the client's own `ParticleColor` (an id only retail holds then paints an item's particles green). |
| `RetailRaces` | on | With `NativeTables`: the races your data's `chrraces.db2` holds and the client's `ChrRaces` lacks, added as 3.3.5 rows, each a race no player takes. Off: the client's own races; an NPC of another race is then drawn without its extra row. |
| `RetailRacesPast32` | on | With `RetailRaces`: a race past 32 is added too when its retail row gives it a bit of a 32-bit race mask (`PlayableRaceBit` 0 to 31). Off: no race past 32. |
| `RetailRaceClasses` | on | With `RetailRaces`: the classes your data's `charbaseinfo.db2` gives the races `ChrRaces` holds and the client's `CharBaseInfo` gives no class retail gives them too (a row of a class retail lacks does not count), less the classes `ChrClasses` lacks. Off: the client's own `CharBaseInfo`. |
| `LocalizedTables` | on | The retail tables' texts in your client's language (the `locale` CVar its `Data\<locale>\` archives follow: `frFR`, `deDE`...): a table is read from `DBFilesClient\<locale>\<name>.db2` when your data holds that file (the same rows, its texts in that language; its header must name the locale), else from `DBFilesClient\<name>.db2`. Off, or an `enUS` client: the plain files. |
| `CustomizationClasslessClass` | 16 | A classless class a data patch adds past the retail ids, whose characters a customization requirement's class mask (`ChrCustomizationReq.ClassMask`) asks as `CustomizationClasslessStandIn`'s class: 16 is held by neither the client's nor retail's data (retail's classes are 1 to 15). `0`: none, every class held to its own bit (a class 16 then takes no choice kept from a class: no face, no eye colour of any race). |
| `CustomizationClasslessStandIn` | 1 | With `CustomizationClasslessClass`: the class whose customization the classless class takes, 1 the warrior's (what every class but the death knight and the demon hunter takes). `0`: every class's, every requirement's class mask taken (the death knight's and the demon hunter's choices too), the requirement's other conditions still applying. Log: `customization: class 16 takes class 1's customization`. |
| `ListfileFallback` | off | Developer. Also read the content packs' `listfile.csv` files (`World\Maps\<map>\listfile.csv`, then a root `listfile.csv`) for the numbers the name tables do not name. Off: no `listfile.csv` is read. |

A change takes effect on the next launch.

### Texts in your language

A retail `.db2` file holds the texts of **one** locale (its header's `locale` field: `0x1` enUS, `0x4` frFR). The
plain files your data ships are usually enUS; a translated table sits beside it under the locale's folder:

```text
DBFilesClient\chrraces.db2         the rows, English texts
DBFilesClient\frFR\chrraces.db2    the same rows, French texts
```

Every table wxl-db2 reads, and every table another extension asks the `wxl.db2` service for, is looked for in the
client's locale first: the `locale` CVar (Config.wtf), which the client also opens its `Data\<locale>\` archives by, read
once at the first table load; an unknown value falls back to `GetLocale()`'s, then enUS. `GetLocale()` reads another
value (the language Wow.ini sets, among others), logged beside it. A locale file whose
header names another locale is refused and the plain file read. The client's own `.dbc` tables are not touched:
they carry their own language columns.

### Where the names come from

A FileDataID is turned into a path from two `.db2` tables keyed by FileDataID, each record holding the
number and its path (the layout DB2Gen writes, WDC1 with an inline id):

| Table | Holds |
|---|---|
| `DBFilesClient\TextureFilePath.db2` | `.blp` paths |
| `DBFilesClient\ModelFilePath.db2` | `.m2 .wmo .skin .anim .phys .bone .skel` paths |
| `DBFilesClient\SoundFilePath.db2` | `.mp3 .ogg .wav` paths (optional: only data that ships newer sounds holds one) |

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

## ðŸ› ï¸ For developers

| | |
|---|---|
| Services | the six below, each declared in its header under [src/api/](src/api) (a consumer keeps a copy) |
| Formats | WDC1, WDC2 and WDC3 (fixed-record tables) and WDC5 (declared tables, sparse ones included: records reached through an offset map, strings inline, read with their string fields declared; their sections under an encryption key are left out) |
| Events | `OnFrame` (a render script that refreshes the light at the camera) |
| Hooks and patches | the table loads replaced (`WowClientDB_Common<T>::Load` of the liquid, ground effect, sound, display and emote tables), `SI2::GetSoundKitDef` replaced, `SI2::InitZoneIntros` followed, the spell visual table loads replaced (`SpellVisual`, `SpellVisualKit`, `SpellVisualEffectName`, `SpellVisualKitModelAttach`) and `SpellVisualsInitialize` followed, the weapon enchantment visual table loads replaced (`ItemVisualEffects`, `ItemVisuals`, `SpellItemEnchantment`), the `ParticleColor` load replaced |
| Permissions | `low_level` (the replaced functions) |
| Load stage | `engine` (the default) |

| Service | Version | Header | What it answers |
|---|---|---|---|
| `wxl.db2` | 3 | [Db2Api.h](src/api/Db2Api.h) | Load a WDC5 table from a declaration (fields, relations) and read its rows by field name; version 2, `LoadWithKinds`: each field declared a value or a string, which a sparse table (`Spell.db2`, `ItemSparse.db2`: strings inline) needs to be read; version 3, `Prefetch`: the file read now and decoded on a thread of its own, for the next load of the same table |
| `wxl.fdid` | 3 | [FdidApi.h](src/api/FdidApi.h) | FileDataID to the path the client opens (the TextureFilePath / ModelFilePath tables), with a fallback name; MaterialResourcesID to a texture path (TextureFileData) |
| `wxl.light` | 4 | [LightApi.h](src/api/LightApi.h) | The light at a map position and time of day (Light, LightData, LightParams, LightSkybox), and at the camera each frame; one set at a time of day; the ZoneLight polygons of a place; the rows of Light, LightParams and LightSkybox as the tables hold them (version 4), for the extension that gives them to the client's own tables |
| `wxl.modeldata` | 1 | [ModelDataApi.h](src/api/ModelDataApi.h) | ModelFileData rows (LOD count, bounds, resources) by FileDataID or model path |
| `wxl.appearance` | 10 | [AppearanceApi.h](src/api/AppearanceApi.h) | Character and creature appearance recipes: geosets (and those the options govern), texture layers, attached models, customization options; a character's choices resolved from the client's appearance bytes (ChrCustomizationConversion), its class and the requirements between choices; the ChrModel of a creature model; an NPC's choices from CreatureDisplayInfoOption by its extra row (version 5, optional table); the display a ChrModel is drawn with (version 6); what a look's choices name beside the recipe (version 7, `ExtrasForCharacter`: its elements counted by target, its faces' bone sets from ChrCustomizationBoneSet, its items' geoset changes from ChrCustItemGeoModify, its conditional model from ChrCustomizationCondModel; the three tables optional); the values each of the client's five appearance bytes may take for a new player of a race, sex and class (version 8, `LegacyValues`: the conversion's values whose choices that player may take); one choice an option from choices given for one character, a player's own list (version 9, `ResolveGivenChoices`: a given choice left out, with its reason, when the set does not hold it, when its option is not the ChrModel's or not its own, when a later one names the same option, or when it needs choices the look lacks (ChrCustomizationReqChoice, one of each option the requirement names); a kept one stands whatever its class or its requirement's kind; the other options resolved from the appearance bytes as before, so no given choice is `ResolveChoices`' own look); who may take a choice (version 10, stateless: the rule a server holding the same tables applies to a player's list, TrinityCore's `ValidateAppearance` hardened: a requirement without a row refuses, ReqType must have bit 0, an achievement, a quest or an item always refuses, the class and race masks, the choices a choice needs one of each option; `RuleForOption`, `RuleForChoice` and `OfferedChoices` for a screen that lists options and choices, `JudgeChoices` the validation entry by entry, `FilterChoices` what is left of a list once the refused entries are out, `CompleteChoices` a whole accepted look around given entries), the client's five appearance bytes nearest to a look (`LegacyBytesForChoices`, the conversion read backwards), and every column of an option and of a choice (`OptionInfo`, `ChoiceInfo`); `LegacyValues` rests on the same rule and answers as before |
| `wxl.sound` | 1 | [SoundApi.h](src/api/SoundApi.h) | A sound kit as the client plays it (the client's own or a retail one): files, volume, distances, flags. Playing one is the client's own `SI2::PlaySoundKit`, which plays any retail id |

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

### A damaged file is refused, the game goes on

A truncated or damaged file is refused whole, with one line naming it and the reason; the client's own table
stays as it loaded it, a service answers "not found":

- every count a file states (records, strings, ids, copies) is checked against the bytes it holds, in 64 bits,
  before anything is sized by it; the sections together state no more than the file, and as many records as the
  header (every 12.1.7 table does);
- an index by id (a pointer for each id from the lowest to the highest) spans at most 16 777 216 ids, a 64 MiB
  index, and a retail sound kit's id stays under that too: the client exits on an allocation it cannot give
  (`SMemAlloc` 0x0076E540 reports it and ends the process), so ids that span further are refused before the index is
  asked for. The limit is a choice, twice the largest id of any 12.1.7 table (8 585 101, a FileDataID);
- no exception leaves a replaced load or a service call (`src/Guard.hpp`): memory running out while a table decodes
  is a refusal like the others, and a load that runs once is marked failed instead of run again.

`wxl-db2-harden-decode` and `wxl-db2-harden-native` hold the cases: every shorter file, every header and section
field set to values no file holds, record bytes that overflow 32 bits, an id column past the fields, ids spanning
gigabytes, and each allocation of a load failed in turn.

```
src/
â”œâ”€â”€ Module.cpp       the extension entry: publishes the services, starts the light refresh
â”œâ”€â”€ api/             the published service headers
â”œâ”€â”€ services/        one file per service: the C tables over the stores
â”œâ”€â”€ decode/          WDC5 and WDC1/2/3 decoders (no client code)
â”œâ”€â”€ table/           declared tables (Db2Table) and fixed-record tables (Wdc123File)
â”œâ”€â”€ io/              whole-file reads from disk and from the client's archives
â””â”€â”€ schemas/         the stores: fdid, model, light, appearance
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

## âš¡ Build from source

An x86 (Win32) DLL, against an installed [WarcraftXL SDK](https://github.com/WarcraftXL/wxl-sdk) 1.2
(`find_package(WarcraftXL 1.2)`):

```sh
cmake -S . -B build -A Win32 -DCMAKE_PREFIX_PATH=<sdk prefix>
cmake --build build --config Release
ctest --test-dir build -C Release
```

From Linux, with llvm-mingw and wine, use the toolchain the SDK installs (it runs the tests under wine):

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=<sdk prefix> \
      -DCMAKE_TOOLCHAIN_FILE=<sdk prefix>/lib/cmake/WarcraftXL/toolchain/mingw-i686.cmake
cmake --build build && ctest --test-dir build
```

The result
is `build/Extensions/wxl-db2/`; `-DCLIENT_PATH=<client folder>` copies it into a client after each
build, and `cmake --install build --prefix <client>` puts it in `<client>/Extensions/wxl-db2/`.

The tests, declared in the root `CMakeLists.txt`:

- `wxl-db2-load` loads the DLL in the SDK's fake host and checks what it publishes;
- `wxl-db2-decode-test` decodes WDC5 and WDC3 tables built in memory and checks the lookups;
- `wxl-db2-string-test` reads the string fields of tables built in memory;
- `wxl-db2-harden-decode` gives the services' decoder damaged tables built in memory (every shorter file, every
  header, section and field-metadata value set to counts no file holds): each is refused with a reason, nothing is
  thrown; `wxl-db2-harden-native` does the same to the replaced loads beside the stock `Wow.exe` (`WXL_WOW_EXE`),
  with ids spanning past the index's limit and each allocation of a load failed in turn: the client's `.dbc` stays
  as `Wow.exe` loads it, nothing is asked of its allocator that it could not give, nothing is thrown;
- `wxl-db2-flat-test` checks the flat storage on tables built in memory (dense and sorted indexes, ids at 0, 1, 2^31
  and 2^32-1, duplicate ids, copy tables, strings, column widths) against the previous layout;
- `wxl-db2-sparse-test` decodes sparse tables built in memory (inline strings, integers of 1, 2 and 4 bytes, arrays,
  the padding of each record to 4 bytes, copies, ids without a record, a section under a key left out, inline ids,
  relationship maps keyed by index and by row id) and refuses damaged ones with their reason (a string field left
  undeclared, a record outside its section or shorter than its fields, a string without its NUL, every shorter file);
- `wxl-db2-sparse-corpus <file.db2> <shapes> [<rows.tsv>] [<loads>]` decodes one real sparse table, writes its rows for
  another reader and prints its decode time and memory (skipped without arguments);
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
- `wxl-db2-sound-kits` translates made-up `SoundKit` / `SoundKitEntry` tables into the client's kits (files, weights,
  volume, flags, distances, the client's ten files, player conditions), then map 2706's kits of the 12.1.7 tables
  (`WXL_DB2_SOUND_DIR`, the full files or an export; skipped without);
- `wxl-db2-sound-stock` runs the sound tables' loads beside the stock `Wow.exe`'s own (`WXL_WOW_EXE`): the client's
  `.dbc` (`WXL_DB2_SOUND_DBC`) gives the same table, beside a `.db2` (`WXL_DB2_SOUND_DIR`) its rows stay and the
  others are added (TerrainType found by its generated id); no footstep index past `TerrainTypeSounds`; the replaced
  `SI2::GetSoundKitDef` answers the client's own kit for its ids, builds a retail kit once into the client's array,
  none for an unknown id, and widens the intro delays (made-up files without the folders);
- `wxl-db2-display-stock` runs the display and emote tables' loads beside the stock `Wow.exe`'s own on real files: the
  client's `.dbc` (`WXL_DB2_DISPLAY_DBC`) gives the same table, beside an export's `.db2` files (`WXL_DB2_DISPLAY_DIR`,
  with its name and `TextureFileData` tables) its rows stay and the others are added with their models, skins, baked
  textures, boxes, animations and sounds; the added extra rows of a race `ChrRaces` lacks leave the index and their
  displays keep none (skipped without the folders);
  `ChrRaces` through its replaced load keeps the `.dbc`'s rows and adds each retail race it lacks as one no player
  takes, past 32 exactly those with a bit of a 32-bit mask (none with `RetailRacesPast32` off); `CharBaseInfo` beside
  the joined races keeps the `.dbc`'s rows and adds the retail classes of the races it has no retail pair for, none of a
  class `ChrClasses` lacks;
- `wxl-db2-baseline` checks that the replaced loads still start from the client functions they copy;
- `wxl-db2-abi` holds the published tables' layouts and versions to `abi.lock` (it needs LuaJIT and
  clang); `cmake --build build --target wxl-db2-abi-update` rewrites the lock once the versions moved.

## ðŸ©º Troubleshooting

wxl-db2's lines are in `Logs\wxl-core.log`, tagged `wxl-db2`.

| Symptom | Look at |
|---|---|
| Newer textures or models do not show | the `names:` lines: which tables were found (`DBFilesClient\TextureFilePath.db2`, `ModelFilePath.db2`), how many rows and bytes each holds, `names: ... refused: <why>` for a malformed one, `names: no TextureFilePath.db2 or ModelFilePath.db2 ...` when the data holds neither. Developer: `ListfileFallback = true` reads `listfile.csv` files again |
| A table does not load | `DB2: <name> not found`, `DB2: unable to read <path>`, or the decoder's reason after the file's path (`DBFilesClient\<name>.db2: WDC5: truncated record block`, `layout hash does not match`, `the header states N records, its sections M`); for a table the client loads, the warning `<Table>: <file> left to the client's own table: <why>` (`a section's records lie outside the file`, `its ids A to B span more than an index by id may hold (16777216)`, `not enough memory to decode it`): the client's own rows stay. `db2: <entry> stopped an exception` is memory running out past those checks |
| A retail sound does not play | the `sound:` lines: `sound: SoundKit.db2 N kits ...` once the first retail id was asked for (or `no retail kits` and why), then `sound: kit N served from retail (k files)` for the first 64 kits; each table's line (`ZoneMusic: ... rows of the client's file kept, ... added`); `footsteps: ...` when a ground type's sound lies past `TerrainTypeSounds`. A file named `fdid\<number>.ogg` is one no `SoundFilePath.db2` names |
| A retail spell visual does not show | the `spell visuals:` line: how many visuals, kits, model attaches and effect names were made and what was not carried (or `no retail tables` and why); each table's line (`SpellVisual: N retail rows, M rows of the client's file replaced, K left out with them, J kept`); `spell visuals: SpellVisualsInitialize listed the model attaches of N of the M retail kits ... the tables were ready` once the client built its lists. A model path `fdid\<number>.m2` is one no `ModelFilePath.db2` names. A projectile missing: the `spell visuals: N visuals with a projectile (SpellVisualMissile); not carried: ...` line (or `no SpellVisualMissile table` and why, or `projectiles off`) |
| A retail enchantment glow does not show on a weapon | the `item visuals:` line: how many visuals and effect models were made (their `ItemVisualEffects` ids), the emitters a visual holds (median, most, the limit), what was left out (kits only, over the limit, no model that loads, model slots no name table names or whose file the archives lack); `item visuals: SpellItemEnchantment: ...` (the ids of the client's that took the retail visual, the ids added); each table's line (`ItemVisuals: N retail rows, M rows of the client's file replaced ...`). The client draws no enchantment visual on a weapon whose display has a visual of its own (`ItemDisplayInfo` column 23), on a weapon model without attachments 0..4, nor on a ranged weapon |
| An item's particles are green, or keep their model's colours | the `particle colors:` line: how many retail rows were read (their ids), how many of the client's ids took the retail row (those with other colours named), how many were added; then `ParticleColor: N retail rows, M rows of the client's file replaced ...`. No `particle colors:` line with rows: the data holds no `ParticleColor.db2`, or `RetailParticleColors` is off. Green: the display's `ParticleColorID` names an id the table lacks. The display's own colour id comes from `ItemDisplayInfo` (column 24 in the client's table) |
| A retail race's NPC has no look, or a race is missing | the `races:` line: the races added to `ChrRaces` with their displays, those past 32 added by their `PlayableRaceBit`, those never added and why; then `race classes:` for `CharBaseInfo`: the rows added by race, the classes left out because `ChrClasses` lacks them. An added race is never listed on the creation screen: wxl-db2 flags it as a race no player takes |
| A retail text stays in English | the `texts:` lines: `texts: locale frFR, from the CVar locale "frFR" (the archives' locale); GetLocale() gives ...` once, then per table `texts: DBFilesClient\<name>.db2 read in frFR`, or `in enUS (no DBFilesClient\frFR\<name>.db2)` when your data has no translated copy, or `... refused: header locale 0x1, frFR is 0x4` for a copy of the wrong language. `LocalizedTables = false` reads the plain files only |
| Lighting, model or appearance answers are empty | the `lightdb:`, `db2-modeldata:` or `appearance:` line names the table that failed |
| The game takes long to start, or stops once when a table first loads | the `time:` lines: `time: <file>: read in A ms, decoded in B ms (N rows, M bytes)` for each table the services decode; `time: WowClientDB_Common<XRec>::Load took A ms ...; B ms in the N replaced loads so far` for each client table loaded with its retail rows (the last one gives the total); a replaced load's own line ends with `read in A ms, decoded and joined in B ms`; `lightdb:`, `appearance:`, `db2-fdid:`, `db2-modeldata:` and `sound:` end with their whole time, `names: <file>: ... read in A ms, indexed in B ms`. Developer: `wxl-db2-load-times` times the same loads on the stock image with real files |

### Sounds: what a retail kit becomes

The client keeps a kit as a `VSOUNDKITDEF` (`SI2::InitSoundKitLookup`, Wow.exe `0x004CD4A0`, fills one from each
`SoundEntries` row, at most ten files). A retail kit fills it this way:

| Client field | From | Note |
|---|---|---|
| `m_id` | `SoundKit.ID` | the id as Blizzard numbers it |
| `m_files[0..9]` | `SoundKitEntry.FileDataID` of the kit's entries, by entry id | the path from the name tables (`SoundFilePath.db2`); the first ten kept |
| `m_frequencies[]` | `SoundKitEntry.Frequency` (a `u8`) | 0 made 1: a weight of 0 is never picked |
| `m_numFiles` | the entries kept | entries under a `PlayerConditionID` are left out unless all are |
| `m_volume` | `SoundKit.VolumeFloat` x the mean of the kept entries' `Volume` | the client has one volume a kit |
| `m_minDistance`, `m_distanceCutoff` | `SoundKit.MinDistance`, `DistanceCutoff` | |
| `m_flags` | `SoundKit.Flags & 0xE20` | the bits `PlaySoundKit` (`0x004C6A40`) reads: 0x20, 0x200 looping, 0x400, 0x800 |
| `m_advancedId`, `m_advanced` | 0 | `SoundKitAdvancedID` names a retail table, not the client's `SoundEntriesAdvanced` |
| `m_name` | `SoundKit <id>` | names the kit's two FMOD sound groups, as the client's rows' names do |

The client's own kits stay as `InitSoundKitLookup` built them; a retail kit goes into the same array (widened once
to the largest retail id), so the engine's shutdown and restart treat it as its own. Each footstep cache has one slot
per `TerrainTypeSounds` id: a `TerrainType` or `FootstepTerrainLookup` row whose terrain sound lies past them is left
out (the client would read or write past the cache). A pallet column narrower than 32 bits (`u8`, `u16`) is read to
its width: the 32 bits a pallet stores can carry other bits above it.

### Spell visuals: what a retail visual becomes

A visual is made from every `SpellVisual` row the data holds and what it reaches; a kit, attach or name no visual
reaches is not made. Each line of the client's `SpellVisualRec` / `SpellVisualKitRec` and the source:

| Client field | From | Note |
|---|---|---|
| `SpellVisual.m_precastKit` | the visual's `SpellVisualEvent` of `StartEvent` 1 | The moments are proven on the 9 392 visuals both clients hold: events 1 -> precast (2 631 of 2 784), 3 -> cast (4 928 of 5 171), 6 on caster or target (target type 1, 2) -> impact (8 140 of 8 466; retail plays the client's impact kit on both), 6 on type 4 -> target impact, 6 on type 3 -> instant area, 5 -> impact area, 9 -> persistent area, 7 and the visual's `StateKit` -> state (3 738 of 3 859), 8 -> state done, 11 -> channel, 4 -> missile targeting. The client has one kit a moment: the first event (by id) fills it; with `RetailSpellMoments`, the effects of the moment's other kits join it, and a visual without a channel kit gets its precast kit as one (`UpdateChannelEffects` 0x0072BC70 plays the channel kit of a spell the client channels) |
| `m_hasMissile`, `m_missileModel` | the first row (by id) of the visual's `SpellVisualMissile` set (`SpellVisualMissileSetID`): 1 and its `SpellVisualEffectNameID` (that name's row is made, the model's path from the name tables); a name of `Type` 3..7 is a weapon, -1..-5; `SpellVisualEffectNameID` 0 stays 0 (the cast's ammo) | 0 without a set. The client has one projectile a visual: the set's other rows are not carried. A name drawing neither a model nor a weapon gives no projectile (the client would draw its error cube) |
| `m_missileSound` | the missile row's `SoundEntriesID` | a `SoundKit` id, played through `GetSoundKitDef` |
| `m_missileFollowGroundHeight`, `DropSpeed`, `Approach`, `Flags` | the missile row's `FollowGroundHeight`, `FollowGroundDropSpeed`, `FollowGroundApproach`, `Flags & 0xF` | retail sets 0x200 on every row; the client reads 0x1, 0x4 and 0x8, and the rest only with 0x1 |
| `m_missileMotion` | the missile row's `SpellMissileMotionID`, when the client's `SpellMissileMotion` holds it | its script is the client's; a motion it lacks is not carried |
| `m_missileAttachment`, `m_missileDestinationAttachment` | the visual's `MissileAttachment`, `MissileDestinationAttachment` as an index of the client's table (`s_effectAttachmentIds`: 20, 34, 19, 21, 22, 17, 23, 24, 25, 15, 16, 37, 38, the ranged weapon -2, 47, 48), -1 kept | an id the table has no index for: both raw, under the visual flag 0x200 |
| `m_missileCastOffset`, `m_missileImpactOffset`, `m_animEventSoundID` | the same columns | |
| `m_missilePathType` | 0 | the client never reads it |
| `m_flags` | the visual's `Flags & 0x17D` (0x1, 0x4, 0x8, 0x10, 0x20, 0x40, 0x100), plus 0x200 for raw attachments | the bits the client reads keep their meaning. Not carried (counted): positioners, missile `AnimKitID`, `DecayTimeAfterImpact`, the effect name's `BaseMissileSpeed` (the client flies at the spell's speed), `RaidSpellVisualMissileSetID` |
| `SpellVisualKit.m_animID`, `m_startAnimID` | the kit's first `SpellVisualAnim` effect (`EffectType` 6): `LoopAnimID`, `InitialAnimID`; with `RetailSpellAnimations`, by `AnimKitID` the kit's first `AnimKitSegment.AnimID` as `m_animID` (Fireball 182402: 51 then 53, the client's own Fireball), past 505 the first retail `AnimationData.Fallback` the client has | -1 for none, past the client's `AnimationData` without a fallback, or by `AnimKitID` without `AnimKitSegment` |
| `m_soundID` | the kit's first `SoundKit` effect (`EffectType` 5), by effect id | played through the client's `SoundEntries` or the retail kit (`wxl.sound`) |
| effect slots, `m_worldEffect`, `m_shakeID`, `m_charProc` | 0, 0 (a persistent area kit with `RetailSpellMoments`: its first model attach's name, the model its dynamic object draws: `CGDynamicObject_C::GetVisualEffectNameRec` 0x00704B30 reads +0x38 then +0x14, `ObjectVisKitProc` 0x00704F60 plays only the Blizzard procedure and the sound), 0, -1 | a retail kit carries its models as model attaches; procedures, camera effects and effect types 4, 7..20 are not carried |
| `SpellVisualKitModelAttach` | the kit's `EffectType` 2 effects: the `SpellVisualKitModelAttach` row of that id, its parent the kit | `SpellVisualEffectNameID`, `AttachmentID`, `Offset`, `Yaw`, `Pitch`, `Roll`; not carried: `Scale` (a name only lone kits' attaches name takes theirs, `RetailLoneKits`), `PositionerID`, `StartDelay`, animations, variations. With `RetailSpellAttachments`, an origin attach a positioner places on an attachment of the unit takes that attachment (Blizzard's cast hands: positioners 23 and 24 start on 21 and 22; Shadow Bolt's cast: 251 on 38), and the virtual attachment 56 becomes 38: an attachment the model lacks puts the effect on the unit's origin (`CM2Model::AttachToParent` 0x00831630 keeps index 0xFFFF, `AnimateAttachmentsMT` 0x0082E550 then takes the parent's base matrix), and none of the 24 player skeletons holds 23..25 or 56. Retail `AttachmentID` -1 is the model's origin, following the unit; the client's -1 is a place in the world (`PlaySpellVisualKit` makes a world effect at the unit's position, which stays there): on a state or channel kit, retail -1 becomes Base (19), attached; a one-shot or place kit keeps -1 |
| `SpellVisualEffectName.m_fileName` | `ModelFileDataID`'s path (the name tables) | |
| `m_name` | the client's own name for an id it holds, else the model's file name | |
| `m_areaEffectSize`, `m_scale`, `m_minAllowedScale`, `m_maxAllowedScale` | `EffectRadius`, `Scale`, `MinAllowedScale`, `MaxAllowedScale` | |

The four tables load in `StaticDBLoadAll` (`ClientDBInitialize`), before `SpellVisualsInitialize` builds the model
attach list of each kit (`WowClientInit` 0x004042A7): the line after it says how many retail kits it listed.

The projectile's columns are proven on the 1 800 visuals both clients hold with a projectile (12.1.7 tables against
the client's `SpellVisual.dbc`, test `wxl-db2-spell-missile-retail`): 1 797 get one; the model id is the client's on
1 748 (72 of them weapons), retail's own on 49; the sound on 1 735, the attachment on 1 788, the destination on 1 796,
the follow-ground the client reads on 1 792, the motion on 1 777 of 1 796, the offsets on 1 796 of 1 797. The visual
flags the client reads are the same on 9 365 of the 9 392 visuals both hold. `SpellVisualMissile` is optional: an
export without it gives the visuals without projectiles, as before.

### Weapon enchantment visuals: what a retail visual becomes

The client 3.3.5 draws a weapon's enchantment as `SpellItemEnchantment.m_itemVisual` -> `ItemVisuals.m_slot[0..4]` ->
`ItemVisualEffects.m_model`, a model path attached to the weapon's attachment 0..4
(`CCharacterComponent::ComponentUtilAddItemVisual` 0x004EA8F0; the visual is the first non-zero of the slot's two
enchantments, `VisibleItem_C::GetItemEnchantmentVisualID` 0x00759050). Retail names the models directly:

| Client field | From | Note |
|---|---|---|
| `ItemVisuals.m_slot[i]` | `ItemVisuals.ModelFileID[i]` (12.1.7 layout 4D7EF22C) | the `ItemVisualEffects` row made for that model; 0 for none, for a model no name table names or whose file the archives lack |
| `ItemVisualEffects.m_model` | the model's path (the name tables) | one row per model, ids after the client's own (its file's largest id + 1), in FileDataID order |
| `SpellItemEnchantment.m_itemVisual` | `ItemVisual` (layout 952B72B2) | for an id the client holds, only this field changes |
| `SpellItemEnchantment.m_name` | `Name_lang` | an id only retail holds; its other fields are 0 (effects, charges, condition, skill, level: retail values mean other things) |
| not carried | `ItemVisualsXEffect`, `SpellVisualKitId1/2` | per-subclass rows, kits and scales the client has no field for; a visual made of kits only draws nothing and is left out |

The three tables load in `StaticDBLoadAll` (`ClientDBInitialize`): `ItemVisualEffects`, then `ItemVisuals`, then
`SpellItemEnchantment`. The models are read once, at that load, for their emitter count (M2 header, version 264 and
later: ribbon emitters at 0x120, particle emitters at 0x128).

### Particle colours

The client 3.3.5 recolours a model from its display's `ParticleColorID` (`ReplaceParticleColor` 0x004EA9E0:
`CM2Model::ReplaceParticleColor` of colour indices 11, 12 and 13 with `m_start[i]`, `m_mid[i]`, `m_end[i]`), and
paints the three green (`0xFF00FF00`) when the id is not 0 and the table has no row for it. It does so for an item
attached to a character (`CCharacterComponent::AddLink` 0x004EAA70, `ItemDisplayInfo.ParticleColorID`) and for a
creature's skin (`CCharacterComponent::ReplaceMonsterSkin` 0x004F20C0, `CreatureDisplayInfo.ParticleColorID`; the
creature displays wxl-db2 adds keep that column at 0). Retail 12.1.7 keeps the same record: three arrays of three colours, `Start`, `Mid`, `End` (layout
D58506F1), read value for value (103 of the client's 106 rows are the same ten values; 292, 309 and 585 differ). The
table loads in `StaticDBLoadAll` (`WowClientDB_Common<ParticleColorRec>::Load` 0x0064A0E0, 10 columns, rows of 0x28
bytes). The retail file's sections under an encryption key hold rows of id 0 (6 in 12.1.7): they are left out.

## ðŸ“„ License

Released under the **GNU General Public License v3.0 or later** - see [LICENSE](LICENSE).
