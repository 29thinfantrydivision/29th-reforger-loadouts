//------------------------------------------------------------------------------------------------
//! Customization config (Configs/KitSystem/RK29_KitSetup.conf + Rosters/ + Catalogs/).
//! A line in a roster is what makes a kit exist. A matching m_sLoadoutName in GM29_Kits.conf gives
//! it a deploy-menu row too; without one it is a picker-only kit.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! The order here is the order guns are listed in. Configs store the name, so a type can be put in
//! anywhere; keep the whole list under RK29_MenuDetailPanel.BADGE_GUNS.
enum RK29_EGunType
{
	NONE,
	SIDEARM,
	ASSAULT_RIFLE,
	BATTLE_RIFLE,
	BOLT_ACTION_RIFLE,
	CARBINE,
	SMG,
	DOUBLE_BARREL_SHOTGUN,
	SEMI_AUTO_SHOTGUN,
	PUMP_SHOTGUN,
	STANDALONE_GRENADE_LAUNCHER,
	AUTOMATIC_RIFLE,
	LIGHT_MACHINE_GUN,
	GENERAL_PURPOSE_MACHINE_GUN,
	DISPOSABLE_LAUNCHER,
	REUSABLE_LAUNCHER,
}

//------------------------------------------------------------------------------------------------
//! A weapon, defined once and referenced by id. Holds only what is true of the weapon everywhere -
//! gear belongs to the kit fielding it, since shared rifles would otherwise fight over dress.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_WeaponDef : RK29_GearDef
{
	[Attribute(desc: "Id options refer to, e.g. \"m249\"", category: "29th")]
	string m_sId;

	[Attribute("0", uiwidget: UIWidgets.ComboBox, desc: "What kind of gun this is. Required: guns are listed by type, then by name, with badge guns and donor guns after the rest. The spares for a DISPOSABLE_LAUNCHER are more of the same launcher, so it needs no magazines", enums: ParamEnumArray.FromEnum(RK29_EGunType), category: "29th")]
	RK29_EGunType m_eType;

	[Attribute(desc: "Weapon prefab. A gun that differs by side is one id per gun, and each roster names its own", params: "et", category: "29th")]
	ResourceName m_sPrefab;

	[Attribute(desc: "What kind of item a spare one is, a name from RK29_ItemTypes.conf. Only for a DISPOSABLE_LAUNCHER, whose spares are more of the same launcher: a magazine brings its own type", category: "29th")]
	string m_sItemType;

	[Attribute(desc: "Color of magazine this gun prefers, one a magazine has in its m_aColors in RK29_Magazines.conf, e.g. tan to match its furniture. EMPTY = the ordinary magazines", category: "29th")]
	string m_sMagazineColor;

	[Attribute(desc: "Which row of RK29_AmmoLoads.conf says how much ammunition a kit gets with this gun, e.g. rifle. EMPTY = none at all", category: "29th")]
	string m_sAmmoRow;

	[Attribute(desc: "Leave EMPTY for the standard loading steps (loaded-magazine picker, delete-and-spawn into the well). Set only for a gun those steps get wrong - a tube shotgun - to hand its loading to that loader class", category: "29th")]
	ref RK29_WeaponLoader m_Loader;

	//------------------------------------------------------------------------------------------------
	bool IsDisposable()
	{
		return m_eType == RK29_EGunType.DISPOSABLE_LAUNCHER;
	}

	//------------------------------------------------------------------------------------------------
	override string Id()
	{
		return m_sId;
	}

	//------------------------------------------------------------------------------------------------
	override string GearKind()
	{
		return "weapon";
	}

	//------------------------------------------------------------------------------------------------
	override ResourceName Prefab()
	{
		return m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	override void CollectTags(RK29_ResolvedGroup g, notnull array<string> outTags)
	{
		if (m_eType != RK29_EGunType.NONE)
			outTags.Insert(RK29_KitTags.GunTypeId(m_eType));
		super.CollectTags(g, outTags);
	}
}

//------------------------------------------------------------------------------------------------
//! Weapon catalog - Configs/KitSystem/Catalogs/RK29_Weapons.conf
[BaseContainerProps(configRoot: true)]
class RK29_WeaponCatalog : RK29_Catalog
{
	[Attribute(desc: "Weapon definitions", category: "29th")]
	ref array<ref RK29_WeaponDef> m_aWeapons;

	//------------------------------------------------------------------------------------------------
	override void MergeInto(notnull RK29_KitSetup setup, ResourceName source)
	{
		setup.m_Weapons.AddAll(m_aWeapons);
	}
}

//------------------------------------------------------------------------------------------------
//! One kit in a side's roster. It states no doctrine: optics come from the
//! m_bIsOpticsPoint groups its weapons offer, override from the composition's m_aOverrides, and the
//! magnified exemption from the attachment group.
[BaseContainerProps(), SCR_BaseContainerCustomTitleFields({"m_sDisplayName", "m_sKitName"}, "%1 - %2")]
class RK29_SideKit
{
	[Attribute(desc: "This kit's permanent id: saved kits are stored under it, so do not change it - change m_sDisplayName instead. Matching m_sLoadoutName in GM29_Kits.conf gives it a deploy-menu row of its own; with no match it is a picker-only kit - offered in the kit menu, spawned through the Current Kit row", category: "29th")]
	string m_sKitName;

	[Attribute(desc: "The name players read, everywhere", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "This kit's composition. Left empty, the kit is not built", params: "conf class=RK29_KitComposition", category: "29th")]
	ResourceName m_sComposition;

	//! Set at load, never null: the roster this kit is in.
	RK29_SideSetup m_Side;

	protected ref array<ref RK29_SideKit> m_aBySpecialty = {};

	//! Set on the rows BuildSpecialties makes, null on the ones a roster has.
	RK29_Specialty m_Specialty;
	protected ref RK29_KitComposition m_SpecialtyKit;
	protected ref map<string, ref array<string>> m_mMagazineGroups = new map<string, ref array<string>>();

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sKitName;
	}

	//------------------------------------------------------------------------------------------------
	string FactionKey()
	{
		return m_Side.m_sFactionKey;
	}

	//------------------------------------------------------------------------------------------------
	//! The shared job, from the composition. "" for a kit with none.
	string Role()
	{
		RK29_KitComposition comp = Composition();
		if (!comp)
			return "";
		return comp.m_sRole;
	}

	//------------------------------------------------------------------------------------------------
	RK29_KitComposition Composition()
	{
		if (m_SpecialtyKit)
			return m_SpecialtyKit;
		return RK29_ConfigLoader.LoadComposition(m_sComposition);
	}

	//------------------------------------------------------------------------------------------------
	void BuildSpecialties()
	{
		m_aBySpecialty.Clear();
		RK29_KitComposition comp = Composition();
		if (!comp || !comp.m_aSpecialties)
			return;

		foreach (RK29_Specialty specialty : comp.m_aSpecialties)
		{
			if (!specialty)
				continue;
			RK29_SideKit made = RK29_SideKit.Cast(Clone());
			made.m_aBySpecialty = {};
			made.m_mMagazineGroups = new map<string, ref array<string>>();
			made.m_Specialty = specialty;
			made.m_SpecialtyKit = comp.With(specialty);
			m_aBySpecialty.Insert(made);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The kit's name for a message, with the specialty it is about.
	string NameAsPlayed()
	{
		if (!m_Specialty)
			return m_sKitName;
		return m_sKitName + " (" + m_Specialty.m_sId + ")";
	}

	//------------------------------------------------------------------------------------------------
	//! This kit once for each specialty, or itself when it has none.
	array<RK29_SideKit> AsPlayed()
	{
		array<RK29_SideKit> played = {};
		foreach (RK29_SideKit made : m_aBySpecialty)
			played.Insert(made);
		if (played.IsEmpty())
			played.Insert(this);
		return played;
	}

	//------------------------------------------------------------------------------------------------
	//! The magazine groups a gun is offered from in this kit.
	array<string> MagazineGroupsFor(notnull RK29_KitSetup setup, string gun)
	{
		array<string> groups = m_mMagazineGroups.Get(gun);
		if (groups)
			return groups;

		array<string> named = {};
		if (m_Side.m_aMagazines)
		{
			foreach (RK29_SideMagazines magazines : m_Side.m_aMagazines)
			{
				if (magazines)
					magazines.AddFor(setup, Role(), gun, named);
			}
		}

		groups = {};
		foreach (string id : named)
			setup.SpreadMagazines(id, groups);
		m_mMagazineGroups.Set(gun, groups);
		return groups;
	}
}

//------------------------------------------------------------------------------------------------
//! One faction's kits - Configs/KitSystem/Rosters/RK29_Roster_*.conf
[BaseContainerProps(configRoot: true)]
class RK29_SideSetup : RK29_Catalog
{
	[Attribute(desc: "Faction key this file covers, e.g. US", category: "29th")]
	string m_sFactionKey;

	[Attribute(desc: "Body every kit on this side spawns as. Faction identity - affiliation, voices, identity - lives here and config cannot dress it, which is the one thing that genuinely needs a prefab per side", params: "et", category: "29th")]
	ResourceName m_sBodyPrefab;

	[Attribute(desc: "Role a player of this side starts on before they have ever picked a kit, an m_sRole, e.g. parade - what Current Kit spawns on a first deploy. The side's first kit of that role is the one. EMPTY, or a role this side has no kit for = the side's first kit", category: "29th")]
	string m_sDefaultRole;

	[Attribute(desc: "Overrides EVERY kit of this side takes, unless the kit names one in its m_aSideOptOuts. They come before the role and the kit, so where one of those says something different about the same target, it wins. One that changes a worn slot reaches a kit's own list on that slot too", category: "29th")]
	ref array<ref RK29_OverrideStep> m_aOverrides;

	[Attribute(desc: "This side's guns by type. A kit's weapon slots name the types they take", category: "29th")]
	ref array<ref RK29_SideGuns> m_aGuns;

	[Attribute(desc: "This side's clothes by type, night vision included. A kit's clothing slots name the types they take", category: "29th")]
	ref array<ref RK29_SideClothes> m_aClothes;

	[Attribute(desc: "Attachments this side has: ids of groups or of a shared list from RK29_Attachments.conf, e.g. rco_scopes or common. Every gun is offered the ones that fit it", category: "29th")]
	ref array<string> m_aAttachments;

	[Attribute(desc: "Guns and garments this side's kits start on, best first, for a slot whose own m_aDefaultList names none it has. EMPTY = the first of the first type the slot takes", category: "29th")]
	ref array<string> m_aDefaultList;

	[Attribute(desc: "Magazines this side has. Every gun is offered the ones that fit it", category: "29th")]
	ref array<ref RK29_SideMagazines> m_aMagazines;

	[Attribute(desc: "This side's kits", category: "29th")]
	ref array<ref RK29_SideKit> m_aKits;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sFactionKey;
	}

	//------------------------------------------------------------------------------------------------
	override void MergeInto(notnull RK29_KitSetup setup, ResourceName source)
	{
		setup.m_Sides.Add(this);
		if (!m_aKits)
			return;

		foreach (RK29_SideKit sideKit : m_aKits)
		{
			if (!sideKit)
				continue;
			sideKit.m_Side = this;
			setup.m_Kits.Add(sideKit);
		}
	}

	//------------------------------------------------------------------------------------------------
	RK29_SideGuns FindGuns(string type)
	{
		if (!m_aGuns)
			return null;

		foreach (RK29_SideGuns guns : m_aGuns)
		{
			if (guns && guns.m_sType == type)
				return guns;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	RK29_SideClothes FindClothes(string type)
	{
		RK29_SideClothes clothes = ClothesOfType(type);
		int cut = type.LastIndexOf("_");
		if (clothes || cut < 1)
			return clothes;
		return ClothesOfType(type.Substring(0, cut));
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_SideClothes ClothesOfType(string type)
	{
		if (!m_aClothes)
			return null;

		foreach (RK29_SideClothes clothes : m_aClothes)
		{
			if (clothes && clothes.m_sType == type)
				return clothes;
		}
		return null;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_KitSetup
{
	[Attribute("0", desc: "Phase assumed when the 29th Round Timer is NOT loaded: 1 = preround (briefing HUD shown, a live re-kit heals and goes unannounced), 0 = live (no HUD, every live re-kit skips the heal and is announced to the whole server)", category: "29th")]
	bool m_bNoTimerOpen;

	[Attribute("0", desc: "1 = print the per-item apply trace (every strip, container weighing and placement). Debugging aid - leave off on a live server, a briefing would print thousands of lines", category: "29th")]
	bool m_bVerboseLogging;

	[Attribute(desc: "Per-side kit configs (Rosters folder)", params: "conf", category: "29th")]
	ref array<ResourceName> m_aSideConfigs;

	[Attribute(desc: "Item type catalogs (Catalogs folder)", params: "conf class=RK29_ItemTypeCatalog", category: "29th")]
	ref array<ResourceName> m_aItemTypeConfigs;

	[Attribute(desc: "Item alias catalogs (Catalogs folder)", params: "conf class=RK29_ItemAliasCatalog", category: "29th")]
	ref array<ResourceName> m_aAliasConfigs;

	[Attribute(desc: "Magazine catalogs (Catalogs folder)", params: "conf class=RK29_MagazineCatalog", category: "29th")]
	ref array<ResourceName> m_aMagazineConfigs;

	[Attribute(desc: "Ammunition amount catalogs (Catalogs folder)", params: "conf class=RK29_AmmoLoadCatalog", category: "29th")]
	ref array<ResourceName> m_aAmmoLoadConfigs;

	[Attribute(desc: "Weapon catalogs (Catalogs folder)", params: "conf class=RK29_WeaponCatalog", category: "29th")]
	ref array<ResourceName> m_aWeaponConfigs;

	[Attribute(desc: "Choice group catalogs (Catalogs folder)", params: "conf class=RK29_ChoiceGroupCatalog", category: "29th")]
	ref array<ResourceName> m_aChoiceConfigs;

	[Attribute(desc: "Attachment catalogs (Catalogs folder)", params: "conf class=RK29_AttachmentCatalog", category: "29th")]
	ref array<ResourceName> m_aAttachmentConfigs;

	[Attribute(desc: "Garment catalogs (Catalogs folder)", params: "conf class=RK29_GarmentCatalog", category: "29th")]
	ref array<ResourceName> m_aGarmentConfigs;

	[Attribute(desc: "Weapon version catalogs (Catalogs folder): which guns are versions of one another, shown as one row with a pick of versions under it", params: "conf class=RK29_VersionCatalog", category: "29th")]
	ref array<ResourceName> m_aWeaponVersionConfigs;

	[Attribute(desc: "Attachment version catalogs (Catalogs folder): which attachments are versions of one another, shown as one row with a pick of versions under it", params: "conf class=RK29_VersionCatalog", category: "29th")]
	ref array<ResourceName> m_aAttachmentVersionConfigs;

	[Attribute(desc: "Garment version catalogs (Catalogs folder): which garments are versions of one another, shown as one row with a pick of versions under it", params: "conf class=RK29_VersionCatalog", category: "29th")]
	ref array<ResourceName> m_aGarmentVersionConfigs;

	[Attribute(desc: "Override catalogs - steps a kit names by id rather than copying", category: "29th")]
	ref array<ResourceName> m_aOverrideConfigs;

	[Attribute(desc: "Gear tag catalogs (Catalogs folder)", params: "conf class=RK29_TagCatalog", category: "29th")]
	ref array<ResourceName> m_aTagConfigs;

	[Attribute(desc: "Fit rule catalogs (Catalogs folder): which attachments a gun may take beyond what it can physically seat, and which clothes only go with certain guns", params: "conf class=RK29_FitRuleCatalog", category: "29th")]
	ref array<ResourceName> m_aFitRuleConfigs;

	[Attribute(desc: "Choice group ids in the order the menu shows them, top to bottom. \"guns\" stands for the gun tiles: what is named before it sits above them. A group that is not named here sits right under the guns, in the order its kit lists it", category: "29th")]
	ref array<string> m_aSectionOrder;

	//! The word in m_aSectionOrder that stands for the gun tiles.
	static const string GUN_SECTIONS = "guns";

	//! Added to the place of what sits above the guns: past RK29_MenuTileColumn.WEAPON_BAND.
	protected static const int ABOVE_GUNS = -100;

	// What the files above hold, put together by RK29_ConfigLoader.

	ref RK29_Index<RK29_SideSetup> m_Sides = new RK29_Index<RK29_SideSetup>();
	ref RK29_Index<RK29_SideKit> m_Kits = new RK29_Index<RK29_SideKit>();
	ref RK29_Index<RK29_ItemType> m_ItemTypes = new RK29_Index<RK29_ItemType>();
	ref RK29_Index<RK29_ItemAlias> m_Aliases = new RK29_Index<RK29_ItemAlias>();
	ref RK29_Index<RK29_MagazineList> m_MagazineLists = new RK29_Index<RK29_MagazineList>();
	ref RK29_Index<RK29_MagazineGroup> m_MagazineGroups = new RK29_Index<RK29_MagazineGroup>();
	ref RK29_Index<RK29_Magazine> m_Magazines = new RK29_Index<RK29_Magazine>();
	ref RK29_Index<RK29_AmmoRow> m_AmmoRows = new RK29_Index<RK29_AmmoRow>();
	ref RK29_Index<RK29_WeaponDef> m_Weapons = new RK29_Index<RK29_WeaponDef>();
	ref RK29_Index<RK29_ChoiceGroup> m_ChoiceGroups = new RK29_Index<RK29_ChoiceGroup>();
	ref RK29_Index<RK29_Override> m_Overrides = new RK29_Index<RK29_Override>();
	ref RK29_Index<RK29_AttachmentSetList> m_AttachmentSetLists = new RK29_Index<RK29_AttachmentSetList>();
	ref RK29_Index<RK29_AttachmentSet> m_AttachmentSets = new RK29_Index<RK29_AttachmentSet>();
	ref RK29_Index<RK29_AttachmentDef> m_Attachments = new RK29_Index<RK29_AttachmentDef>();
	ref RK29_Index<RK29_GarmentDef> m_Garments = new RK29_Index<RK29_GarmentDef>();
	ref RK29_Index<RK29_TagDef> m_Tags = new RK29_Index<RK29_TagDef>();
	ref RK29_Index<RK29_VersionFamily> m_WeaponVersions = new RK29_Index<RK29_VersionFamily>();
	ref RK29_Index<RK29_VersionFamily> m_AttachmentVersions = new RK29_Index<RK29_VersionFamily>();
	ref RK29_Index<RK29_VersionFamily> m_GarmentVersions = new RK29_Index<RK29_VersionFamily>();
	ref RK29_Index<RK29_GearList> m_GearLists = new RK29_Index<RK29_GearList>();
	ref RK29_Index<RK29_AttachmentRule> m_AttachmentRules = new RK29_Index<RK29_AttachmentRule>();
	ref RK29_Index<RK29_GearRule> m_GearRules = new RK29_Index<RK29_GearRule>();

	// worked out on first ask
	protected ref map<string, RK29_AttachmentDef> m_mAttachmentByPrefab;
	protected ref map<string, ref RK29_AttachmentDef> m_mStandardParts = new map<string, ref RK29_AttachmentDef>();    // parts guns come with that no catalog lists
	protected ref array<string> m_aOffAtStart;
	protected ref RK29_FitRuleIndex m_FitRules;
	protected ref map<string, ref RK29_GunNames> m_mGunNames = new map<string, ref RK29_GunNames>();

	//------------------------------------------------------------------------------------------------
	RK29_FitRuleIndex FitRules()
	{
		if (!m_FitRules)
			m_FitRules = new RK29_FitRuleIndex(this);
		return m_FitRules;
	}

	//------------------------------------------------------------------------------------------------
	//! Null for no gun.
	RK29_GunNames GunNames(string weaponId)
	{
		if (weaponId == "")
			return null;

		RK29_GunNames names = m_mGunNames.Get(weaponId);
		if (!names)
		{
			names = new RK29_GunNames(this, weaponId);
			m_mGunNames.Set(weaponId, names);
		}
		return names;
	}

	//------------------------------------------------------------------------------------------------
	RK29_AttachmentDef FindAttachmentDef(string id)
	{
		RK29_AttachmentDef found = m_Attachments.Find(id);
		if (found)
			return found;
		return m_mStandardParts.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	RK29_AttachmentDef FindAttachmentByPrefab(ResourceName prefab)
	{
		if (prefab == ResourceName.Empty)
			return null;

		if (!m_mAttachmentByPrefab)
		{
			m_mAttachmentByPrefab = new map<string, RK29_AttachmentDef>();
			foreach (RK29_AttachmentDef def : m_Attachments.m_aAll)
			{
				if (def.m_sPrefab == ResourceName.Empty)
					continue;
				string key = RK29_Prefabs.PrefabKey(def.m_sPrefab);
				if (!m_mAttachmentByPrefab.Contains(key))
					m_mAttachmentByPrefab.Set(key, def);
			}
		}

		return m_mAttachmentByPrefab.Get(RK29_Prefabs.PrefabKey(prefab));
	}

	//------------------------------------------------------------------------------------------------
	array<string> OffAtStartTags()
	{
		if (!m_aOffAtStart)
		{
			m_aOffAtStart = {};
			foreach (RK29_TagDef def : m_Tags.m_aAll)
			{
				if (def.m_bOffAtStart)
					RK29_KitTags.Expand(this, def.m_sId, m_aOffAtStart);
			}
		}
		return m_aOffAtStart;
	}

	//------------------------------------------------------------------------------------------------
	//! The id FindAttachmentDef answers for a part a gun comes with.
	string StandardPartId(ResourceName part)
	{
		RK29_AttachmentDef known = FindAttachmentByPrefab(part);
		if (known)
			return known.m_sId;

		if (!m_mStandardParts.Contains(part))
		{
			RK29_AttachmentDef def = new RK29_AttachmentDef();
			def.m_sId = part;
			def.m_sPrefab = part;
			m_mStandardParts.Set(part, def);
		}
		return part;
	}

	//------------------------------------------------------------------------------------------------
	array<RK29_SideKit> KitsAsPlayed()
	{
		array<RK29_SideKit> played = {};
		foreach (RK29_SideKit sideKit : m_Kits.m_aAll)
			played.InsertAll(sideKit.AsPlayed());
		return played;
	}

	//------------------------------------------------------------------------------------------------
	//! The side's configured starting kit, "" when that side declared no role or has no kit of it.
	string DefaultKitName(string factionKey)
	{
		foreach (RK29_SideKit sideKit : m_Kits.m_aAll)
		{
			if (sideKit.FactionKey() != factionKey || sideKit.m_Side.m_sDefaultRole == "")
				continue;
			if (sideKit.Role() == sideKit.m_Side.m_sDefaultRole)
				return sideKit.m_sKitName;
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! The body this side spawns before its kit is on it - vanilla's BaseLoadout, dressed as a plain
	//! soldier so a dedicated server's delay does not show a naked one.
	ResourceName SideBody(string factionKey)
	{
		foreach (RK29_SideSetup side : m_Sides.m_aAll)
		{
			if (side.m_sFactionKey == factionKey && side.m_sBodyPrefab != ResourceName.Empty)
				return side.m_sBodyPrefab;
		}
		return ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	RK29_MagazineList SharedListOf(string groupId)
	{
		foreach (RK29_MagazineList shared : m_MagazineLists.m_aAll)
		{
			if (shared.m_aGroups && shared.m_aGroups.Contains(groupId))
				return shared;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	void SpreadMagazines(string id, notnull array<string> outGroups)
	{
		RK29_MagazineList shared = m_MagazineLists.Find(id);
		if (!shared)
			outGroups.Insert(id);
		else if (shared.m_aGroups)
			outGroups.InsertAll(shared.m_aGroups);
	}

	//------------------------------------------------------------------------------------------------
	void SpreadAttachments(string id, notnull array<string> outGroups)
	{
		RK29_AttachmentSetList shared = m_AttachmentSetLists.Find(id);
		if (!shared)
			outGroups.Insert(id);
		else if (shared.m_aGroups)
			outGroups.InsertAll(shared.m_aGroups);
	}

	//------------------------------------------------------------------------------------------------
	ResourceName WeaponPrefab(string id)
	{
		RK29_WeaponDef def = m_Weapons.Find(id);
		if (!def)
		{
			// Once, not Print: the menu runs this per weapon group on every pick
			RK29_Log.Once(string.Format("[RK29] config ERROR - weapon id '%1' is not in the weapon"
				+ " catalog", id), LogLevel.ERROR);
			return ResourceName.Empty;
		}
		return def.m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	//! The gun's own loader, or null for the standard loading steps (and for an ownerless group).
	RK29_WeaponLoader LoaderOf(string weaponId)
	{
		RK29_WeaponDef def = m_Weapons.Find(weaponId);
		if (!def)
			return null;
		return def.m_Loader;
	}

	//------------------------------------------------------------------------------------------------
	//! Where a group sits among the sections: 0 right under the guns, which is also where a group
	//! the list does not name goes. Positive sinks, negative is above the guns.
	int PlaceOf(string groupId)
	{
		if (!m_aSectionOrder)
			return 0;

		int at = m_aSectionOrder.Find(groupId);
		if (at < 0)
			return 0;

		int place = at - m_aSectionOrder.Find(GUN_SECTIONS);
		if (place < 0)
			place += ABOVE_GUNS;
		return place;
	}

	//------------------------------------------------------------------------------------------------
	//! An alias's prefab for a faction, empty when there is none.
	ResourceName ResolveAlias(string alias, string factionKey)
	{
		RK29_ItemAlias found = m_Aliases.Find(alias);
		if (!found)
			return ResourceName.Empty;
		return found.PrefabFor(factionKey);
	}
}
