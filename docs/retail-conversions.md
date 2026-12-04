# What a retail table becomes in the client

How wxl-db2 turns retail rows into the 3.3.5 client's records, table by table: the client functions and record
layouts involved, what is carried and what is left out. The log lines to read are in the README's Troubleshooting
table.

## Sounds: what a retail kit becomes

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

## Spell visuals: what a retail visual becomes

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

## Weapon enchantment visuals: what a retail visual becomes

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

## Particle colours

The client 3.3.5 recolours a model from its display's `ParticleColorID` (`ReplaceParticleColor` 0x004EA9E0:
`CM2Model::ReplaceParticleColor` of colour indices 11, 12 and 13 with `m_start[i]`, `m_mid[i]`, `m_end[i]`), and
paints the three green (`0xFF00FF00`) when the id is not 0 and the table has no row for it. It does so for an item
attached to a character (`CCharacterComponent::AddLink` 0x004EAA70, `ItemDisplayInfo.ParticleColorID`) and for a
creature's skin (`CCharacterComponent::ReplaceMonsterSkin` 0x004F20C0, `CreatureDisplayInfo.ParticleColorID`; the
creature displays wxl-db2 adds keep that column at 0). Retail 12.1.7 keeps the same record: three arrays of three colours, `Start`, `MID`, `End` (layout
D58506F1), read value for value (103 of the client's 106 rows are the same ten values; 292, 309 and 585 differ). The
table loads in `StaticDBLoadAll` (`WowClientDB_Common<ParticleColorRec>::Load` 0x0064A0E0, 10 columns, rows of 0x28
bytes). The retail file's sections under an encryption key hold rows of id 0 (6 in 12.1.7): they are left out.

## Lights

The client 3.3.5 lights a map from three tables it loads in `StaticDBLoadAll`: `Light` (`LightRec`, 0x3C bytes: the map,
a position, two falloffs in yards, eight `LightParams` ids), `LightParams` (`LightParamsRec`, 0x24 bytes: the highlight,
a skybox, a cloud type, the glow, four water alphas; the colours and fog come from `LightIntBand` and `LightFloatBand`)
and `LightSkybox` (`LightSkyboxRec`, 0x0C bytes: the model's path, flags). `InitLights` (the end of `ClientDBInitialize`
0x00634E00) calls `TransformLights` (0x007EB010), which rewrites every `Light` record's position and falloffs in place,
from the coordinates of `Light.dbc` to game coordinates (`TransformMapCoord` 0x007EAF60). Retail 12.1.7's `Light` holds
game coordinates and yards already (Light 2 is the client's row 2 transformed), so its rows join after the transform:
before it they would be transformed twice.

- **Light.** A retail row joins when the client's table lights none of its map (the client's own lights stay the
  lights of its maps) and holds no row of its id; the position, the falloffs and the eight sets are written as they
  are, under retail's ids. A row a retail zone light names (with a polygon of three points or more) is lit by that
  polygon, not by a sphere: its falloffs are 0, under the 3 yards below which `DoAreaLights` (0x007F1360) skips a
  sphere while zone lights are on (`wxl.light`'s evaluation leaves such a sphere out the same way).
- **LightParams.** Every retail row of an id the client lacks, the highlight, the skybox id, the glow and the four
  alphas as retail's; the cloud type 0 (retail's cloud types are not the client's). The client's own rows of ids
  it holds (the death and underwater sets, 3 and 9) stay. The colour and fog bands are not rows of this table: they
  come from `LightData`, which `wxl.light` evaluates (`EvaluateParams`).
- **LightSkybox.** Every retail row of an id the client lacks whose model has a path: the one its
  `SkyboxFileDataID` names (the name tables), else its own name when that ends in `.m2`, `.mdx` or `.mdl`; a row
  with none is left out (the sets naming it draw no skybox). The flags as retail's.

The rows of id 0 of a retail file's sections under an encryption key are left out. The three tables are decoded, read and
let go at that point (the lighting store of `wxl.light` decodes them again on its first use).
