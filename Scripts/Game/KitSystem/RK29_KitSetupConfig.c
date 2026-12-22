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
	override string GearId()
	{
		return m_sId;
	}

	//------------------------------------------------------------------------------------------------
	override string GearKind()
	{
		return "weapon";
	}

	//------------------------------------------------------------------------------------------------
	override RK29_GearDef FindOfKind(notnull RK29_KitSetup setup, string id)
	{
		return setup.FindWeaponDef(id);
	}
}

//------------------------------------------------------------------------------------------------
//! Weapon catalog - Configs/KitSystem/Catalogs/RK29_Weapons.conf
[BaseContainerProps(configRoot: true)]
class RK29_WeaponCatalog
{
	[Attribute(desc: "Weapon definitions", category: "29th")]
	ref array<ref RK29_WeaponDef> m_aWeapons;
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

	//! Everything below is stamped at load from the owning side config - the roster line names neither
	//! its faction nor its body.
	string m_sSideFactionKey;

	ResourceName m_sSideBodyPrefab;

	string m_sSideDefaultRole;

	ref array<ref RK29_OverrideStep> m_aSideOverrides;

	ref array<ref RK29_SideGuns> m_aSideGuns;

	ref array<ref RK29_SideClothes> m_aSideClothes;
	ref array<string> m_aSideAttachments;
	ref array<ref RK29_SideMagazines> m_aSideMagazines;
	ref map<string, ref array<string>> m_mMagazineGroups;

	ref array<string> m_aSideDefaultList;

	protected ref array<ref RK29_SideKit> m_aBySpecialty = {};

	//! Set on the rows BuildSpecialties makes, null on the ones a roster has.
	RK29_Specialty m_Specialty;
	protected ref RK29_KitComposition m_SpecialtyKit;

	//------------------------------------------------------------------------------------------------
	RK29_KitComposition Composition()
	{
		if (m_SpecialtyKit)
			return m_SpecialtyKit;
		return RK29_KitCompose.LoadComposition(m_sComposition);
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
	RK29_SideGuns FindSideGuns(string type)
	{
		if (!m_aSideGuns)
			return null;

		foreach (RK29_SideGuns guns : m_aSideGuns)
		{
			if (guns && guns.m_sType == type)
				return guns;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_SideClothes FindSideClothes(string type)
	{
		if (!m_aSideClothes)
			return null;

		foreach (RK29_SideClothes clothes : m_aSideClothes)
		{
			if (clothes && clothes.m_sType == type)
				return clothes;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	RK29_SideClothes FindClothesFor(string type)
	{
		RK29_SideClothes clothes = FindSideClothes(type);
		int cut = type.LastIndexOf("_");
		if (clothes || cut < 1)
			return clothes;
		return FindSideClothes(type.Substring(0, cut));
	}

	//------------------------------------------------------------------------------------------------
	//! A method rather than a plain field read, so a per-kit body override can come back in one
	//! place if a body ever differs in something config cannot dress (an extra weapon slot).
	ResourceName BodyPrefab()
	{
		return m_sSideBodyPrefab;
	}
}

//------------------------------------------------------------------------------------------------
//! One faction's kits - Configs/KitSystem/Rosters/RK29_Roster_*.conf
[BaseContainerProps(configRoot: true)]
class RK29_SideSetup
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

	//============================================================================================
	// Runtime - merge destinations. RK29_KitManager.LoadSetup appends to these at boot, so
	// authoring one here is a duplicate sitting ahead of the catalog's, not an override. Hidden
	// (uiwidget None) rather than deleted so old data still deserializes - vanilla does the same
	// with SCR_PowerPole.m_aSlots. Kept as ref arrays because LoadSetup null-guards them.
	//============================================================================================

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aWeaponConfigs", category: "29th")]
	ref array<ref RK29_WeaponDef> m_aWeaponDefs;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aItemTypeConfigs", category: "29th")]
	ref array<ref RK29_ItemType> m_aItemTypes;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aAliasConfigs", category: "29th")]
	ref array<ref RK29_ItemAlias> m_aAliases;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aMagazineConfigs", category: "29th")]
	ref array<ref RK29_MagazineList> m_aMagazineLists;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aMagazineConfigs", category: "29th")]
	ref array<ref RK29_MagazineGroup> m_aMagazineGroups;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aMagazineConfigs", category: "29th")]
	ref array<ref RK29_Magazine> m_aMagazines;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aAmmoLoadConfigs", category: "29th")]
	ref array<ref RK29_AmmoRow> m_aAmmoRows;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aSideConfigs", category: "29th")]
	ref array<ref RK29_SideKit> m_aKits;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aChoiceConfigs", category: "29th")]
	ref array<ref RK29_ChoiceGroup> m_aChoiceGroups;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aAttachmentConfigs", category: "29th")]
	ref array<ref RK29_AttachmentSetList> m_aAttachmentSetLists;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aAttachmentConfigs", category: "29th")]
	ref array<ref RK29_AttachmentSet> m_aAttachmentSets;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aAttachmentConfigs", category: "29th")]
	ref array<ref RK29_AttachmentDef> m_aAttachments;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aGarmentConfigs", category: "29th")]
	ref array<ref RK29_GarmentDef> m_aGarments;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aWeaponVersionConfigs", category: "29th")]
	ref array<ref RK29_VersionFamily> m_aWeaponVersions;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aAttachmentVersionConfigs", category: "29th")]
	ref array<ref RK29_VersionFamily> m_aAttachmentVersions;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aGarmentVersionConfigs", category: "29th")]
	ref array<ref RK29_VersionFamily> m_aGarmentVersions;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aOverrideConfigs", category: "29th")]
	ref array<ref RK29_Override> m_aOverrides;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aTagConfigs", category: "29th")]
	ref array<ref RK29_TagDef> m_aTagDefs;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aFitRuleConfigs", category: "29th")]
	ref array<ref RK29_GearList> m_aGearLists;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aFitRuleConfigs", category: "29th")]
	ref array<ref RK29_AttachmentRule> m_aAttachmentRules;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aFitRuleConfigs", category: "29th")]
	ref array<ref RK29_GearRule> m_aGearRules;

	//============================================================================================
	// ID indices, built on first ask and never invalidated. Lazy is safe only because
	// RK29_KitManager.LoadSetup finishes every catalog merge before any Find is asked and assigns
	// a fresh RK29_KitSetup each call; nothing else appends to the runtime lists. First match wins
	// - a duplicate id is ignored, not overwritten. Values are weak; the ref arrays above own them.
	//============================================================================================

	protected ref map<string, RK29_ChoiceGroup> m_mChoiceGroupIndex;
	protected ref map<string, RK29_Override> m_mOverrideIndex;
	protected ref map<string, RK29_AttachmentDef> m_mAttachmentIndex;
	protected ref map<string, RK29_AttachmentDef> m_mAttachmentByPrefab;
	protected ref map<string, RK29_GarmentDef> m_mGarmentIndex;
	protected ref array<string> m_aOffAtStart;
	// parts read off guns, which no catalog lists; these own their values
	protected ref map<string, ref RK29_AttachmentDef> m_mStandardParts = new map<string, ref RK29_AttachmentDef>();
	protected ref map<string, RK29_SideKit> m_mKitsByName;
	protected ref map<string, RK29_ItemType> m_mItemTypeIndex;
	protected ref map<string, RK29_ItemAlias> m_mAliasIndex;
	protected ref map<string, RK29_WeaponDef> m_mWeaponDefIndex;
	protected ref map<string, RK29_TagDef> m_mTagDefIndex;
	protected ref map<string, RK29_MagazineGroup> m_mMagazineGroupIndex;
	protected ref map<string, RK29_Magazine> m_mMagazineIndex;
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
	RK29_ChoiceGroup FindChoiceGroup(string id)
	{
		if (id == "" || !m_aChoiceGroups)
			return null;

		if (!m_mChoiceGroupIndex)
		{
			m_mChoiceGroupIndex = new map<string, RK29_ChoiceGroup>();
			foreach (RK29_ChoiceGroup g : m_aChoiceGroups)
			{
				if (g && !m_mChoiceGroupIndex.Contains(g.m_sId))
					m_mChoiceGroupIndex.Set(g.m_sId, g);
			}
		}

		return m_mChoiceGroupIndex.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	RK29_Override FindOverride(string id)
	{
		if (id == "" || !m_aOverrides)
			return null;

		if (!m_mOverrideIndex)
		{
			m_mOverrideIndex = new map<string, RK29_Override>();
			foreach (RK29_Override p : m_aOverrides)
			{
				if (p && !m_mOverrideIndex.Contains(p.m_sId))
					m_mOverrideIndex.Set(p.m_sId, p);
			}
		}

		return m_mOverrideIndex.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	RK29_AttachmentDef FindAttachmentDef(string id)
	{
		if (id == "" || !m_aAttachments)
			return null;

		if (!m_mAttachmentIndex)
		{
			m_mAttachmentIndex = new map<string, RK29_AttachmentDef>();
			foreach (RK29_AttachmentDef def : m_aAttachments)
			{
				if (def && !m_mAttachmentIndex.Contains(def.m_sId))
					m_mAttachmentIndex.Set(def.m_sId, def);
			}
		}

		RK29_AttachmentDef found = m_mAttachmentIndex.Get(id);
		if (found)
			return found;
		return m_mStandardParts.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	RK29_AttachmentDef FindAttachmentByPrefab(ResourceName prefab)
	{
		if (prefab == ResourceName.Empty || !m_aAttachments)
			return null;

		if (!m_mAttachmentByPrefab)
		{
			m_mAttachmentByPrefab = new map<string, RK29_AttachmentDef>();
			foreach (RK29_AttachmentDef def : m_aAttachments)
			{
				if (!def || def.m_sPrefab == ResourceName.Empty)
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
			if (m_aTagDefs)
			{
				foreach (RK29_TagDef def : m_aTagDefs)
				{
					if (def && def.m_bOffAtStart)
						RK29_KitTags.Expand(this, def.m_sId, m_aOffAtStart);
				}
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
	//! No empty-name guard: a kit authored with no kit name is findable by "".
	RK29_SideKit FindKit(string kitName)
	{
		if (!m_aKits)
			return null;

		if (!m_mKitsByName)
		{
			m_mKitsByName = new map<string, RK29_SideKit>();
			foreach (RK29_SideKit c : m_aKits)
			{
				if (c && !m_mKitsByName.Contains(c.m_sKitName))
					m_mKitsByName.Set(c.m_sKitName, c);
			}
		}

		return m_mKitsByName.Get(kitName);
	}

	//------------------------------------------------------------------------------------------------
	array<RK29_SideKit> KitsAsPlayed()
	{
		array<RK29_SideKit> played = {};
		foreach (RK29_SideKit sideKit : m_aKits)
		{
			if (sideKit)
				played.InsertAll(sideKit.AsPlayed());
		}
		return played;
	}

	//------------------------------------------------------------------------------------------------
	//! The side's configured starting kit, "" when that side declared no role or has no kit of it.
	string DefaultKitName(string factionKey)
	{
		if (!m_aKits)
			return "";
		foreach (RK29_SideKit c : m_aKits)
		{
			if (!c || c.m_sSideFactionKey != factionKey || c.m_sSideDefaultRole == "")
				continue;
			if (RK29_KitTags.RoleOf(c) == c.m_sSideDefaultRole)
				return c.m_sKitName;
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	RK29_MagazineList FindMagazineList(string id)
	{
		foreach (RK29_MagazineList shared : m_aMagazineLists)
		{
			if (shared.m_sId == id)
				return shared;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	RK29_MagazineList SharedListOf(string groupId)
	{
		foreach (RK29_MagazineList shared : m_aMagazineLists)
		{
			if (shared.m_aGroups && shared.m_aGroups.Contains(groupId))
				return shared;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	void SpreadMagazines(string id, notnull array<string> outGroups)
	{
		RK29_MagazineList shared = FindMagazineList(id);
		if (!shared)
			outGroups.Insert(id);
		else if (shared.m_aGroups)
			outGroups.InsertAll(shared.m_aGroups);
	}

	//------------------------------------------------------------------------------------------------
	void SpreadAttachments(string id, notnull array<string> outGroups)
	{
		foreach (RK29_AttachmentSetList shared : m_aAttachmentSetLists)
		{
			if (shared.m_sId != id)
				continue;
			if (shared.m_aGroups)
				outGroups.InsertAll(shared.m_aGroups);
			return;
		}
		outGroups.Insert(id);
	}

	//------------------------------------------------------------------------------------------------
	RK29_AttachmentSet FindAttachmentSet(string id)
	{
		foreach (RK29_AttachmentSet held : m_aAttachmentSets)
		{
			if (held.m_sId == id)
				return held;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	array<string> MagazineGroupsOf(notnull RK29_SideKit sideKit, string gun)
	{
		if (!sideKit.m_mMagazineGroups)
			sideKit.m_mMagazineGroups = new map<string, ref array<string>>();
		if (sideKit.m_mMagazineGroups.Contains(gun))
			return sideKit.m_mMagazineGroups.Get(gun);

		array<string> named = {};
		if (sideKit.m_aSideMagazines)
		{
			string role = RK29_KitTags.RoleOf(sideKit);
			foreach (RK29_SideMagazines magazines : sideKit.m_aSideMagazines)
			{
				if (magazines)
					magazines.AddFor(this, role, gun, named);
			}
		}

		array<string> groups = {};
		foreach (string id : named)
		{
			SpreadMagazines(id, groups);
		}
		sideKit.m_mMagazineGroups.Set(gun, groups);
		return groups;
	}

	//------------------------------------------------------------------------------------------------
	RK29_MagazineGroup FindMagazineGroup(string id)
	{
		if (!m_mMagazineGroupIndex)
		{
			m_mMagazineGroupIndex = new map<string, RK29_MagazineGroup>();
			foreach (RK29_MagazineGroup held : m_aMagazineGroups)
			{
				if (!m_mMagazineGroupIndex.Contains(held.m_sId))
					m_mMagazineGroupIndex.Set(held.m_sId, held);
			}
		}

		return m_mMagazineGroupIndex.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	RK29_Magazine FindMagazine(string id)
	{
		if (!m_mMagazineIndex)
		{
			m_mMagazineIndex = new map<string, RK29_Magazine>();
			foreach (RK29_Magazine held : m_aMagazines)
			{
				if (!m_mMagazineIndex.Contains(held.m_sId))
					m_mMagazineIndex.Set(held.m_sId, held);
			}
		}

		return m_mMagazineIndex.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	RK29_AmmoRow FindAmmoRow(string id)
	{
		foreach (RK29_AmmoRow row : m_aAmmoRows)
		{
			if (row.m_sId == id)
				return row;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	RK29_ItemType FindItemType(string id)
	{
		if (id == "" || !m_aItemTypes)
			return null;

		if (!m_mItemTypeIndex)
		{
			m_mItemTypeIndex = new map<string, RK29_ItemType>();
			foreach (RK29_ItemType type : m_aItemTypes)
			{
				if (type && !m_mItemTypeIndex.Contains(type.m_sId))
					m_mItemTypeIndex.Set(type.m_sId, type);
			}
		}

		return m_mItemTypeIndex.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	RK29_TagDef FindTagDef(string id)
	{
		if (id == "" || !m_aTagDefs)
			return null;

		if (!m_mTagDefIndex)
		{
			m_mTagDefIndex = new map<string, RK29_TagDef>();
			foreach (RK29_TagDef def : m_aTagDefs)
			{
				if (def && !m_mTagDefIndex.Contains(def.m_sId))
					m_mTagDefIndex.Set(def.m_sId, def);
			}
		}

		return m_mTagDefIndex.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	//! The alias's own type, "" for an alias that is not there or states none.
	string ResolveAliasType(string alias)
	{
		RK29_ItemAlias a = FindAlias(alias);
		if (!a)
			return "";
		return a.m_sType;
	}

	//------------------------------------------------------------------------------------------------
	//! Authored m_bCargoOnly, or false for an alias that is not there.
	bool ResolveAliasCargoOnly(string alias)
	{
		RK29_ItemAlias a = FindAlias(alias);
		return a && a.m_bCargoOnly;
	}

	//------------------------------------------------------------------------------------------------
	RK29_ItemAlias FindAlias(string alias)
	{
		if (!m_aAliases)
			return null;

		if (!m_mAliasIndex)
		{
			m_mAliasIndex = new map<string, RK29_ItemAlias>();
			foreach (RK29_ItemAlias a : m_aAliases)
			{
				if (a && !m_mAliasIndex.Contains(a.m_sAlias))
					m_mAliasIndex.Set(a.m_sAlias, a);
			}
		}

		return m_mAliasIndex.Get(alias);
	}

	//------------------------------------------------------------------------------------------------
	//! Alias -> prefab for a faction, falling back to an entry that names no faction.
	//! Empty result = unresolved (caller logs).
	ResourceName ResolveAlias(string alias, string factionKey)
	{
		RK29_ItemAlias a = FindAlias(alias);
		if (!a || !a.m_aPerFaction)
			return ResourceName.Empty;

		// An exact faction entry wins wherever it sits; an entry naming no faction is the fallback,
		// so a third faction inherits everything that is genuinely the same.
		ResourceName factionless;
		foreach (RK29_ItemAliasEntry e : a.m_aPerFaction)
		{
			if (!e || e.m_sPrefab == ResourceName.Empty)
				continue;
			if (NamesFaction(e.m_aFactionKeys, factionKey))
				return e.m_sPrefab;
			if (IsFactionless(e.m_aFactionKeys) && factionless == ResourceName.Empty)
				factionless = e.m_sPrefab;
		}
		return factionless;
	}

	//------------------------------------------------------------------------------------------------
	//! Exact naming only - an empty list is the fallback, not a match; see IsFactionless.
	static bool NamesFaction(array<string> keys, string factionKey)
	{
		return keys && keys.Contains(factionKey);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsFactionless(array<string> keys)
	{
		return !keys || keys.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	RK29_GarmentDef FindGarmentDef(string id)
	{
		if (id == "" || !m_aGarments)
			return null;

		if (!m_mGarmentIndex)
		{
			m_mGarmentIndex = new map<string, RK29_GarmentDef>();
			foreach (RK29_GarmentDef def : m_aGarments)
			{
				if (def && !m_mGarmentIndex.Contains(def.m_sId))
					m_mGarmentIndex.Set(def.m_sId, def);
			}
		}

		return m_mGarmentIndex.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	RK29_WeaponDef FindWeaponDef(string id)
	{
		if (id == "" || !m_aWeaponDefs)
			return null;

		if (!m_mWeaponDefIndex)
		{
			m_mWeaponDefIndex = new map<string, RK29_WeaponDef>();
			foreach (RK29_WeaponDef def : m_aWeaponDefs)
			{
				if (def && !m_mWeaponDefIndex.Contains(def.m_sId))
					m_mWeaponDefIndex.Set(def.m_sId, def);
			}
		}

		return m_mWeaponDefIndex.Get(id);
	}

	//------------------------------------------------------------------------------------------------
	ResourceName WeaponPrefab(string id)
	{
		RK29_WeaponDef def = FindWeaponDef(id);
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
		RK29_WeaponDef def = FindWeaponDef(weaponId);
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
}
