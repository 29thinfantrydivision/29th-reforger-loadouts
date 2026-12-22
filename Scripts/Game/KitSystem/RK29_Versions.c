//------------------------------------------------------------------------------------------------
[BaseContainerProps(insertable: false)]
class RK29_GearDef
{
	[Attribute(desc: "What kind of gear this is beyond what it says of itself (a gun's type, an item's type, a magnified sight), names from RK29_Tags.conf, e.g. heavy_anti_tank - a script can take tagged gear away from a side and a role", category: "29th")]
	ref array<string> m_aTags;

	string m_sVersionOf;

	RK29_GearDef m_Main;    // the gear m_sVersionOf names, null for a main one

	string m_sVersionName;

	string m_sVersionHeading;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return "";
	}

	//------------------------------------------------------------------------------------------------
	string GearKind()
	{
		return "";
	}

	//------------------------------------------------------------------------------------------------
	ResourceName Prefab()
	{
		return ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	string AuthoredName()
	{
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Every tag this gear brings to a row in list `g`, null for a row in no list.
	void CollectTags(RK29_ResolvedGroup g, notnull array<string> outTags)
	{
		RK29_KitTags.AddAll(m_aTags, outTags);
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sId")]
class RK29_Version
{
	[Attribute(desc: "Id of the gear that is this version, e.g. m21_stripes - a weapon id in the weapon versions file, an attachment id in the attachment one, a garment id in the garment one", category: "29th")]
	string m_sId;

	[Attribute(desc: "This version's name in the pick, e.g. Sand Stripes. Empty = its usual picker label", category: "29th")]
	string m_sName;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), BaseContainerCustomTitleField("m_sMain")]
class RK29_VersionFamily
{
	[Attribute(desc: "Id of the gear the others are versions of, e.g. m21. The picker shows one row for all the versions a list offers, and the versions as a pick under the chosen one. A rule naming this id reaches every version; one naming a version reaches only that one", category: "29th")]
	string m_sMain;

	[Attribute(desc: "The main one's own name in the pick, e.g. Standard. Empty = its usual picker label", category: "29th")]
	string m_sMainName;

	[Attribute(desc: "Heading over the version pick, e.g. Color. Empty = Variant", category: "29th")]
	string m_sHeading;

	[Attribute(desc: "The other versions. The pick lists them in the list's own order, not this one. A version cannot have versions of its own", category: "29th")]
	ref array<ref RK29_Version> m_aVersions;

	//------------------------------------------------------------------------------------------------
	string Id()
	{
		return m_sMain;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_VersionCatalog : RK29_Catalog
{
	[Attribute(desc: "Version families of one kind of gear - guns in the weapon versions file, attachments in the attachment one, garments in the garment one", category: "29th")]
	ref array<ref RK29_VersionFamily> m_aFamilies;
}

//------------------------------------------------------------------------------------------------
class RK29_Versions
{
	protected static const string DEFAULT_HEADING = "Variant";

	//------------------------------------------------------------------------------------------------
	static RK29_GearDef FindGear(notnull RK29_KitSetup setup, string kind, string id)
	{
		switch (kind)
		{
			case "weapon":		return setup.m_Weapons.Find(id);
			case "attachment":	return setup.FindAttachmentDef(id);
			case "garment":		return setup.m_Garments.Find(id);
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	static void Stamp(notnull RK29_KitSetup setup)
	{
		StampKind(setup, setup.m_WeaponVersions.m_aAll, "weapon");
		StampKind(setup, setup.m_AttachmentVersions.m_aAll, "attachment");
		StampKind(setup, setup.m_GarmentVersions.m_aAll, "garment");
	}

	//------------------------------------------------------------------------------------------------
	protected static void StampKind(notnull RK29_KitSetup setup, array<ref RK29_VersionFamily> families,
		string kind)
	{
		if (!families)
			return;

		foreach (RK29_VersionFamily family : families)
		{
			if (!family || family.m_sMain == "")
				continue;

			RK29_GearDef main = FindGear(setup, kind, family.m_sMain);
			if (main && main.m_sVersionName == "" && main.m_sVersionHeading == "")
			{
				main.m_sVersionName = family.m_sMainName;
				main.m_sVersionHeading = family.m_sHeading;
			}

			if (!family.m_aVersions)
				continue;

			foreach (RK29_Version version : family.m_aVersions)
			{
				if (!version || version.m_sId == family.m_sMain)
					continue;

				RK29_GearDef def = FindGear(setup, kind, version.m_sId);
				if (!def || def.m_sVersionOf != "")
					continue;

				def.m_sVersionOf = family.m_sMain;
				def.m_Main = main;
				def.m_sVersionName = version.m_sName;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static string FamilyOf(notnull RK29_ResolvedEntry e)
	{
		RK29_GearDef def = e.m_Gear;
		if (!def)
			return "row:" + e.m_sId;

		if (def.m_sVersionOf != "")
			return def.GearKind() + ":" + def.m_sVersionOf;

		return def.GearKind() + ":" + def.Id();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsMain(notnull RK29_ResolvedEntry e)
	{
		RK29_GearDef def = e.m_Gear;
		return def && def.m_sVersionOf == "";
	}

	//------------------------------------------------------------------------------------------------
	static string NameOf(notnull RK29_ResolvedEntry e)
	{
		RK29_GearDef def = e.m_Gear;
		if (!def)
			return "";

		return def.m_sVersionName;
	}

	//------------------------------------------------------------------------------------------------
	static string HeadingOf(notnull RK29_ResolvedEntry e)
	{
		RK29_GearDef def = e.m_Gear;
		RK29_GearDef main = def;
		if (def && def.m_sVersionOf != "")
			main = def.m_Main;

		if (!main || main.m_sVersionHeading == "")
			return DEFAULT_HEADING;

		return main.m_sVersionHeading;
	}

	//------------------------------------------------------------------------------------------------
	//! The versions `g` offers of the gear `chosen` is one of, `chosen` itself included even blocked.
	static void VersionsIn(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry chosen,
		notnull array<RK29_ResolvedEntry> outVersions)
	{
		string family = FamilyOf(chosen);
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && (!e.m_bBlocked || e == chosen) && FamilyOf(e) == family)
				outVersions.Insert(e);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Leaves one row a family, at the place of its first: the one picked, else the main one, else
	//! any that is not blocked.
	static void Collapse(notnull array<RK29_ResolvedEntry> rows, RK29_ResolvedEntry current)
	{
		map<string, int> placed = new map<string, int>();
		array<RK29_ResolvedEntry> kept = {};
		foreach (RK29_ResolvedEntry e : rows)
		{
			string family = FamilyOf(e);
			int at;
			if (!placed.Find(family, at))
			{
				placed.Insert(family, kept.Count());
				kept.Insert(e);
				continue;
			}

			if (RowRank(e, current) > RowRank(kept[at], current))
				kept[at] = e;
		}

		rows.Copy(kept);
	}

	//------------------------------------------------------------------------------------------------
	protected static int RowRank(notnull RK29_ResolvedEntry e, RK29_ResolvedEntry current)
	{
		if (e == current)
			return 3;
		if (e.m_bBlocked)
			return 0;
		if (IsMain(e))
			return 2;
		return 1;
	}
}
