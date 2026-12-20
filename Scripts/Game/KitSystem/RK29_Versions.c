//------------------------------------------------------------------------------------------------
[BaseContainerProps(insertable: false)]
class RK29_GearDef
{
	[Attribute(desc: "What kind of gear this is beyond what it says of itself (a gun's type, an item's type, a magnified sight), names from RK29_Tags.conf, e.g. heavy_anti_tank - a script can take tagged gear away from a side and a role", category: "29th")]
	ref array<string> m_aTags;

	string m_sVersionOf;

	string m_sVersionName;

	string m_sVersionHeading;

	//------------------------------------------------------------------------------------------------
	string GearId()
	{
		return "";
	}

	//------------------------------------------------------------------------------------------------
	string GearKind()
	{
		return "";
	}

	//------------------------------------------------------------------------------------------------
	RK29_GearDef FindOfKind(notnull RK29_KitSetup setup, string id)
	{
		return null;
	}

	//------------------------------------------------------------------------------------------------
	string AuthoredName()
	{
		return "";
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

	[Attribute(desc: "Heading over the version pick, e.g. Colour. Empty = Variant", category: "29th")]
	string m_sHeading;

	[Attribute(desc: "The other versions. The pick lists them in the list's own order, not this one. A version cannot have versions of its own", category: "29th")]
	ref array<ref RK29_Version> m_aVersions;
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class RK29_VersionCatalog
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
			case "weapon":		return setup.FindWeaponDef(id);
			case "attachment":	return setup.FindAttachmentDef(id);
			case "garment":		return setup.FindGarmentDef(id);
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	static void Stamp(notnull RK29_KitSetup setup)
	{
		StampKind(setup, setup.m_aWeaponVersions, "weapon");
		StampKind(setup, setup.m_aAttachmentVersions, "attachment");
		StampKind(setup, setup.m_aGarmentVersions, "garment");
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
				def.m_sVersionName = version.m_sName;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static RK29_GearDef DefOf(RK29_KitSetup setup, notnull RK29_ResolvedEntry e)
	{
		if (!setup)
			return null;

		RK29_EntryWeapon weapon = RK29_EntryWeapon.Cast(e.m_Def);
		if (weapon)
			return setup.FindWeaponDef(weapon.m_sWeapon);

		if (RK29_EntryAttachment.Cast(e.m_Def))
			return RK29_KitResolve.AttachmentDefOf(setup, e);

		RK29_EntryGarment garment = RK29_EntryGarment.Cast(e.m_Def);
		if (garment)
			return setup.FindGarmentDef(garment.m_sGarment);

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_GearDef MainOf(notnull RK29_KitSetup setup, notnull RK29_GearDef def)
	{
		if (def.m_sVersionOf == "")
			return def;

		return def.FindOfKind(setup, def.m_sVersionOf);
	}

	//------------------------------------------------------------------------------------------------
	static string FamilyOf(RK29_KitSetup setup, notnull RK29_ResolvedEntry e)
	{
		RK29_GearDef def = DefOf(setup, e);
		if (!def)
			return "row:" + e.m_sId;

		if (def.m_sVersionOf != "")
			return def.GearKind() + ":" + def.m_sVersionOf;

		return def.GearKind() + ":" + def.GearId();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsMain(RK29_KitSetup setup, notnull RK29_ResolvedEntry e)
	{
		RK29_GearDef def = DefOf(setup, e);
		return def && def.m_sVersionOf == "";
	}

	//------------------------------------------------------------------------------------------------
	static string NameOf(RK29_KitSetup setup, notnull RK29_ResolvedEntry e)
	{
		RK29_GearDef def = DefOf(setup, e);
		if (!def)
			return "";

		return def.m_sVersionName;
	}

	//------------------------------------------------------------------------------------------------
	static string HeadingOf(RK29_KitSetup setup, notnull RK29_ResolvedEntry e)
	{
		RK29_GearDef def = DefOf(setup, e);
		RK29_GearDef main;
		if (def)
			main = MainOf(setup, def);

		if (!main || main.m_sVersionHeading == "")
			return DEFAULT_HEADING;

		return main.m_sVersionHeading;
	}
}
