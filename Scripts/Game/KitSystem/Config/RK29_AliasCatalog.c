//------------------------------------------------------------------------------------------------
//! Item alias catalog - Configs/KitSystem/Catalogs/RK29_Aliases.conf. One name per item, resolved
//! per faction, so a shared block or entry dresses both sides from a single row.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! "Prefab.et - US, UK" for any entry carrying m_aFactionKeys + m_sPrefab. Vanilla's
//! SCR_BaseContainerCustomTitleFields reads only strings and ResourceNames and prints an array as "x".
class RK29_FactionPrefabTitle : BaseContainerCustomTitle
{
	//------------------------------------------------------------------------------------------------
	override bool _WB_GetCustomTitle(BaseContainer source, out string title)
	{
		array<string> keys = {};
		source.Get("m_aFactionKeys", keys);
		string factions = "(any)";
		if (!keys.IsEmpty())
			factions = SCR_StringHelper.Join(", ", keys);

		ResourceName prefab;
		source.Get("m_sPrefab", prefab);
		title = FilePath.StripPath(prefab) + " - " + factions;
		return true;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), RK29_FactionPrefabTitle()]
class RK29_ItemAliasEntry
{
	[Attribute(desc: "Factions this prefab is for, e.g. US. A LIST so factions that share an item state it once. EMPTY = every faction, used only where that faction states nothing of its own - so a third faction inherits the generic compass and needs an entry only for what actually differs. An exact match always wins, wherever it sits in the list; a faction named by two entries gets the first", category: "29th")]
	ref array<string> m_aFactionKeys;

	[Attribute(desc: "Prefab for those factions, or for every faction when the list above is empty", params: "et", category: "29th")]
	ResourceName m_sPrefab;
}

[BaseContainerProps(), BaseContainerCustomTitleField("m_sAlias")]
class RK29_ItemAlias
{
	[Attribute(desc: "Name blocks refer to, e.g. bandage", category: "29th")]
	string m_sAlias;

	[Attribute(desc: "Per-faction prefabs. An alias with nothing for this kit's faction does not resolve, which the caller logs as a config error", category: "29th")]
	ref array<ref RK29_ItemAliasEntry> m_aPerFaction;

	[Attribute(desc: "What kind of item this is, a name from RK29_ItemTypes.conf - it decides where the item goes and what gives way when the kit does not fit. Required for anything carried; a hat or a jacket needs none", category: "29th")]
	string m_sType;

	[Attribute("0", desc: "Cargo only: never seated on a named mount such as a vest's FlashlightSlot, whatever the engine's type test says. For an item whose prefab claims a mount type it does not belong to - the Wirecutters mod types its cutters FLASHLIGHT, so every vest strap takes them and shows them. Dragging in game never picks the mount, which is why only the kit showed it", category: "29th")]
	bool m_bCargoOnly;

	[Attribute(desc: "What kind of gear this is beyond its type, names from RK29_Tags.conf, e.g. heavy_anti_tank - a script can take tagged gear away from a side and a role. Its item type is a tag already", category: "29th")]
	ref array<string> m_aTags;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sAlias;
	}

	//------------------------------------------------------------------------------------------------
	//! An entry naming the faction wins wherever it sits. One naming no faction is the fallback, so a
	//! third faction inherits everything that is the same.
	ResourceName PrefabFor(string factionKey)
	{
		if (!m_aPerFaction)
			return ResourceName.Empty;

		ResourceName fallback;
		foreach (RK29_ItemAliasEntry entry : m_aPerFaction)
		{
			if (!entry || entry.m_sPrefab == ResourceName.Empty)
				continue;

			bool forAll = !entry.m_aFactionKeys || entry.m_aFactionKeys.IsEmpty();
			if (!forAll && entry.m_aFactionKeys.Contains(factionKey))
				return entry.m_sPrefab;
			if (forAll && fallback == ResourceName.Empty)
				fallback = entry.m_sPrefab;
		}
		return fallback;
	}
}

[BaseContainerProps(configRoot: true)]
class RK29_ItemAliasCatalog : RK29_Catalog
{
	[Attribute(desc: "Aliases", category: "29th")]
	ref array<ref RK29_ItemAlias> m_aAliases;

	//------------------------------------------------------------------------------------------------
	override void MergeInto(notnull RK29_KitSetup setup, ResourceName source)
	{
		setup.m_Aliases.AddAll(m_aAliases);
	}
}
