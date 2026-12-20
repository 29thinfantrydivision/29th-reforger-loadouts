//------------------------------------------------------------------------------------------------
//! Customization config (Configs/KitSystem/RK29_KitSetup.conf + Rosters/ + Catalogs/).
//! A class row here is what makes a kit exist. A matching m_sLoadoutName in GM29_Kits.conf gives
//! it a deploy-menu row too; without one it is a picker-only kit. No class row = no kit.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! One ammo type a weapon can field. The alias is the name blocks use ("belt", "mag"); how it
//! resolves is the weapon's business.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sAlias")]
class RK29_WeaponAmmoDef
{
	[Attribute(desc: "Name blocks refer to this ammo by, within this weapon", category: "29th")]
	string m_sAlias;

	[Attribute(desc: "Magazine variant from RK29_Magazines.conf, resolved through this weapon's magazine well. Empty and no prefab = the weapon's default magazine", category: "29th")]
	string m_sVariant;

	[Attribute(desc: "Literal prefab. Wins over the variant - use for ammo that is not a magazine", params: "et", category: "29th")]
	ResourceName m_sPrefab;
}

[BaseContainerProps(), RK29_FactionPrefabTitle()]
class RK29_WeaponFactionPrefab
{
	[Attribute(desc: "Factions that field this prefab under the id, e.g. US. A LIST so factions sharing a gun state it once. Exact match only - a faction no entry names gets the weapon's own m_sPrefab, and a faction named twice gets the first", category: "29th")]
	ref array<string> m_aFactionKeys;

	[Attribute(desc: "Prefab for those factions", params: "et", category: "29th")]
	ResourceName m_sPrefab;
}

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
//! gear belongs to the class fielding it, since shared rifles would otherwise fight over dress.
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_WeaponDef : RK29_GearDef
{
	[Attribute(desc: "Id options refer to, e.g. \"m249\"", category: "29th")]
	string m_sId;

	[Attribute("0", uiwidget: UIWidgets.ComboBox, desc: "What kind of gun this is. Required: guns are listed by type, then by name, with badge guns and donor guns after the rest", enums: ParamEnumArray.FromEnum(RK29_EGunType), category: "29th")]
	RK29_EGunType m_eType;

	[Attribute(desc: "Weapon prefab. Leave empty and use m_aPerFaction when each faction fields a different weapon under this id", params: "et", category: "29th")]
	ResourceName m_sPrefab;

	[Attribute(desc: "Per-faction prefabs, for an id the sides field differently (sidearm)", category: "29th")]
	ref array<ref RK29_WeaponFactionPrefab> m_aPerFaction;

	[Attribute(desc: "Ammo types this weapon can field", category: "29th")]
	ref array<ref RK29_WeaponAmmoDef> m_aAmmo;

	[Attribute("magazines", desc: "What kind of item THIS GUN'S ammunition is, a name from RK29_ItemTypes.conf", category: "29th")]
	string m_sAmmoType;

	[Attribute(desc: "Colour of the magazine sets this gun prefers, an m_sColour from RK29_Magazines.conf, e.g. coyote to match its furniture. EMPTY = the plain sets only", category: "29th")]
	string m_sMagazineColour;

	// Typed to RK29_AmmoGroup on purpose: a weapon group or attachment point here would deserialize
	// happily and then offer the gun no magazines.
	[Attribute(desc: "This weapon's ammo choices, inline - ammo is intrinsic to the gun, so it lives here rather than in a catalog. Entry counts are the line-standard defaults; classes deviate through overrides. Empty group id = \"<weaponId>_ammo\", the name overrides address it by", category: "29th")]
	ref RK29_AmmoGroup m_AmmoGroup;

	[Attribute(desc: "Leave EMPTY for the standard loading steps (loaded-magazine picker, delete-and-spawn into the well). Set only for a gun those steps get wrong - a tube shotgun - to hand its loading to that loader class", category: "29th")]
	ref RK29_WeaponLoader m_Loader;

	[Attribute(desc: "SHARED ammunition lists this weapon is fed from, by id. Never attachment lists: what a gun is offered to fit comes from the kit's weapon slot (m_aAttachments), and a rule in RK29_FitRules.conf keeps a part off a gun it does not belong on", category: "29th")]
	ref array<string> m_aGroups;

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
//! One class in a side's roster. A class row states no doctrine: optics come from the
//! m_bIsOpticsPoint groups its weapons offer, override from the composition's m_aOverrides, and the
//! magnified exemption from the attachment group.
[BaseContainerProps(), SCR_BaseContainerCustomTitleFields({"m_sDisplayName", "m_sKitName"}, "%1 - %2")]
class RK29_ClassSetup
{
	[Attribute(desc: "This kit's permanent id: saved kits are stored under it, so do not change it - change m_sDisplayName instead. Matching m_sLoadoutName in GM29_Kits.conf gives it a deploy-menu row of its own; with no match it is a picker-only kit - offered in the kit menu, spawned through the Current Kit row", category: "29th")]
	string m_sKitName;

	[Attribute(desc: "The name players read, everywhere", category: "29th")]
	string m_sDisplayName;

	[Attribute(desc: "This kit's composition. Left empty, the kit is not built", params: "conf class=RK29_KitComposition", category: "29th")]
	ResourceName m_sComposition;

	//! Everything below is stamped at load from the owning side config - a class row names neither
	//! its faction nor its body.
	string m_sSideFactionKey;

	ResourceName m_sSideBodyPrefab;

	string m_sSideDefaultKit;

	ref array<ref RK29_OverrideStep> m_aSideOverrides;

	//------------------------------------------------------------------------------------------------
	//! A method rather than a plain field read, so a per-class body override can come back in one
	//! place if a body ever differs in something config cannot dress (an extra weapon slot).
	ResourceName BodyPrefab()
	{
		return m_sSideBodyPrefab;
	}
}

//------------------------------------------------------------------------------------------------
//! One faction's classes - Configs/KitSystem/Rosters/RK29_Roster_*.conf
[BaseContainerProps(configRoot: true)]
class RK29_SideSetup
{
	[Attribute(desc: "Faction key this file covers, e.g. US", category: "29th")]
	string m_sFactionKey;

	[Attribute(desc: "Body every class on this side spawns as. Faction identity - affiliation, voices, identity - lives here and config cannot dress it, which is the one thing that genuinely needs a prefab per side", params: "et", category: "29th")]
	ResourceName m_sBodyPrefab;

	[Attribute(desc: "Kit a player of this side gets before they have ever picked one - what Current Kit spawns on a first deploy. Must be a kit name from m_aClasses. Ignored when it names no class of this side (Current Kit then starts on the side's first class)", category: "29th")]
	string m_sDefaultKitName;

	[Attribute(desc: "Overrides EVERY kit of this side takes, unless the kit names one in its m_aSideOptOuts. They come before the role and the kit, so where one of those says something different about the same target, it wins. One that changes a worn slot reaches a kit's own list on that slot too", category: "29th")]
	ref array<ref RK29_OverrideStep> m_aOverrides;

	[Attribute(desc: "This side's classes", category: "29th")]
	ref array<ref RK29_ClassSetup> m_aClasses;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_KitSetup
{
	[Attribute("0", desc: "Phase assumed when the 29th Round Timer is NOT loaded: 1 = preround (briefing HUD shown, a live re-kit heals and goes unannounced), 0 = live (no HUD, every live re-kit skips the heal and is announced to the whole server)", category: "29th")]
	bool m_bNoTimerOpen;

	[Attribute("0", desc: "1 = print the per-item apply trace (every strip, container weighing and placement). Debugging aid - leave off on a live server, a briefing would print thousands of lines", category: "29th")]
	bool m_bVerboseLogging;

	[Attribute(desc: "Per-side class configs (Rosters folder)", params: "conf", category: "29th")]
	ref array<ResourceName> m_aSideConfigs;

	[Attribute(desc: "Item type catalogs (Catalogs folder)", params: "conf class=RK29_ItemTypeCatalog", category: "29th")]
	ref array<ResourceName> m_aItemTypeConfigs;

	[Attribute(desc: "Item alias catalogs (Catalogs folder)", params: "conf class=RK29_ItemAliasCatalog", category: "29th")]
	ref array<ResourceName> m_aAliasConfigs;

	[Attribute(desc: "Magazine set catalogs (Catalogs folder)", params: "conf class=RK29_MagazineSetCatalog", category: "29th")]
	ref array<ResourceName> m_aMagSetConfigs;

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

	[Attribute(desc: "Fit rule catalogs (Catalogs folder): which attachments a gun may take beyond what it can physically seat", params: "conf class=RK29_FitRuleCatalog", category: "29th")]
	ref array<ResourceName> m_aFitRuleConfigs;

	[Attribute(desc: "Choice group ids in the order the menu shows them, top to bottom. \"guns\" stands for the gun tiles: what is named before it sits above them. A group that is not named here sits right under the guns, in the order its kit lists it", category: "29th")]
	ref array<string> m_aSectionOrder;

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

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aMagSetConfigs", category: "29th")]
	ref array<ref RK29_MagazineSet> m_aMagazineSets;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aMagSetConfigs", category: "29th")]
	ref array<ref RK29_AmmoTags> m_aAmmoTags;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aSideConfigs", category: "29th")]
	ref array<ref RK29_ClassSetup> m_aClasses;

	[Attribute(uiwidget: UIWidgets.None, desc: "RUNTIME ONLY - merged at boot from m_aChoiceConfigs", category: "29th")]
	ref array<ref RK29_ChoiceGroup> m_aChoiceGroups;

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
	ref array<ref RK29_FitRule> m_aFitRules;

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
	protected ref map<string, RK29_ClassSetup> m_mClassIndex;
	protected ref map<string, RK29_ItemType> m_mItemTypeIndex;
	protected ref map<string, RK29_ItemAlias> m_mAliasIndex;
	protected ref map<string, RK29_WeaponDef> m_mWeaponDefIndex;
	protected ref map<string, string> m_mMagazineColourIndex;
	protected ref map<string, RK29_TagDef> m_mTagDefIndex;
	protected ref map<string, RK29_AmmoTags> m_mAmmoTagsIndex;
	protected ref RK29_FitRuleIndex m_FitRules;

	//------------------------------------------------------------------------------------------------
	RK29_FitRuleIndex FitRules()
	{
		if (!m_FitRules)
			m_FitRules = new RK29_FitRuleIndex(this);
		return m_FitRules;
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
				string key = RK29_KitCompose.PrefabKey(def.m_sPrefab);
				if (!m_mAttachmentByPrefab.Contains(key))
					m_mAttachmentByPrefab.Set(key, def);
			}
		}

		return m_mAttachmentByPrefab.Get(RK29_KitCompose.PrefabKey(prefab));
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
	//! No empty-name guard: a class authored with no kit name is findable by "".
	RK29_ClassSetup FindClass(string kitName)
	{
		if (!m_aClasses)
			return null;

		if (!m_mClassIndex)
		{
			m_mClassIndex = new map<string, RK29_ClassSetup>();
			foreach (RK29_ClassSetup c : m_aClasses)
			{
				if (c && !m_mClassIndex.Contains(c.m_sKitName))
					m_mClassIndex.Set(c.m_sKitName, c);
			}
		}

		return m_mClassIndex.Get(kitName);
	}

	//------------------------------------------------------------------------------------------------
	//! The side's configured starting kit, "" when that side never declared one.
	string DefaultKitName(string factionKey)
	{
		if (!m_aClasses)
			return "";
		foreach (RK29_ClassSetup c : m_aClasses)
		{
			if (c && c.m_sSideFactionKey == factionKey && c.m_sSideDefaultKit != "")
				return c.m_sSideDefaultKit;
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Variant prefab for the given wells, empty when absent; faction rule as ResolveAlias.
	ResourceName FindMagVariant(notnull array<string> wells, string variantName,
		string factionKey, ResourceName weapon)
	{
		ResourceName colouredOwn;
		ResourceName colouredFactionless;
		string colour = MagazineColourOf(weapon);
		if (colour != "")
			colouredOwn = FindMagVariantIn(wells, variantName, factionKey, colour, colouredFactionless);
		if (colouredOwn != ResourceName.Empty)
			return colouredOwn;

		ResourceName plainFactionless;
		ResourceName plainOwn = FindMagVariantIn(wells, variantName, factionKey, "", plainFactionless);
		if (plainOwn != ResourceName.Empty)
			return plainOwn;
		if (colouredFactionless != ResourceName.Empty)
			return colouredFactionless;
		return plainFactionless;
	}

	//------------------------------------------------------------------------------------------------
	protected ResourceName FindMagVariantIn(notnull array<string> wells, string variantName,
		string factionKey, string colour, out ResourceName factionless)
	{
		factionless = ResourceName.Empty;
		if (!m_aMagazineSets)
			return ResourceName.Empty;

		foreach (RK29_MagazineSet magSet : m_aMagazineSets)
		{
			if (!magSet || !magSet.m_aVariants || magSet.m_sColour != colour
				|| !wells.Contains(magSet.m_sMagazineWell))
				continue;
			foreach (RK29_MagVariant v : magSet.m_aVariants)
			{
				if (!v || v.m_sName != variantName || v.m_sPrefab == ResourceName.Empty)
					continue;
				if (NamesFaction(v.m_aFactionKeys, factionKey))
					return v.m_sPrefab;
				if (IsFactionless(v.m_aFactionKeys) && factionless == ResourceName.Empty)
					factionless = v.m_sPrefab;
			}
		}
		return ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	string MagazineColourOf(ResourceName weapon)
	{
		if (weapon == ResourceName.Empty || !m_aWeaponDefs)
			return "";

		if (!m_mMagazineColourIndex)
		{
			m_mMagazineColourIndex = new map<string, string>();
			foreach (RK29_WeaponDef def : m_aWeaponDefs)
			{
				if (!def)
					continue;
				if (def.m_sPrefab != ResourceName.Empty && !m_mMagazineColourIndex.Contains(def.m_sPrefab))
					m_mMagazineColourIndex.Set(def.m_sPrefab, def.m_sMagazineColour);
				if (!def.m_aPerFaction)
					continue;
				foreach (RK29_WeaponFactionPrefab pf : def.m_aPerFaction)
				{
					if (pf && pf.m_sPrefab != ResourceName.Empty
						&& !m_mMagazineColourIndex.Contains(pf.m_sPrefab))
						m_mMagazineColourIndex.Set(pf.m_sPrefab, def.m_sMagazineColour);
				}
			}
		}

		return m_mMagazineColourIndex.Get(weapon);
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
	array<string> FindAmmoTags(string name)
	{
		if (name == "" || !m_aAmmoTags)
			return null;

		if (!m_mAmmoTagsIndex)
		{
			m_mAmmoTagsIndex = new map<string, RK29_AmmoTags>();
			foreach (RK29_AmmoTags entry : m_aAmmoTags)
			{
				if (entry && !m_mAmmoTagsIndex.Contains(entry.m_sName))
					m_mAmmoTagsIndex.Set(entry.m_sName, entry);
			}
		}

		RK29_AmmoTags found = m_mAmmoTagsIndex.Get(name);
		if (!found)
			return null;

		return found.m_aTags;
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
}
