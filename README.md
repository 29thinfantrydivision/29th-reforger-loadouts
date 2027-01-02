# 29th Infantry Division — Loadouts

Kit system for the 29th ID's Arma Reforger server. Players pick a kit, then weapons,
ammunition, attachments and clothing from an in-game menu; the mod strips whatever they are
wearing and re-dresses them from config. Kits are authored as **config compositions**, not
character prefabs — nothing here requires opening a body prefab to change what a rifleman
carries.

- **Addon GUID:** `6A8369196925F3C7` · **ID:** `29th_Loadouts` (`addon.gproj`)
- **Test GUID:** `6AF8EEB4C0C84C23` · **ID:** `29th_Loadouts_Test` (`test.gproj`)
- **Kit menu keybind:** `F4` · **Apply kit:** `Space` (both rebindable, category *Kits - 29th ID*;
  rebinds are backed up to `$profile:RK29_Keybinds.json` and restored if a session without the
  mod wipes them from the engine's input settings)
- **Factions:** US, USSR, UK (British Forces), FIA, IRR (Irregular — the faction itself lives in
  29th Game Master), USAF, AFRF and ION (RHS's modern US and Russian factions and its private
  military company, keys `RHS_USAF`, `RHS_AFRF` and `RHS_ION`, defined by RHS; RHS leaves ION
  unplayable until a Game Master enables it) · **Kits:** 12 each, Parade included; IRR has 9 (no Leadership,
  Crewman or Pilot)
- **Default kit** for a player who has not picked one: *Parade*, on every side (`m_sDefaultRole`
  in the roster)

## Dependencies

| GUID | Addon |
| --- | --- |
| `69F907274A84A2ED` | 29th Arsenal |
| `69B4ED19D84A9D12` | 29th Game Master |
| `5AE50EC5B8D6F4AE` | British Forces |
| `66D6340C1D565C98` | Chungus Core |
| `62A711001B8FDEEA` | Chungus Rifles |
| `595F2BF2F44836FB` | RHS: Status Quo |
| `58D0FB3206B6F859` | Arma Reforger (base data) |

These seven are what `test.gproj` declares, in its order. `addon.gproj` declares the same list with
the Prod GUIDs of the two 29th mods, `6A875A0E64257F9E` and `6A6B456E670ACD2B`; `GUIDs.txt` has both
columns.

RHS is a hard dependency on both sides: the catalogs name RHS weapons, optics, vests, night vision
and the M40A5 magazines by GUID. British Forces is one because the British body prefab
(`29th_Character_UK_BaseLoadout.et`) inherits from its `Character_UK_Base.et` and wears its
uniform, and because the UK kits are built almost entirely out of its gear. RHS is also why the
USAF, AFRF and ION sides exist: the factions are RHS's, and their body prefabs inherit from RHS's
`Character_RHS_USAF_Base.et`, `Character_RHS_AFRF_Base.et` and `Character_RHS_ION_base.et`. No other body prefab here
inherits from a mod — the US, USSR and FIA bases are vanilla. 29th Arsenal is one because it
owns the 29th weapon, magazine and optic prefabs the kits hand out, the M5 medic pack, the CBA
vest, the emplacement kits, the overrides of other mods' weapons and gear
(M240, SVD, M72, M79, PRC-349, ACOG) and the M1 Garand anim graph; the kits name them by GUID.
The parade gear, the vest and pack fit-outs, the medical kit and barmine size overrides, and the
radios and relay antennas that keep each side on its own net live here instead. 29th Game Master is one because it owns the
IRR faction: the faction config, its editor label and enum, its flag and icon, its Game Master
registration, its spawn points, its radio relay composition, its R-148E radio and the IRR body
prefab all live there, and the kits, the squad presets and the deploy row name them by the GUIDs
that moved with them. Chungus Core is one because the shotgun loaders
(`RK29_ChungusShotgunLoaders.c`) write its per-shell tube and barrel state, so the loaded shell
type is the one the player picked. Chungus Rifles is one because the parade AKM and its parade
magazine inherit from its `BC_Rifle_AKM.et` and `BC_Magazine_762x39_AK_30rnd_Ball.et`. Nothing
else is.

Those two 29th mods pull in the rest of what a server has to load:

- **29th Arsenal** requires RHS: Status Quo `595F2BF2F44836FB`, RHS: Content Pack 01
  `1337C0DE5DABBEEF`, RHS: Content Pack 02 `BADC0DEDABBEDA5E`, Chungus Rifles `62A711001B8FDEEA`,
  Chungus Shotguns `620E584B1D2C96A4`, Chungus SMGs `60E6F54E174C53C5`, Chungus LMGs
  `61344BDC155A5A28`, WCS Armaments `629B2BA37EFFD577`, British Forces `5AE50EC5B8D6F4AE` and
  29th Game Master `69B4ED19D84A9D12`.
- **29th Game Master** requires 29th ID MapIcons `69D375C3CB13F8CD`.

So every Chungus gun the weapon catalog names (Thompson, Carl Gustaf m/45, BAR, RPK, RPD, the
Garand, the shotguns) arrives with the arsenal: none of them is optional content.

## Content from other mods

The kit config may name prefabs from **any** mod, dependency or not. Four such prefabs are in the
config today: ACE Medical's epinephrine (`5B2FD067D70C1E8F`) and ACE Wirecutters' bolt cutters
(`8554ED3F088BADA6`), both aliases in `Catalogs/RK29_Aliases.conf`, and two kinds of spotting
rounds from 29th Mk153 Mod0 (`0C9DEBE87176C14F`, `EB5E3261097EB04E`).
Until that mod is on the Prod Workshop, the ids `mk153_mod0` and `mk42` point at the arsenal's own
SMAW and its TA31RCO ACOG, and that SMAW does not take the spotting rounds. Everything else the
kits name comes from the dependency chain above. Whatever does not load in a session is left out
of every kit as if it were parked: the row never appears, overrides and exclusions naming it do
nothing, and a group left with nothing is not offered. A kit whose start is missing takes the next
one its list names, and a budget floor comes down to what the remaining defaults spend.

- **Add a mod's gear:** put the mod on the server's mod list and name its prefabs in the
  catalogs or kits. Do **not** add it to `addon.gproj`.
- **Drop a mod:** take it off the server's mod list. Its rows drop out on their own; saved kits
  that used them are flagged as changed until it returns.
- **Authoring in Workbench:** add the mod to your local project to browse its prefabs, and leave
  that `addon.gproj` change uncommitted.
- **Rules:** only config may name optional content. A 29th prefab must never inherit from, and a
  script must never name a class from, a mod that is not a dependency above.

On boot the server log names every prefab the config references that did not load, one line
each, then one warning with the count. A mistyped GUID looks the same as a mod that is not
running, so check that list after changing the config.

## Repo layout

```
Configs/
  KitSystem/
    RK29_KitSetup.conf        entry point - everything below is loaded from here
    Rosters/                  RK29_Roster_<SIDE>    a side's kits, guns, clothes, attachments, magazines
    Catalogs/                 what things are, each written once and named by id everywhere else
      RK29_Weapons, RK29_Garments, RK29_Aliases         guns, clothes, carried items
      RK29_Attachments, RK29_Magazines                  those two, and the groups sides take them in
      RK29_WeaponVersions, RK29_AttachmentVersions, RK29_GarmentVersions
      RK29_Choices                                      the lists a kit offers: items, gear sets, face paint
      RK29_AmmoLoads, RK29_ItemTypes                    how much ammunition, where things are packed
      RK29_FitRules, RK29_Overrides, RK29_Tags
    Kits/                     Common/infantry -> Roles/<role> -> <FACTION>/<role>   (inheritance chain)
  Editor/                     puts the relay antennas in the Game Master's build lists
  Factions/                   who USAF, AFRF and UK are friendly with; radio nets for the first two
  Loadouts/GM29_Kits.conf     deploy-menu rows: one Current Kit row per side + the two TP bodies
  Groups/GM29_Groups.conf     squad presets (every squad offers every kit on its side; TP offers
                              the two BCT bodies)
  Notifications/              mid-round re-kit line for the notification feed (merges into vanilla's)
  System/chimeraInputCommon.conf      default keybinds + the action contexts the kit menu lives in
  Systems/ChimeraSystemsConfig.conf   registers the client-side RK29_KitInputSystem
  UI/RK29_Dialogs.conf        the loadout menu's dialog preset (Apply Kit / Close, action context)
Prefabs/Characters/           the character bodies the deploy rows spawn (see Known issues)
Prefabs/, PrefabsEditable/    parade gear, fit-outs, radios, relay antennas
Scripts/Game/                 GM29_* put our deploy rows and squad presets into the factions
  KitSystem/
    Config/                   the classes the configs are written in, and what loads them
    Facts/                    what a prefab says about itself: room, weight, magazines, zoom
    Offer/                    what one kit may take, worked out from the configs and the picks so far
    Kits/                     every side's kits, and a kit with its picks turned into what to issue
    Dress/                    puts that on a body
    Players/                  who has which kit, asking for one, being dressed at spawn or mid-round
    Saved/                    saved kits, the last used kit and the quick bar, on the player's machine
    Menu/                     the loadout menu, its mannequin, the HUD rows and the gear tag page
    Deploy/                   the Current Kit row of the deploy screen
    Check/                    the config check at game start
  Weapon/                     the launcher sight range computer, parked
UI/KitSystem/                 loadout menu and HUD layouts
```

The `Kits/` path **is** the inheritance chain, read top to bottom: `Common` → `Roles` →
`<FACTION>`. Editing `Roles/role_medic.conf` changes the medic on every side; editing
`US/us_medic.conf` changes only the American one.

What is true of a whole faction lives in its roster file, `Rosters/RK29_Roster_<FACTION>.conf`:
the overrides every one of its kits takes (`face_paint` on US, UK, USAF and ION). The role and the kit come after
them, so what those say wins. To keep a kit out of one, list the override's name in that kit's
`m_aSideOptOuts`. The same line in a role file keeps that role out on every side (`role_parade.conf`).
The face paint list itself is at the end of `RK29_Choices.conf`; the `face_paint` override adds it by
its id.

The roster also holds the side's guns, by type: `rifles`, `carbines`, `smgs`, `sidearms` and so on
(`m_aGuns`). A role's weapon slot names the types it takes, so a rifle added to a side's `rifles`
reaches every kit of that side that takes rifles. See **Weapon slots** below.

Under the guns it holds the side's clothes the same way (`m_aClothes`): `packs`, `vests`, `hats`,
`jackets`, `gloves` and so on. See **Clothing slots** below. Night vision is one more type, `night_vision`:
the `nightvision` list in `RK29_Choices.conf` takes it by name in its own `m_aTypes`.

Its sights, bayonets, muzzle parts and bipods are `m_aAttachments`: the names of attachment groups from
`RK29_Attachments.conf`. Each gun is offered the ones that fit it. See **Attachments** below.

Its magazines are a list too, `m_aMagazines`: the names of magazine groups from
`RK29_Magazines.conf`. Each gun is offered the ones that fit it. See **Ammunition** below.

The roster also says which side its kits are on. A kit file never states a faction or a
`FACTION_*` label; its UI info holds a preview image at most. Name, icon and role labels come from
the role.

Everything a kit wears or carries is a choice, including fixed dress: a clothing slot with one garment
is one the player cannot change. There are no fixed clothing or item lists.

A pick-one group names what a kit starts on in `m_aDefaultList`, best first. The first entry the kit
really has wins, so one list serves every side and the later names are the backups. Giving a side an
entry that is named before its own start changes what that side starts on. A gear set names its
starting variant in `m_aVariantDefaultList`. Weapon and clothing slots start on the first thing listed
unless told otherwise (below). For a gun's attachments it is the first name the gun can take. The round a
gun starts loaded with is the exception: its magazine group says it (`m_sLoaded`).

No list uses order numbers. Each one in `RK29_Choices.conf` states how the menu sorts it in `m_eSort`:

- `AS_WRITTEN`: the order of its entries in the file, then what overrides add.
- `NAME`: by the name the player reads. Clothing slots always use it, except packs.
- `STORAGE`: the pack slot only, which always uses it: smallest first. The size comes from the pack's
  own prefab.
- `ZOOM`: sights, lowest first, by their highest magnification.
- `GUN_TYPE`: weapon slots only, which always use it: by `m_eType` (`RK29_Weapons.conf`) in the order
  of `RK29_EGunType`, then by name. Guns with a badge come after the others.

Donor entries come last in every list, whatever its sort. Entries that tie keep the order of the file.

An open gun list has a row of buttons above it when it has 10 rows or more of two kinds or more, or any badge
or donor gun. They only hide rows.

- `All` and one button for each kind of gun, when the list has two kinds or more. The first kind pressed
  shows only that kind, and more can be added. `All` comes back when it is pressed, when the last kind is
  switched off, when every kind is on, with another kit and in a reopened menu. The kind comes from `m_eType`
  (`RK29_GunFilter.c`: automatic rifles count as rifles).
- `Badge` and `Donor` are on/off switches of their own, which the other buttons never change. The player's
  machine remembers them (`$profile:RK29_GunFilter.json`). A badge gun counts only as `Badge`, a donor gun
  only as `Donor`, and `All` counts neither.

Where whole lists sit in the menu is one list, `m_aSectionOrder` in `RK29_KitSetup.conf`, top to
bottom. `"guns"` in it stands for the gun tiles. A list it does not name sits right under the guns.

In a slot or a roster type, the word `none` in the list lets it be left empty. A list in
`RK29_Choices.conf` holds an `RK29_EntryNone` instead, with `"none"` in `m_aDefaultList` when the kit
starts that way.

## Add a side

ION is the newest side and a good one to copy. A side is made of these parts:

1. **The faction.** It has to exist already, with its own key, its own `m_iOrder` (two factions with the
   same number mix up what a Game Master places) and its own radio net. IRR's is in 29th Game Master; USAF,
   AFRF and ION come from RHS, and `Configs/Factions/` gives the first two nets of their own.
2. **The body**, `Prefabs/Characters/Factions/.../29th_Character_<SIDE>_BaseLoadout.et`, a child of the
   faction's own base character. It gives the side its voice and identity. What it wears does not matter:
   the kit dresses it.
3. **A kit file per role**, `Kits/<SIDE>/<side>_<role>.conf`, each a child of `Roles/role_<role>.conf`.
   Most need nothing but a preview picture. Parade is the exception: its file names the side's parade guns
   and clothes. A role the side should not have gets no file.
4. **The roster**, `Rosters/RK29_Roster_<SIDE>.conf`: the faction key, the body, the starting role, the
   side's guns and clothes by type, its attachment and magazine groups, and the list of kits (`m_aKits`). Start from
   the most similar side's roster. `m_sKitName` has to be new for every kit, and can never change later.
   Name `common` in both group lists.
5. **The entry point**: add the roster to `m_aSideConfigs` in `RK29_KitSetup.conf`.
6. **The deploy menu**: a *Current Kit* row in `GM29_Kits.conf` with the body and the faction key, and the
   body in every squad in `GM29_Groups.conf`. A squad without it offers that side no kit.
7. **The items that differ by side.** Add the faction key to `m_aFactionKeys` wherever the side should have
   something of its own (next).
8. **The radios**: a radio on the side's net under the `radio` alias, and a relay antenna in
   `PrefabsEditable/`, listed in `Configs/Editor/PlaceableEntities/GM29_Loadouts.conf`.

Roles, ammunition amounts, tags, versions and fit rules need nothing: they go by role or by gun. New guns,
clothes, sights and magazines go into their catalogs first, and new sights and magazines into a group.

**`m_aFactionKeys`** says which sides a line is for, by faction key (`RHS_ION`, not `ION`). Rosters make
most of these unnecessary, so it is left in two places:

- In `RK29_Aliases.conf` one name stands for a different prefab per side: `compass` is a US, a Soviet or a
  British one. A line that names the side wins; the line without keys is for everyone else.
- In `RK29_Choices.conf` it is on a row only some sides get, such as colored smokes. A row without keys is for
  every side.

Forgetting a side here is not an error. It gets the line without keys, and where there is none (the map, the
radio, binoculars, colored smokes, parade magazines) it goes without. Look through both files once. Then start the game, read the `[RK29] config` lines, and deploy as each kit.

## Clothing slots

`infantry.conf` has one `RK29_ClothingSlot` in `m_aClothing` for each place clothes go: `Back`, `Hat`,
`Jacket`, `ArmoredVest`, `Pants`, `Boots`, `HandWear`, `Vest`. Each says in `m_aTypes` which of the side's
clothes it takes, by the type names in the roster. A special type is an ordinary one with a word added:
`jackets_crew`, `hats_sniper`, `packs_sapper`. A side that does not list one wears its ordinary `jackets`,
`hats` or `packs` there, so a role can name a type that only some sides have, and a side lists only what
is special about it. Forgetting one gives the ordinary clothes too, with no error.

```
RK29_SideClothes {              in the roster         RK29_ClothingSlot {     in role_crewman.conf
 m_sType "hats_crew"                                   m_aTypes {
 m_aGarments {                                          "hats_crew"
  "helmet_dh132a_01"                                    "donor_hats"
 }                                                     }
}                                                     }
```

- **What a side wears** is its roster. The names are ids from `RK29_Garments.conf`. Garments in
  `m_aDonorGarments` are marked Donor Only and listed last.
- **What a role wears differently** is the slot's line in the role file. `m_aTypes {` replaces what
  `infantry.conf` says, so a role that takes both names both. A side's kit sets the line again only when
  that one kit differs: `uk_combat_engineer.conf` takes `packs_at` without the ordinary packs.
- **One garment for one kit** goes in the slot's own `m_aGarments` or `m_aDonorGarments`, on top of the
  types.
- **What it starts on** is the first garment listed, so a roster type starts with the usual one. The
  slot's `m_aDefaultList` names another, and can name one per side, best first: the first one the kit
  has wins. A roster's `m_aDefaultList` comes after the slot's.
- **Going without** is the word `none`. It sits in the roster where sides differ (gloves, the IRR body
  armour, `pants_crew` on the sides whose crew wear coveralls) and in the slot's `m_aTypes` where it is
  about the role: `packs`, `none` for a rifleman, only `packs` for the automatic rifleman. Listed first, it
  is what the kit starts with.

A slot left with nothing on some side, with no `none` to say that is meant, is an error at startup that
names the kit.

## Item lists

What a kit carries is in `m_aItems`: names of lists in `RK29_Choices.conf`. Gear sets are named the same
way in `m_aGearSets`. The lists themselves are only ever written in `RK29_Choices.conf`, also one that a
single role uses. `infantry.conf` names the ones every kit but parade has, and a role adds its own with a `+`:

```
m_aItems +{
 "medic_supplies"
}
```

Without the `+` the kit loses everything it inherits; the startup check warns and names what was lost.
To trade one list for another, or to take one away, use an override's `m_aSubstitute`, as
`role_sniper.conf` does with its sights.

When a kit needs a list that is only slightly different, change the list with a named override
instead of copying it. `m_aContents` on an override names one list by its id, or a
clothing slot by its name, in `m_sGroup`, then says what to take out and what to put in:

- `m_aRemove`: entry ids. `none` makes the list one that must be answered.
- `m_aAdd`: `list` for everything in a catalog list, `list/entry` for one entry, or `none`.
- `m_aDefaultList`: what the kit starts on, best first, ahead of the names the list gives itself.

The side's overrides run first, then the role's, then the kit's, then the picked specialty's, and the
later one wins. In a
pick-one list nothing added becomes what the kit starts on unless `m_aDefaultList` names it. Taking the
start out moves the kit on to the next name it has; name another one only if that is the wrong one.
In a list of amounts an added entry brings its own counts.

`medic_bag` in `role_medic.conf` is one: the medic gets the side's `packs` and `packs_medic`, and the
override takes the plain M5 out. In clothing slots an override or a rule can name a roster type instead of
the slot, and then it reaches only what that type brought. `night_vision` works the same way.

It also sets what a gun starts with. `m_sGroup "optics"` is the sight list of every gun in the kit, and a
gun's name in front narrows it (see **Naming a gun**). This starts the M4A1 on an SU-230, or on an
RCO where the first is switched off, and leaves the kit's other guns alone:

```
RK29_OverrideContents "{...}" {
 m_sGroup "m4a1:optics"
 m_aDefaultList {
  "su230"
  "ta31rco"
 }
}
```

`bayonets`, `muzzles`, `bipods` and `launcher_optics` work the same way, and so does `sniper_optics`,
which snipers have instead of `optics`. A gun that takes none of the names keeps its usual start.
`m_aRemove` takes a sight away from one kit, except a part the gun comes with. `m_aAdd` does not work here: a gun's attachments
come from the groups in the side's roster.

A gear set's variant goes by the set: `m_sGroup "tow_variant"`. A gun's ammunition, and the round it
starts loaded with, come from its magazine groups, and a role gets others in the roster (see
**Ammunition**). `m_aAdjust` only changes numbers: amounts and budgets. A gear
set's variant has the same block for that set's own lists: the assistants go without the gun that way. Never set a max of 0 to take something away. The override needs a name
that says why it is there.

When the game starts it checks all of this and names each mistake in the log. `[RK29] config ERROR` is
something that cannot work: a change or rule that does nothing on any kit that has it, a garment that is
in no catalog, a slot with nothing in it, an opt-out from something the side does not have.
`[RK29] config WARNING` works but is probably not meant: a group no side has, a swap that reaches nothing.
Start the game once after every change and look for `[RK29] config`.

The parade kits share `role_parade.conf`, which stands alone: nothing in `infantry.conf`
reaches them. Nothing of parade is in the rosters either: each side's own file, such as `us_parade.conf`,
names its guns in `m_aGuns` and its clothes in `m_aGarments`. Enlisted and Officer are two specialties
(below): the kit has what everyone wears, and a side's Officer adds its officer hat, jacket, trousers and
vest. `role_parade.conf` lets every officer leave off the rifle, sidearm or gloves. Officers start in all of
it, with no rifle or sidearm; a new officer hat, jacket or trousers starts on only once that slot's
`m_aDefaultList` names it.

## Specialties

A kit can be played in more than one way: Parade is Enlisted or Officer, a sapper is Balanced, Builder or
Demo. Each way is a line in the kit's
`m_aSpecialties`, and players pick it at the top of the kit. The kit starts on the first one.

A specialty has the same blocks a kit has (guns, clothes, item lists, gear sets, overrides, exclusions
and traits) and **adds** them to the kit's. So:

- What every specialty has stays on the kit, and only what differs goes in the specialty.
- A weapon or clothing slot the kit already has gains the types and guns written here. A slot it does not
  have is added, for that specialty only.
- To take something away, use an override in the specialty, the same as anywhere else.
- A rule about something only one specialty has goes in that specialty.
- A trait on the kit is every specialty's. One that only some have goes in those.
- A specialty's `m_aDefaultList` comes before the kit's.
- `m_sDescription` is optional. Players read it under the name, in the list and on the kit's Specialty
  button. Keep it to about 45 letters, or the button cuts it off: the gear that sets the specialty apart.

```
m_aSpecialties {
 RK29_Specialty "{...}" {
  m_sId "enlisted"
  m_sDisplayName "Enlisted"
 }
 RK29_Specialty "{...}" {
  m_sId "officer"
  m_sDisplayName "Officer"
  m_aClothing {
   RK29_ClothingSlot "{...}" {
    m_sSlot "Hat"
    m_aGarments {
     "hat_patrol_us_02"
    }
   }
  }
 }
}
```

One side's kit changes an inherited specialty by reusing its GUID, as `us_parade.conf` does for Officer.
Saved kits remember the pick by its `m_sId`.

Use a specialty when the choice changes several things at once, or a trait. For a bundle of items a player
takes or leaves, use a gear set; for one thing ruling out another, an exclusion.

## Rules and attachments

A kit's rules are in `m_aExclusions`, one pick ruling out others. Each reads like a sentence:

| Setting | Says |
| --- | --- |
| `m_sWhen` | the pick it watches: `grenades/frag`, a whole list as `grenades`, or `primary/none` for no pick there |
| `m_iMoreThan` | only when there are more than this many. Leave it out for any at all |
| `m_aBlock` | what can then not be taken |
| `m_aAllowOnly` | the other way round: of the lists named, only this can still be taken |

Fill in `m_aBlock` or `m_aAllowOnly`, not both. This one takes the smokes away from a kit with more than
four frags:

```
m_aExclusions {
 RK29_Exclusion "{...}" {
  m_sWhen "grenades/frag"
  m_iMoreThan 4
  m_aBlock {
   "grenades/smoke"
  }
 }
}
```

Blocking a whole list still lets it be left empty; block `list/none` as well when something has to be
picked. With `m_aAllowOnly`, name `list/none` when it may stay empty. The menu warns on the pick
before it is made and says on each greyed row why it is greyed.

Clothes that only go with certain guns are not a kit's rule: that is a gear rule (below). To leave
something out for one way of playing a kit, use a specialty.

A gun's line in `RK29_Weapons.conf` names only its ammunition. The attachments a kit offers come
from its weapon slot: `m_aAttachments` on the slot in `m_aWeapons` names the lists, `optics`,
`sniper_optics`, `launcher_optics`, `bayonets`, `muzzles`, `lasers`, `bipods`, and every gun picked in that
slot is offered what fits it from them. `infantry.conf` gives the primary slot `optics`, `muzzles`, `lasers`
and `bayonets` and the secondary slot `launcher_optics`; a role adds with `m_aAttachments +{`, as
the automatic rifleman and the sniper add `bipods`. A slot that names none offers its guns as they
come (sidearms, the parade rifles). To trade one list for another, a kit's
override swaps it: the sniper turns `optics` into `sniper_optics`. To do it for some guns only, name them in
front: `m21:optics` or `tag.battle_rifle:optics` (**Naming a gun**, below). Swapping for "" takes the list away.

The lists themselves are empty in `RK29_Choices.conf`: they say how the menu shows and sorts them and
what a gun starts on. What is in them comes from the side, in groups, the same way as magazines:

- `Catalogs/RK29_Attachments.conf` holds every attachment once, by id, and the groups they are handed out
  in. A group names the list it goes into (`m_sList`) and its attachments. 1x sights and magnified
  sights are kept in groups of their own: `russian_rail_1x_sights`, `russian_rail_scopes`.
- `Rosters/RK29_Roster_<FACTION>.conf` names the side's groups in `m_aAttachments`. `common` is a shared
  list: the groups that are the same on every side, such as suppressors and most bayonets.
  A side without the gun sees nothing of them.
- A group is named after what is in it, never after the side, so another side can take it too.

Only what physically fits a gun is offered, so a new sight goes into a group that the sides with it
have, or into a new one. A part that seats but does not belong on a gun is kept off it by a rule in
`RK29_FitRules.conf`, which can name a whole group (`group.m240_scopes`). Where the gun itself comes with a part on that spot, that part is what the kit
starts on and there is no None, so a list never names a flash hider or iron sights. A spot with a
single answer is not shown. A new kind of attachment is a new list in `RK29_Choices.conf`, its name on
the slots that may offer it, and a group that goes into it.

Where an item is packed and what gets left out of a kit that is too full is decided by its
**type**, one row in `RK29_ItemTypes.conf`: the containers to try in order, and `m_iKeepRank`. An item
only ever pushes out something with a higher number, never an equal one, so types that should not cost
each other their place share a number. The type is named where the item's prefab is: `m_sType` on the
item in `RK29_Aliases.conf`, on a magazine in `RK29_Magazines.conf`, or on a row that names a prefab
itself. A disposable launcher is its own spare, so the gun says it, in `m_sItemType`. Nothing else sets
packing. An item that should pack differently from the rest of its type gets another type, or a new row
in the table.

When something is still left out, a weapon slot the kit's guns left empty takes the largest item
that is itself a weapon (an AT mine, a spare launcher tube), and what was left out gets one more
try in the room that frees. It never takes a slot a gun of the kit uses, and it is never drawn
into the hands.

`m_sKitName` in a roster is a kit's permanent ID: saved kits and the last-used kit are stored under
it, so never change it. What players read is `m_sDisplayName`, which is free to change.

Only the *Current Kit* rows, one per side, go through the kit system. The *29th TP* rows are plain
vanilla loadouts spawned from their body prefab and never appear in the kit menu.

## Ammunition

No kit lists its magazines. A side's roster names the magazine groups the side has, and a gun is offered
the ones that fit it. Whether one fits is read from the gun and the magazine themselves, so nothing
says it in a config.

- `Catalogs/RK29_Magazines.conf` holds every magazine once, by id, and the groups they are handed out
  in. A group is magazines the same guns take: `ak545_plastic`, `shells_12ga`, `stanag_pmag`. It names
  the one that starts in the gun (`m_sLoaded`, else the first) and the one a kit carries a few of
  beside it (`m_sExtra`, usually tracer).
- `Rosters/RK29_Roster_<FACTION>.conf` names the side's groups in `m_aMagazines`, an entry each.
  `common` is a shared list: the groups that are the same on every side (MP5, pistols, shotgun shells
  and so on). A side without the gun sees nothing of them. When a side needs its own version of one, take that group out
  of `common` and name it in the rosters that keep it; the startup check says so if both reach a gun.
- `Catalogs/RK29_AmmoLoads.conf` holds the amounts: a row per kind of gun, a cell per load. A cell
  gives the most, the fewest, and how many of the loaded and the extra magazine a kit starts with. All
  are allowance points, so a magazine that counts 2 (`m_iCountsAs`) takes 2 of them.
- A gun names its row in `m_sAmmoRow` (`RK29_Weapons.conf`), a role its load in `m_sAmmoLoad`; a role
  that says nothing has `normal`.

Two groups of a side that fit the same gun and share a row are joined into one list, and the first one's
loaded magazine starts in the gun. `m_sAmmoRow` on a group gives it a list and amounts of its own
beside the gun's magazines instead. The 40mm groups have one, so a rifle with a launcher needs nothing
written on it.

A role or a gun that needs other magazines says so on the roster entry they change:

```
RK29_SideMagazines {
 m_sGroup "ak545"
 m_aRoleChanges {
  RK29_RoleMagazines {
   m_sRole "automatic_rifleman"
   m_sGroup "rpk545"
  }
 }
}
```

Everyone on that side has `ak545`, but the automatic rifleman has `rpk545` in its place, so the RPK shows no
30-round magazines. `m_eChange` is a dropdown: `REPLACE`, the default and so not written in the file, or
`APPEND`, which keeps the normal group and gives the role the other one as well.

`m_sGun` narrows a change to one gun or one kind of gun (**Naming a gun**, below):

| Filled in | Who gets it |
| --- | --- |
| `m_sRole` | every gun of that role |
| `m_sRole` and `m_sGun` | that gun in that role |
| `m_sGun` | that gun in every role of the side |

Where several changes on one entry reach the same gun, only the one that names the gun most closely counts:
its own id, then the gun it is a version of, then a tag or a gun list, then no gun at all. Between two that name it
alike, the one with a role counts. Several written for the same role and gun all count, and have to be all
`REPLACE` or all `APPEND`; the startup check says so if they are mixed.

A gun of type `DISPOSABLE_LAUNCHER` has no magazines and keeps the round it comes with. Its spares are more
of the same launcher, and `m_sAmmoRow` says how many. Leave that empty for one without spares, like the
Stinger or the RPO-A.

A magazine that also comes in other colors lists them under itself in `m_aColors`; a gun asks for one
in `m_sMagazineColor` and gets the ordinary magazine where that color is missing.

| Load | Used by |
| --- | --- |
| `normal` | everybody else |
| `reduced` | crewman, pilot |
| `normal_plus` | medic |
| `extra` | rifleman |
| `heavy` | automatic rifleman |
| `sniper` | sniper |
| `parade` | the parade kits |

A row with no cell for a load uses its `normal` one. Belt-fed guns have only `heavy`, so handing one
to another role is a startup error until its row says how much that role gets.

A gun's list is called after its row, `<row>_ammo`, and its entries after the magazines: an override
that has to reach one kit's magazines aims at `rifle_ammo/stanag_tracer`. Saved kits store those names,
so renaming a row or a magazine loses the picks made on it. Guns on one row share their counts:
switching between them keeps what was set, and starts the list over when the counts name a magazine the
new gun does not have or a tag has since taken away. To add a gun, give it a row; if its magazines are
new, add them and a group, and name the group in the rosters or in `common`. The startup check names
what is missing.

## Gear tags

A tag says what a piece of gear is, so a script can take that kind of gear away from a side
and a role, or give it back, without touching a kit file. The tag names live in
`Catalogs/RK29_Tags.conf`; gear lists the ones it has in `m_aTags`, on the gun, the sight or the
item. An item can have several: the MAAWS is a `reusable_launcher` (its gun type) and
`heavy_anti_tank`.

A magazine has its tags on its own entry in `Catalogs/RK29_Magazines.conf`. The ammunition tags are
`he`, `heat`, `ap`, `match` (match and sniper rounds) and `thermobaric`. All of them start on: who gets
AP is decided by which groups hold it, and the tags are there to take it away. `he` holds `infantry_he`
(`40mm_he` and `rocket_he`) and `emplacement_he` (`mortar_he`); a round is tagged with the innermost
one. A disposable launcher is its own round, so its warhead tag sits on the gun as well as on its `heat`
rounds: the M72, RPG-22, RPG-75, LAW 66 and LAW 80 carry `heat`, and switching `heat` off takes the
launcher away with its spares. A row has its
own `m_aTags` only where it names a prefab directly, or is a gear set.

Gear also has some tags nobody writes: its gun type in lower case (`light_machine_gun`,
`pump_shotgun`, ...), its item type (`white_smoke`, `frags`, ...), `magnified_sight` on a sight the
magnified tally counts, and `donor` on a donor row. A catalog tag can hold others in `m_aContains`,
to any depth, and switching it reaches everything inside: `anti_tank` holds light and heavy;
`machine_gun` holds `automatic_rifle` (magazine-fed) and `belt_fed` (light and general purpose);
`emplaced_weapon` holds `emplaced_machine_gun` (M2, NSV), `guided_missile` (TOW, Kornet) and
`mortar`; `smoke` holds `white_smoke` (the screening grenades' item type), `colored_smoke` (the
signal smokes) and `smoke_rounds` (40mm and mortar); `grenade_launcher` holds
`standalone_grenade_launcher` (the M79's gun type) and `underbarrel_launcher`; `shotgun`, `sight`,
`suppressor` and `thermals` work the same way, and `sapper_explosive` holds `demolition` and
`mine`. A tag sits inside one tag only; when one belongs in a second group, that group names it in
`m_aAlsoReaches` instead, as `anti_tank` does `guided_missile`.
A built-in tag gets a catalog line only to sit inside a group. `m_bOffAtStart` keeps a tag's gear
out of every kit until it is given back;
`night_vision`, `thermal_scopes`, `thermal_goggles`, `anti_air`, `laser`, `detachable_suppressor` and `integral_suppressor` start off.

A tag can be switched to three states: on, off, or default, which is what the catalog says.

Only USAF, AFRF and ION have night vision rows. `night_vision` also sits on the night sights: the
five 1PN93s (AFRF) and the 1P87 with the 1PN138 (ION). Neither vanilla nor RHS has a Cold War night
sight, so US and USSR have none. Thermals are kept apart: `thermals` holds `thermal_goggles` (the
Patrol IR) and `thermal_scopes`, which is on the thermal sights each side gets from RHS: the REAP-IR and the M7 RCO with the SNIPE-IR (ION), the PAS-13G and the MDO with the PAS-13G
(USAF), the M8541 with the SNIPE-IR on the M40A5 (USAF and ION), and the TS-30A2 with the PAS-13G on
the M38 (USAF). The MBS stays listed, but only RHS's own MK153 takes it. A USAF, AFRF or ION rifle's sight stays at or under 6x, so
the Russian IT-1TWS (6.6x) is left out.

Suppressors and shotgun chokes share the `muzzles` list (shown as **Muzzle**), since they take the same
threads. The primary slot offers it, and the groups behind it are in `common`, so every side has them.
Each gun keeps only the ones that fit it and starts on its own muzzle part, or None. Every
suppressor is tagged `detachable_suppressor`, so the list is hidden until that tag is given back.
On the M16s and AKs a suppressor greys the bayonet, and the Mark 3 is not offered on the carbine's
M203; the SVD's TGP-V2 does not block its bayonet (RHS's data). RHS's suppressed SR-3M is the plain
gun with its can fitted, so the can is a Muzzle pick, not a gun of its own. RHS's data for that can
also names a 5.45 mount, which would put it on the AK-74, so the attachment rule
`sr3m_suppressor_is_for_9x39` keeps it on the SR-3M. Left out on purpose: the RHS PBS-4 (a copy of
the vanilla one) and the MP5 (its muzzle takes the 5.56 cans, but a suppressed MP5 is its own gun).

Weapon lasers (`lasers`, shown as **Laser**) are RHS's and are tagged `laser`, off at start, so the list is
hidden until that tag is given back. USAF and ION get the AN/PEQ-15 in black or tan, the AN/PEQ-16 and the
AN/PSQ-23, which is a rangefinder as well; ION's Russian rifles with a rail on the handguard also get the Perst. A laser takes the
first free rail on the gun: the top one on most rifles, a side one on the rest. No AFRF gun has a rail for
one, so AFRF has no list. Left out: RHS's LTsU, which replaces the handguard of RHS's own AKS-74UN, a gun
no side has.

Bayonets (`bayonets`) are named after the bayonet, and most fit only their own guns, so they are one
group in `common`. Two lugs take two bayonets each, and there the sides differ: on the M16/M4 lug the US
gets the M9 and USAF and ION get RHS's OKC-3S; on the AK lug every side gets the 6Kh4 and AFRF gets
RHS's 6X9-1 as well. The 6X9-1 needs the 6P20 flash hider, which the AN-94's lug rules out, so the AN-94
keeps only the 6Kh4. The carbines, the short-barrel M4s and the AK-102/104/105 have no lug.

A gun with a built-in suppressor is its own gun, tagged `integral_suppressor`, and sits in every
list its plain version is in, for the same sides: the MP5SD1 and MP5SD3 beside the MP5, the L34A1
beside the L2A3, the suppressed M/45 beside the M/45, the suppressed Precision Marksman beside the
Precision Marksman, and the Welrod in the UK's `sidearms`. `suppressor` stands for
`detachable_suppressor` and `integral_suppressor`, so giving it back offers both. RHS has no
built-in one: its `_SD` rifles are RHS M4s with a screw-on can, and the cans are in `muzzles`.

**Weapon slots.** A kit's guns sit on three slots in `Kits/Common/infantry.conf`: `primary`,
`secondary` and `sidearm`. A role or kit changes one by re-opening it under the same GUID, so a kit
can never hold more guns than the body has slots. Parade does not inherit the file and has its own two.

- `m_aTypes`: which of the side's gun types go in the slot. `infantry.conf` names none for `primary`, so
  every role says its own. The rifleman takes `rifles`, `carbines` and `donor_guns`, the pilot `carbines`
  and `smgs`. A side without guns of a type adds nothing for it.
- `m_aGuns`, `m_aBadgeGuns`, `m_aDonorGuns`: guns only this kit or role adds, on top of its types. The
  US rifleman adds the M21 and the M1 Garand as badge guns. `m_aBadgeGuns` has one block a badge: the
  badge, picked in `m_eBadge`, and the guns that show it. There is only the rifle sharpshooter badge so
  far; a new one is added in `RK29_Badges.c` with its name and icon.
- `m_aDefaultList`: guns to start on, best first. Without it the roster's `m_aDefaultList` decides (USAF on
  the M4A1), and without that the first one of the first type.
- `"none"` lets the slot be left empty, like the None entry of any other list, and starts it empty when
  it comes first. Write it where the reason is. In the side's roster when sides differ: `sidearms` is
  `"m9" "none"` for the US and `"none" "pm" "hipower"` for IRR. In the slot's `m_aTypes` when it is about
  the role: the secondary slot takes `"none" "drill_weapons"`, and the combat engineer's takes
  `"launchers" "drill_weapons"`, so an engineer always carries one.
- `m_aAttachments`: the attachment lists (above).

The roster's types have the same three gun lists. Naming a gun in `m_aBadgeGuns` or `m_aDonorGuns`
gives it to the kit and marks it, so the same gun can be plain on one side and a donor gun on another.
A gun that reaches one slot twice is an error at boot naming the kit and the gun.

`m_aTypes`, `m_aGuns` and the rest add to what is inherited with `+{` and replace it with a bare `{`.
The blocks of `m_aBadgeGuns` always add to what is inherited.

A tag can only hide or return what a kit's slots already hold. The secondary slot (shown as
**Drill weapon**) takes each side's `drill_weapons` and starts empty. The combat engineer's takes
launchers as well and the UK and IRR grenadiers' takes grenade launchers, so they pick one instead of the
other. It holds the
Stinger (US, UK, USAF, ION) or the Igla (USSR, FIA, IRR, AFRF), both `anti_air`, so none of it shows
until `anti_air` is given back. To make another weapon something a switch can hand to any kit, put it
in the roster type its slot takes on every kit, `drill_weapons` or `sidearms`.

Gear with a tag that is off for a kit is left out of the kit's lists as if its mod were not
loaded. A list left empty is not offered. A part a gun's prefab already has fitted comes off the
gun when its catalog attachment has a tag that is off, whether or not the kit offers a choice for
that spot. The same holds for a device a helmet comes with in one of its slots (night vision): it
comes off when every catalog row offering it there has a tag that is off. A row switched off with
`m_bEnabled 0` still counts, so a device the helmet brings but no kit offers gets a parked row whose
only job is its tag (the PVS-31 TAN/BLK, and the Patrol IR thermal under `thermal_goggles`, in the night-vision list). A kit already worn keeps its gear until it is issued again. Every kit's role file
states its role in `m_sRole`, which is what a switch for a role reaches.

From a script, on the server of a Game Master game mode:
`RK29_KitTags.Remove_S("heavy_anti_tank", "US", "rifleman")`, `RK29_KitTags.Add_S(...)`,
`RK29_KitTags.Default_S(...)` and `RK29_KitTags.Reset_S()`. Leave the side or the role `""` for all. Each answers `""` when done,
else the reason. Switches last the session and reach every machine.

A Game Master switches them on the **Loadouts** page of the 29th Menu's Mods tab (29th Game
Master's mod-settings API, `Scripts/Game/KitSystem/Menu/RK29_TagSettingsPage.c`). Side and Role picks
choose whom a switch reaches and are only that Game Master's view. The **Switch** dropdown offers
each listed tag as "turn on" or "turn off", whichever the kits inside the pick are not already
(both when they are mixed), and as "back to default" where it is switched away from it. Under it, **Switched now** has one line per switch, each a button with
a cross at its right end that takes it out. Nothing takes effect until APPLY: picks and crosses
collect, and the list shows the switches as they will be after APPLY, a line not in force yet drawn
in orange and a line about to go drawn in red (its cross keeps it). A cross on an
orange line withdraws that pick. APPLY puts the lot into effect in the order it was made; DISCARD
drops it. A group switched from the dropdown is one line, not one per child. The dropdown lists only tags with
`m_bShowInGmMenu` ticked (`suppressor`, `night_vision`, `thermals`, `anti_air`, `sapper_explosive`, `laser`), plus any tag that has a
line of its own under Switched now. Opened, its field is a search box over the whole catalog,
tags the dropdown does not list included: every word typed has to be in the entry, in any order, with `_`, `-` and `/`
read as spaces and a missing space forgiven ("nightvision"), and Enter picks the marked entry;
**Show every tag**, at the bottom under Advanced, lists the whole catalog for every Game Master at once, children named after
their group ("Thermals / Thermal scopes"). Built-in types the catalog does not place are never
listed. The switches and Show every tag go into Game Master snapshots under the page id `loadouts`.

## Naming a gun

A setting that is about certain guns calls them by any of these, everywhere:

| Name | Means |
| --- | --- |
| a gun's id, `m21` | that gun and its versions. A version's id means only that version |
| `tag.` and a tag or a gun type, `tag.machine_gun` | every gun that has the tag or one inside it. A gun's `m_eType` in lower case is one of its tags |
| `list.` and a gun list, `list.low_sights_blocked` | the guns in that list of `m_aLists` in `RK29_FitRules.conf` |

That holds for the gun in front of a list in an override or a kit's rule (`tag.battle_rifle:optics`),
`m_sGun` on a magazine change, and `m_aOnlyOn`, `m_aNotOn` and `m_aOnlyWith` in the attachment and gear
rules. A forgotten `tag.` or `list.` is an error at startup that says what to write.

After the `/`, `primary/m21` is not a gun but one entry of a list, and only its id works there.

## Attachment rules and gear rules

A gun's lists offer every attachment its rails can physically take. Some of those are still wrong
for the gun: the SU-260 MDO is the M240's sight, a low red dot sits behind an M16A4's front sight
post. `m_aAttachmentRules` in `Catalogs/RK29_FitRules.conf` keeps them off.

The guns in `low_sights_blocked` have something in front of a low sight: a fixed front sight post, or
the left thumb over the rail, which is how the M4A1 Block II and the Mk18 are held.

A rule names gear in `m_aGear` and guns in `m_aOnlyOn` (the gear goes on these guns and no others)
or `m_aNotOn` (never on these). Its id is the reason, and the startup check names it when something
is wrong. A rule only takes away: an attachment named by several rules has to pass every one, and
nothing a gun cannot seat is ever added. A sibling gun (an AK and its GP-25 model, an M16 and its
M203 model) is not a version, so it is named on its own. A name in `m_aOnlyOn` that turns out to hold no gun keeps the gear off every gun.

A list (`m_aLists`) gives a name to a set of guns or of attachments, never both, and a list can
name other lists. Whatever names a list writes `list.` in front, a list of attachments too. List names say what the guns or sights are (`low_sights_blocked`,
`russian_railed_guns`), never which side carries them. Attachments that already are a group of
`RK29_Attachments.conf` need no list: a rule names the group, `group.russian_rail_scopes`.

`m_aGearRules` in the same file is for clothes that only go with certain guns, such as the harness
with belt pouches: name the garment in `m_aGear` and its guns in `m_aOnlyWith`. The garment is greyed
out rather than removed, on every kit of every side, while the player holds another gun from the list
those guns are in. Startup says so if a gun would leave a kit with nothing to wear there.

Both kinds of rule are about the gun, not balance. If the answer would change when another side or
role carried the same gun, it belongs in that role's overrides instead. They are not tags either: a
Game Master never switches them.

When a rule takes a list's start off a gun, the list starts on the next name in its `m_aDefaultList`
that fits, or on the sight the gun comes with; with neither, the game
logs a config error. A sight the gun comes fitted with is taken off at spawn too.

## Versions

Guns, attachments and garments that are the same thing in another look or fit are one row in the menu,
with the version picked under it. Which ones belong together is in `RK29_WeaponVersions.conf`,
`RK29_AttachmentVersions.conf` and `RK29_GarmentVersions.conf`: the main one, what to call it, and its
versions with their names.

Each version is still an ordinary entry with its own id, and a side has only the ones its roster names. A
rule or override on the main gun reaches its versions too (**Naming a gun**).

## Saved kits

Players can save their picks, up to 12 saved kits for each kit, and load them from the kit
menu. They live client-side in the player's profile, never on the server:

| File | Holds |
| --- | --- |
| `$profile:RK29_KitPresets_v2.json` | every saved kit |
| `$profile:RK29_KitLastUsed.json` | for each kit, the name of the saved kit last applied |

A saved kit stores the full pick list, so a later config change cannot silently alter it; a kit
the config has moved under since it was saved is flagged in the menu. On each session the last
applied saved kit is seeded for that kit, unless it was deleted, renamed or changed by the
config, in which case the kit starts at its Standard defaults. Kits built but never saved are
not remembered. The first run imports the old `RK29_KitPresets.json` once and leaves it untouched.

## Round phase

The mod reads the round phase from the 29th Round Timer when it is loaded: during the
preround the briefing HUD is shown and a re-kit heals the player without announcement; once
the round is live a re-kit skips the heal and is announced to the whole server. With no
Round Timer present the phase falls back to `m_bNoTimerOpen` in `RK29_KitSetup.conf`
(`1` = treat as preround, `0` = treat as live). It is `0` in the committed config.

## Diagnostics

Chat commands:

| Command | Does |
| --- | --- |
| `kitmenu` | Toggles the loadout menu (local, ungated, same as F4) |
| `kittag remove <tag> [side] [role]` | Takes a gear tag away, e.g. `kittag remove anti_tank US rifleman`; `all` or nothing means every side or role. Admins and Game Masters only (anyone in Workbench) |
| `kittag add <tag> [side] [role]` | Gives it back the same way |
| `kittag default <tag> [side] [role]` | Puts it back to what the catalog says there |
| `kittag reset` | Undoes every switch |
| `kittag list` / `kittag tags` | What is switched now / every tag, side and role (local, ungated) |

`m_bVerboseLogging` in `RK29_KitSetup.conf` turns on the per-item apply trace (~100 lines
per kit). **Leave it off on a live server** — a briefing applies kits for the whole roster
at once. It is off in the committed config, and the mod prints a warning at startup when it
is on.

## Known issues

**`Character_29th_Parade_Loadout.et` squats on the vanilla Green Beret GUID**
(`894628A45793E7A0` = `US_Army/GreenBerets/Character_US_SF_BaseLoadout.et`). Unlike the
deliberate vest overrides this looks accidental — a Workbench duplicate from `cdeb312`
(2026-06-18) that never got a fresh GUID. Consequences:

- the mod replaces the vanilla SF base loadout server-wide
- `Character_29th_Recruit_Loadout.et` and `Character_29th_Training_Staff_Loadout.et`
  declare that GUID as their parent, so they inherit **from the parade loadout**
- all three files are identical apart from the parent line: same `ID`, same UIInfo name
  `"29th Parade"`, same M21 + M9. The deploy menu's *29th TP - Recruit* and *29th TP -
  Training Staff* both spawn a parade soldier.

The parade *kit* itself no longer depends on this prefab — it is a normal picker kit
(`Kits/US/us_parade.conf`) and nothing in `Configs/` references the prefab any more. Fixing
it means reparenting the two BCT bodies to the vanilla US base and either giving the parade
prefab a fresh GUID or deleting it. Not done yet.
