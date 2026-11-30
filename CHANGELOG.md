# Changelog

## v5.0.0

Changes since v4.6.1.

### Upgrading

- nampower.dll now contains the NampowerSettings addon. Delete any `Interface/AddOns/NampowerSettings` folder; the client ignores it. You can still disable the addon in the AddOns list.
- The `loader.exe` launcher is removed. Load the DLL with [VanillaFixes](https://github.com/hannesmann/vanillafixes) or [UnitXP_SP3](https://github.com/brues-code/UnitXP_SP3).
- NampowerSettings saves its settings in a simpler format. On the first load it reads each character's settings from the old Ace version, including per-character settings and the queued spell icon, and saves them in the new format.
- `GetNampowerVersion()` now returns the version of the release tag. A build that is not from a release tag returns `9999.99.99`.

### Breaking changes for addons

**Truth values are `1` or `nil`.** Functions that returned `1`/`0` (or `true`/`false`) now return `1` for true and `nil` for false, as the client's own functions do. Write `if IsSpellUsable(spell) then`, not `if IsSpellUsable(spell) == 1 then`. This applies to:

- `IsSpellUsable` (both returns), `GetCurrentCastingInfo` (returns 4 to 7), `GetSpellModifiers` (3rd return)
- `CancelPlayerAuraSpellId`, `CancelPlayerAuraSlot`, `SetLocalRaidTargetIndex`, `UseItemIdOrName`, `UseTrinket`, `DisenchantAll`, `CustomFileExists`
- The `is*` fields of the cooldown tables (`isOnCooldown`, `isOnIndividualCooldown`, `isOnCategoryCooldown`, `isOnGcdCategoryCooldown`, `itemHasActiveSpell`)

**Sentinel values are now `nil`:**

- `IsSpellInRange` returns `nil` (was `-1`) for a spell it cannot check. It returns `0` when the target unit does not exist.
- `GetTrinketCooldown` returns `nil` (was `-1`) when no matching trinket is equipped.
- `UseTrinket` returns `nil` (was `-1` or `0`) when it finds no trinket or the use fails.
- `GetItemLevel` returns `nil` for an item the client has not cached, and no longer raises an error. The client asks the server for the item, so a later call can return the level.

**Arguments:**

- Unit arguments must be strings: a unit token or a GUID string. Numbers are no longer accepted as GUIDs, because a Lua number cannot hold a 64-bit GUID exactly.
- Flag arguments (`copy`, `ignoreMissing`, `includeSoulbound`, `ignoreModifiers`) are true for any value except `nil`, `false` and `0`. `true` now works.
- `CastSpellByName`, `CastSpellByNameNoQueue` and `CastSpellNoQueue` cast nothing when a unit token names no unit.
- `UseItemIdOrName` and `UseTrinket` without a target use the current target, else the player.
- `CancelPlayerAuraSpellId` takes `ignoreMissing` as a flag, so `0` no longer sets it.
- `SetLocalRaidTargetIndex` takes `1..8` to set a mark and `0` to clear the unit's mark. It accepts only units, and it fires `RAID_TARGET_UPDATE`.
- `QueueScript` raises a Lua error for a priority other than 1, 2 or 3.
- `WriteCustomFile` no longer has the `"b"` mode; it raises an error. Every write is byte for byte now: `"w"` and `"a"` no longer change LF to CRLF. `ReadCustomFile` also returns the bytes unchanged.

**Items and inventory:**

- `FindPlayerItemSlot` and `UseItemIdOrName` search the carried items in the client's own order: equipped slots, equipped bags and their contents, the backpack, then the keyring. They never search the bank, and they skip broken items.
- `FindPlayerItemSlot` returns `20-23` for a matching equipped bag.
- The keyring has 32 slots (inventory slots 81-112) in `GetBagItems`, `GetBagItem` and `FindPlayerItemSlot`.
- `GetEquippedItems` returns `nil` for a unit the client cannot inspect: only the player and friendly players within 10 yards can be read.
- `GetBagItem` returns `nil` for a bank slot while the bank is closed. Bag `-1` slots 31-42 are the buyback slots, which can be read at any time.
- `GetItemIdCooldown` returns the cooldown of the item's first on-use spell, as the client does. Before, it returned the longest cooldown of all the item's spells.
- `GetAmmo` returns the count the ammo slot shows.

**DBC fields:**

- `spellFamilyFlags` is replaced by `spellFamilyFlagsLow` (bits 0-31) and `spellFamilyFlagsHigh` (bits 32-63). The old field could not hold the 64-bit mask exactly.
- The item `duration` field is removed.

**Events:**

- `SPELL_CHANNEL_START` reports the player's current target. `SPELL_CHANNEL_UPDATE` reports the player's channel object.
- `AUTO_ATTACK_*` report the swing as the client reads it. A block that leaves no damage is `VICTIMSTATE_BLOCKS` (5).
- Unsigned event arguments are no longer sent as negative numbers.

**Removed:**

- The CVars `NP_EnableAuraCastEvents`, `NP_EnableAutoAttackEvents`, `NP_EnableSpellStartEvents`, `NP_EnableSpellGoEvents`, `NP_EnableSpellHealEvents` and `NP_EnableSpellEnergizeEvents`. Every event fires when a frame registers for it, including `KEY_DOWN` and `KEY_UP`.
- `StartItemExport`, which did nothing.
- The global debug helpers that NampowerSettings defined (`PrintTable`, `PrintBuffs`, `PrintSpellData`, `GetHitType`, `GetPowerTypeName` and the others in its `helper.lua`). They are now in the separate `dev/NampowerDebug` addon in this repository, which is not part of the release.
- The NampowerSettings fallback for SuperWoW.

### Fixes

**Crashes:**

- A queued cast no longer crashes the client when the caster or the item is unloaded before the cast runs, for example during a loading screen.
- `SetLocalRaidTargetIndex(unit, 0)` no longer writes outside the raid mark table.
- `GetSpellTexture(nil)` and the other spellbook functions no longer crash on a value that is not a string.
- `QueueScript` keeps its own copy of the script.
- A spell go with more than 100 targets no longer overflows its buffer.
- `GetCurrentCastingInfo`, `GetBagItem` and `GetBagItems` no longer crash before the player object exists.

**Spell queue and casting:**

- The cast animation plays when you chain the same spell before the server confirms the previous cast. Before, it was skipped, mostly with high latency.
- `IsSpellInRange` checks on-next-swing spells (Heroic Strike, Raptor Strike, Maul, Cleave) against melee range. Before, they were in range anywhere within 100 yards.
- A Lua error in a `CastSpellByNameNoQueue` or queued cast no longer leaves the queue flags set.
- The non-GCD cooldown retry joins the non-GCD queue when its cooldown ends. A cast cancels only the retry of its own kind.
- A queued non-GCD spell replaces a queued non-GCD spell that has the same cooldown category.
- Cancelling an on-next-swing spell clears its pending flag.
- Spells stay queued after a long channel.
- The GCD is kept when a cast is cancelled.
- Spam protection matches a cast against the target recorded in the cast history.
- Channel durations, cast times and latency come from the client.
- All timestamps use one clock, and time comparisons are safe when the clock wraps.

**Events:**

- `SPELL_CAST_EVENT` no longer also fires for `FOREIGN_TELL` chat messages. Custom events now take free event slots when the client loads its event table, so they do not collide with the client's events, SuperWoW or ClassicAPI.
- Unit events and `UNIT_COMBAT` filter pets correctly. Unit tokens are sent in the client's order.
- `CAST_RESULT` reads the failure reason only when the cast failed, and treats only status 2 as a failure.
- Periodic and miss logs report every entry.

**Lua functions:**

- `GetUnitGUID("player")` works as soon as addons load, before the player object exists on the first login.
- `GetSpellModifiers` returns negative percent modifiers correctly.
- Spell rank lookups no longer return stale results.
- The cooldown functions read the client's cooldown data as the client does.
- `GetEquippedItems` returns an item again after you re-equip it in the same slot.
- `IsAuraHidden` uses the client's own aura display test, which includes aura vision.
- `GetPlayerAuraDuration` returns the client's own expiration time for the slot, the value `GetPlayerBuffTimeLeft` reads.
- `frame:GetName(1)` returns `nil` for a frame that is not a nameplate.
- `GetQuestDialogQuestId` returns `nil` after the quest panel closes or while the quest giver shows a greeting.
- `GetQuestLogQuestIds` follows the 40 rows of the quest log window.
- `DisenchantAll` protects equipped, bank and keyring items and searches bags 0-4 only. Its chat messages link the correct item.
- Party positions are read as signed values.

**Settings and other:**

- A change to an `NP_` CVar from the console now applies at once. Before, only `SetCVar` from Lua applied.
- `NP_EnableLocalSetRaidTarget` is now read at startup. Before, a misspelled name stopped it from loading.
- `NP_PreserveGreaterDemonAutocast` remembers each pet bar slot's autocast and the pet's reaction, and restores them as the autocast toggle does. Infernals are included (`NP_InfernalAutocastData`).
- Stock chat bubbles (say, yell, party) are left to the client. The custom whisper, raid and battleground bubbles use the client's nameplate and text checks.
- Nampower's tooltip text no longer appears in craft and trainer descriptions.
- The mount block for a full buff bar shows the client's own error message.
- The client closes at once. Before, removing the hooks held the exit for about 10 seconds.

### NampowerSettings

- The menu opens from a minimap button and uses the client's dropdown, with sliders for ranges.
- The Ace, FuBar, Dewdrop and Tablet libraries are removed.
- Untranslated text falls back to English.
- The unit event filters are account wide.

### Performance

- Events with no registered frame do no work. This includes unit events, `_GUID` unit events, `UNIT_COMBAT`, aura events, spell start, spell go and spell damage.
- The spell queue and the debug log run once per frame from the UI render, which also works with the OpenGL renderer.
- The cast history and the non-GCD queue have a fixed size.

### Build

- Hooks use [MinHook](https://github.com/TsudaKageyu/minhook) in place of hadesmem. Boost is no longer needed.
- CMake presets: `release` (static C runtime, used by CI) and `dev` (DLL C runtime, for local builds).
- The version comes from the `vX.Y.Z` release tag.
