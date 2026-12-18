# Changelog

## Unreleased

Changes since v5.0.0.

### Fixes

- The CVars `NP_EnableAuraCastEvents`, `NP_EnableAutoAttackEvents`, `NP_EnableSpellStartEvents`, `NP_EnableSpellGoEvents`, `NP_EnableSpellHealEvents` and `NP_EnableSpellEnergizeEvents` are registered again, so `GetCVar` and `SetCVar` on them no longer raise an error. They have no effect: each event fires while a frame is registered for it.
- The client no longer crashes (error 132) when an addon reads a unit during `PLAYER_LOGOUT`. The client frees its objects before it fires `PLAYER_LOGOUT`, and its object lookup crashes on any GUID then. Without the object manager, a GUID string or mark token now names no unit, in stock functions such as `UnitExists` as well, and Nampower's own functions find no object, also for `"player"`.

### Spell queue

- While a queued terrain-targeting spell shows its targeting circle, the client's pending cast holds that spell with the player as its caster, as it does for a spell the client targets itself. The client measures the circle's range and radius from the pending cast, so Nampower no longer swaps the pending spell in and out around the client's terrain tracking every frame. Other DLLs that read the pending cast see the spell the circle belongs to, and a circle left up after the queue was cleared casts that spell rather than the previous one.
- When a queued targeting spell is cast, Nampower takes its circle down first, so the client's cast attempt no longer cancels it as a pending targeting spell.
- When Nampower lets a cast follow one the server has not answered yet, it clears the client's in-flight spell through the client's own function instead of writing over it. `ACTIONBAR_UPDATE_STATE` and `CURRENT_SPELL_CAST_CHANGED` fire as they do when a cast result arrives, and a next-swing spell the client had saved behind the cast becomes the in-flight spell again.

### Unit events

- The client's own unit events (`UNIT_HEALTH`, `UNIT_MANA`, `UNIT_AURA`, `UNIT_COMBAT` and the rest) are fired by the client's functions again, for every unit token in the client's order. Nampower adds the GUID token and the `UNIT_*_GUID` events on top instead of replacing those functions, so another DLL that hooks the same functions runs too.
- The CVars `NP_EnableUnitEventsPet`, `NP_EnableUnitEventsParty`, `NP_EnableUnitEventsRaid` and `NP_EnableUnitEventsMouseover` have no effect: the client's unit events fire for every unit token, as they do without Nampower. They stay registered so that `GetCVar` and `SetCVar` on them do not raise an error, and the settings menu no longer shows them.

### NampowerSettings

- The settings menu and the addon's entry in the AddOns list are in Russian on a ruRU client.

## v5.0.0

Changes since v4.6.1.

### Upgrading

- nampower.dll now contains the NampowerSettings addon. Delete any `Interface/AddOns/NampowerSettings` folder: the client loads the DLL's copy instead, unless the folder holds a `.nampower-dev` file (for addon development). You can still disable the addon in the AddOns list.
- The `loader.exe` launcher is removed. Load the DLL with [VanillaFixes](https://github.com/hannesmann/vanillafixes) or [UnitXP_SP3](https://github.com/brues-code/UnitXP_SP3).
- NampowerSettings saves its settings in a simpler format. On each character's first load, it reads the settings the Ace version saved, including per-character settings and the queued spell icon, and saves them in the new format.
- The greater demon autocast data that 4.x saved (`NP_FelguardAutocastData`, `NP_DoomguardAutocastData`, `NP_InfernalAutocastData`) is still read. It is saved in the new format the next time it changes.
- `GetNampowerVersion()` now returns the version of the release tag as three numbers. A build that is not from a release tag returns `9999, 99, 99`.

### Breaking changes for addons

**Truth values are `1` or `nil`.** Functions that returned `1`/`0` (or `true`/`false`) now return `1` for true and `nil` for false, as the client's own functions do. Write `if IsSpellUsable(spell) then`, not `if IsSpellUsable(spell) == 1 then`. This applies to:

- `IsSpellUsable` (both returns), `GetCurrentCastingInfo` (returns 4 to 7), `GetSpellModifiers` (3rd return)
- `CancelPlayerAuraSpellId`, `CancelPlayerAuraSlot`, `UseItemIdOrName`, `UseTrinket`, `DisenchantAll`, `CustomFileExists`
- `SetLocalRaidTargetIndex`, which returned its index argument
- The true/false fields of the cooldown tables (`isOnCooldown`, `isOnIndividualCooldown`, `isOnCategoryCooldown`, `isOnGcdCategoryCooldown`, `itemHasActiveSpell`). A false field is absent from the table.

**Sentinel values are now `nil`:**

- `IsSpellInRange` returns `nil` (was `-1`) for a spell it cannot check. Spells aimed at the caster, the pet or a location are now among them; before, they returned `1` or `0`. It returns `0` when the target unit does not exist; before, it measured the current target.
- `GetTrinketCooldown` returns `nil` (was `-1`) when no matching trinket is equipped. A trinket named but only in the bags no longer counts; before, it returned that item's cooldown.
- `UseTrinket` returns `nil` (was `-1` or `0`) when it finds no trinket or the use fails.
- `GetItemLevel` returns `nil` for an item the client has not cached, and no longer raises an error. The client asks the server for the item, so a later call can return the level.

**Arguments:**

- Unit arguments must be strings: a unit token or a GUID string. Numbers are no longer accepted as GUIDs, because a Lua number cannot hold a 64-bit GUID exactly.
- Flag arguments (`copy`, `useCopy`, `ignoreMissing`, `includeSoulbound`, `ignoreModifiers`) are true for any value except `nil`, `false` and `0`. `true` now works, and `ignoreMissing` takes any nonzero number; before, only `1` set it.
- `CastSpellByName`, `CastSpellByNameNoQueue`, `CastSpellNoQueue` and `QueueSpellByName` cast nothing when a unit token names no unit.
- `CastSpellNoQueue` reads a number as its third argument as the stock on-self flag, not as a unit.
- `UseItemIdOrName` and `UseTrinket` take `nil` as the target, which uses the current target, else the player, as leaving the target out does. Before, `nil` raised a usage error.
- `SetLocalRaidTargetIndex` takes `1..8` to set a mark and `0` to clear the unit's mark; other values raise an error. It accepts only units, and it fires `RAID_TARGET_UPDATE` when the mark changes.
- With `NP_EnableLocalSetRaidTarget`, `SetRaidTarget` outside a group takes the stock arguments: an index outside 1-8 clears the mark. It returns nothing and fires `RAID_TARGET_UPDATE`, as the stock function does.
- `QueueScript` raises a Lua error for a priority other than 1, 2 or 3.
- `WriteCustomFile` no longer has the `"b"` mode; it raises an error. Every `WriteCustomFile` write is byte for byte now: `"w"` and `"a"` no longer change LF to CRLF. `ReadCustomFile` also returns the bytes unchanged. `WriteCustomFile`, `ReadCustomFile` and `ImportFile` keep NUL bytes.

**Items and inventory:**

- `FindPlayerItemSlot` and `UseItemIdOrName` search the carried items in the client's own order: equipped slots, equipped bags and their contents, the backpack, then the keyring. They never search the bank, and they skip broken items.
- `FindPlayerItemSlot` returns `nil, 20-23` for a matching equipped bag.
- The keyring (bag `-2`) has 32 slots in `GetBagItem` and `FindPlayerItemSlot` (was 16): the client's keyring slots, inventory IDs 82-113 in Lua.
- `GetBagItems(-2)` and `GetBagItems()` return the keyring. Before, `GetBagItems(-2)` raised an error and `GetBagItems()` left the keyring out.
- `GetEquippedItems` and `GetEquippedItem` return `nil` instead of raising an error for a unit the client cannot inspect. Only the player, and players of your faction within 10 yards, can be read.
- `GetBagItem` returns `nil` instead of raising an error for a bank slot while the bank is closed, and for a slot outside the bag.
- `GetItemIdCooldown` returns the cooldown of the item's first on-use spell, as the client does. Before, it returned the item spell, of any trigger, with the most cooldown remaining.
- `GetAmmo` returns the count the ammo slot shows.
- `GetItemIconTexture` and the `texture` field of `GetTrinkets` return the full icon path (`Interface\Icons\INV_Sword_04`). Before, they returned only the icon name.

**DBC fields:**

- `spellFamilyFlags` is replaced by `spellFamilyFlagsLow` (bits 0-31) and `spellFamilyFlagsHigh` (bits 32-63). The old field could not hold the 64-bit mask exactly.
- The item `duration` field is removed. The client's item record has no duration: the field held the bag family. `bagFamily` now returns the bag family; before, it read past the record.
- The item `rangedModRange` field is a number with a fraction. Before, it returned the float's raw bits as an integer.

**Events:**

- `SPELL_CHANNEL_UPDATE` reports the player's channel object. Before, it read the client's auto-move target.
- `AUTO_ATTACK_*` report the swing as the client reads it. A block that leaves no damage is `VICTIMSTATE_BLOCKS` (5).
- Unsigned event arguments are no longer sent as negative numbers.

**Removed:**

- The deprecated CVars `NP_EnableAuraCastEvents`, `NP_EnableAutoAttackEvents`, `NP_EnableSpellStartEvents`, `NP_EnableSpellGoEvents`, `NP_EnableSpellHealEvents` and `NP_EnableSpellEnergizeEvents`. Registering an event has turned it on since 4.5.0. `GetCVar` and `SetCVar` on these names now raise an error.
- `StartItemExport`, which did nothing.
- The Ace globals of NampowerSettings: `Nampower` is a plain table, so `Nampower.db.profile`, `Nampower.queued_spell` and the Ace methods are gone, and so are the frames named `Nampower` and `Queued Spell`.
- The Ace2, FuBar, Dewdrop and Tablet libraries that NampowerSettings loaded, with the `/reload`, `/rl`, `/reloadui`, `/print` and `/ace2` slash commands they registered. Another Ace2 addon still provides them.
- The global debug helpers that NampowerSettings defined (`PrintTable`, `PrintBuffs`, `PrintSpellData`, `GetHitType`, `GetPowerTypeName` and the others in its `helper.lua`). They are now in the separate `dev/NampowerDebug` addon in this repository, which is not part of the release.

### Fixes

**Crashes and memory:**

- A queued cast no longer crashes the client when the caster or the item is unloaded before the cast runs, for example during a loading screen.
- `SetLocalRaidTargetIndex(unit, 0)`, and `SetRaidTarget(unit, 0)` handled locally, no longer write outside the raid mark table.
- `GetSpellTexture`, `GetSpellName`, `GetSpellCooldown`, `GetSpellAutocast`, `ToggleSpellAutocast`, `PickupSpell`, `CastSpell`, `IsCurrentCast` and `IsSpellPassive` no longer crash when the first argument is not a number or a string, for example `nil`.
- `QueueScript` keeps its own copy of the script.
- A spell go with more than 100 hit targets no longer reads past the end of its target array, and the rest of the packet is read from the right place.
- `GetCurrentCastingInfo`, `GetBagItem` and `GetBagItems` no longer crash before the player object exists.
- `GetCastInfo` no longer leaks memory on each call.

**Spell queue and casting:**

- The cast animation plays when you chain the same spell before the server confirms the previous cast. Before, only queued GCD spells were repaired, and not reliably; other casts lost the animation, mostly with high latency.
- `IsSpellInRange` checks on-next-swing spells (Heroic Strike, Raptor Strike, Maul, Cleave) against melee range. Before, they were in range anywhere within 100 yards.
- A Lua error inside `CastSpellByNameNoQueue`, `CastSpellNoQueue` or `QueueSpellByName` no longer leaves later casts unqueued or force-queued.
- The non-GCD cooldown retry joins the non-GCD queue when its cooldown ends. A cast cancels only the retry of its own kind.
- Stopping melee, or a failure of the spell, clears an on-next-swing spell's pending flag.
- Spells stay queued after a long channel.
- The GCD is kept when a cast is cancelled.
- Spam protection matches a cast against the target recorded in the cast history.
- Channel durations include the player's duration modifiers, in place of an Arcane Missiles special case. A cast's time is read when the cast is sent. Latency is the client's own average, without extra smoothing.
- All timestamps use one clock, and time comparisons are safe when the clock wraps.
- The cast history treats only `SMSG_CAST_RESULT` status 2 as a failure, as the client does.
- With `NP_QuickcastOnDoubleCast`, pressing a different spell while a ground-target circle is up during a cast is no longer swallowed.
- The spell queue and `QueueScript` work with the OpenGL renderer. Before, they ran from Direct3D's end of scene and never ran under OpenGL.

**Events:**

- `SPELL_CAST_EVENT` no longer also fires for `FOREIGN_TELL` chat messages. Custom events take free event slots at the first event registration after the in-game event table loads, so they do not collide with the client's events, SuperWoW or ClassicAPI.
- `UNIT_COMBAT` filters pet tokens as the other unit events do. Unit tokens are sent in the client's order.
- Periodic and miss logs report every entry.

**Lua functions:**

- `"player"` resolves as soon as addons load, before the player object exists on the first login, for example in `GetUnitGUID("player")`.
- `GetSpellModifiers` returns the percent modifier as a change from 0 (for example `-20` or `10`). Before, a percent modifier without a flat one came back as the client's raw value (`80`, `110`).
- A spell name without a rank finds a newly learned higher rank. Before, it kept the old rank until the pet changed.
- `GetSpellIdCooldown`, `GetItemIdCooldown` and `GetTrinketCooldown` count the cooldowns the client counts: categories that every spell shares, the global cooldown of category 0, and the item's category override. Attack and trade skill spells have no cooldown.
- `GetEquippedItems` returns an item again after you re-equip it in the same slot.
- `IsAuraHidden` uses the client's own aura display test, which includes aura vision. A spell with no DBC row counts as hidden.
- `GetPlayerAuraDuration` returns the client's own expiration time for the slot, the value `GetPlayerBuffTimeLeft` reads.
- `frame:GetName(1)` returns `nil` for a frame that is not a nameplate.
- `GetQuestDialogQuestId` returns `nil` after the quest panel closes. Before, it kept returning the last quest.
- `DisenchantAll` with an item ID or name searches only the backpack and bags 1-4, and skips quest items and, unless `includeSoulbound` is set, soulbound items, as the quality mode does. Before, it could pick an equipped, banked or keyring copy. Its chat messages are system messages that link the correct item.
- `GetBagItems()` has no bank entries while the bank is closed, and a bag replaced by a smaller one no longer keeps the items past its end.
- `GetSpellSlotTypeIdForName` returns the spell ID for the first spellbook slot. Before, it returned 0.
- Unit tokens made of a raid mark and a suffix, such as `mark1target`, resolve. Before, they raised a Lua error.
- A `pet` suffix (`mark1pet`, `0x…pet`) names the charmed unit first, then the summon, as the client's `pet` does.
- Party positions are read as signed values.

**Settings and other:**

- A change to an `NP_` CVar from the console now applies at once. Before, only `SetCVar` from Lua applied.
- `NP_PreserveGreaterDemonAutocast` remembers a pet bar slot's autocast when you turn it off as well as on, for all 10 slots, and restores it as the autocast toggle does.
- Stock chat bubbles (say, yell, party) are left to the client. The custom whisper, raid and battleground bubbles use the client's nameplate and text checks.
- Nampower's tooltip text no longer appears in craft and trainer descriptions.
- The client closes at once. Before, removing the hooks held the exit for about 10 seconds.

### NampowerSettings

- The menu uses the client's own dropdown and opens with a left click on the minimap button (was a right click). Ranges use a slider with a number box. The FuBar panel entry is gone.
- The Ace, FuBar, Dewdrop and Tablet libraries are removed.
- The SuperWoW fallback, which nampower 4.6.1 and later never used, is removed.

### Performance

- Events with no registered frame do no work. This includes unit events, `_GUID` unit events, `UNIT_COMBAT`, aura events, spell start, spell go and spell damage.
- The spell queue and the debug log run once per frame from the UI render. The debug log is written once per frame instead of after every line.

### Build

- Hooks use [MinHook](https://github.com/TsudaKageyu/minhook) in place of hadesmem. Boost is no longer needed.
- CMake presets: `release` (static C runtime, used by CI) and `dev` (DLL C runtime, for local builds).
- The version comes from the `vX.Y.Z` release tag.
