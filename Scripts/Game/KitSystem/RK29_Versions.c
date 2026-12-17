//------------------------------------------------------------------------------------------------
[BaseContainerProps(insertable: false)]
class RK29_GearDef
{
	[Attribute(desc: "Id of the gear this is another version of, e.g. a colour of it - a weapon id, an attachment id or a garment id, the same kind as this. The picker shows one row for all versions offered in a list, and the versions as a pick under the chosen one. EMPTY = not a version of anything", category: "29th")]
	string m_sVersionOf;

	[Attribute(desc: "This version's name in that pick, e.g. Tan. Empty = its usual picker label", category: "29th")]
	string m_sVersionName;

	[Attribute(desc: "Heading over the version pick, set on the one the others are versions of, e.g. Colour. Empty = Version", category: "29th")]
	string m_sVersionHeading;

	[Attribute(desc: "What kind of gear this is beyond what it says of itself (a gun's type, an item's type, a magnified sight), names from RK29_Tags.conf, e.g. heavy_anti_tank - a script can take tagged gear away from a side and a role", category: "29th")]
	ref array<string> m_aTags;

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
	string GearPlace()
	{
		return string.Format("%1 '%2'", GearKind(), GearId());
	}

	//------------------------------------------------------------------------------------------------
	string AuthoredName()
	{
		return "";
	}
}

//------------------------------------------------------------------------------------------------
class RK29_Versions
{
	protected static const string DEFAULT_HEADING = "Version";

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
