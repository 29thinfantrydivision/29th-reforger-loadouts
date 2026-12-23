//------------------------------------------------------------------------------------------------
//! One entry as a kit is offered it, overrides applied. m_Def is the shared catalog object and is never
//! changed; the numbers here are copies.
class RK29_ResolvedEntry
{
	//! No request, however it was built, gets more than this.
	static const int COUNT_HARD_CEILING = 100;

	//! A row without an m_iMax may take twice what it carries, and never less than COUNT_IMPLIED_FLOOR, or an
	//! extra that starts at zero could not be taken.
	protected static const int COUNT_IMPLIED_FACTOR = 2;

	protected static const int COUNT_IMPLIED_FLOOR = 4;

	string m_sId;
	bool m_bDefault;
	ref RK29_ChoiceEntryBase m_Def;
	ResourceName m_sPrefab;
	RK29_GearDef m_Gear;                // null for a row that names no catalog gear
	RK29_AttachmentDef m_Attachment;    // m_Gear, when that is an attachment
	int m_iMin;
	int m_iDefault;
	//! -1 = not stated, see Ceiling().
	int m_iMax = -1;
	int m_iCost = 1;

	//! The garment type or added list this entry came from, "" for the group's own (TargetReaches).
	string m_sFromGroup;

	//! A blocked entry stays on screen, greyed. m_sBlockedGroup says what is in the way, "" when it is the
	//! gun itself, such as a welded-on M203.
	bool m_bBlocked;
	bool m_bBlockedMissing;   // true = it needs something absent; false = something present is in the way
	string m_sBlockedGroup;
	string m_sBlockedEntry;
	//! true = an exclusion or gear rule says so, false = the prefabs cannot go together.
	bool m_bByRule;
	int m_iBlockedMoreThan;   // how many of the culprit it takes, 0 = one is enough

	//! The exclusions taking this entry can fire, null for none. Filled whether or not one fires, so that the
	//! player is warned before the click.
	ref array<ref RK29_Exclusion> m_aExcludes;

	//------------------------------------------------------------------------------------------------
	static RK29_ResolvedEntry Make(notnull RK29_ChoiceEntryBase def, notnull RK29_KitSetup setup, string factionKey)
	{
		RK29_ResolvedEntry e = new RK29_ResolvedEntry();
		e.m_sId = def.Id();
		e.m_Def = def;
		e.m_Gear = def.Gear(setup);
		e.m_Attachment = RK29_AttachmentDef.Cast(e.m_Gear);
		e.m_sPrefab = def.PrefabFor(setup, factionKey);

		RK29_SlotGarment worn = RK29_SlotGarment.Cast(def);
		if (worn)
			e.m_sFromGroup = worn.m_sFromType;

		RK29_EntryItem item = RK29_EntryItem.Cast(def);
		if (item)
		{
			e.m_iMin = item.m_iMin;
			e.m_iDefault = item.m_iDefault;
			e.m_iMax = item.m_iMax;
			e.m_iCost = Math.MaxInt(item.m_iCost, 1);
		}
		return e;
	}

	//------------------------------------------------------------------------------------------------
	void AddExclusion(notnull RK29_Exclusion exclusion)
	{
		if (!m_aExcludes)
			m_aExcludes = {};
		if (!m_aExcludes.Contains(exclusion))
			m_aExcludes.Insert(exclusion);
	}

	//------------------------------------------------------------------------------------------------
	int Floor()
	{
		if (m_iMin < 0)
			return 0;
		return m_iMin;
	}

	//------------------------------------------------------------------------------------------------
	//! An m_iMax wins, else one is implied; COUNT_HARD_CEILING caps both. The menu's steppers and the server
	//! both ask this, so they cannot disagree.
	int Ceiling()
	{
		int ceiling = m_iMax;
		if (ceiling < 0)
		{
			int carried = m_iDefault;
			if (m_iMin > carried)
				carried = m_iMin;

			ceiling = carried * COUNT_IMPLIED_FACTOR;
			if (ceiling < COUNT_IMPLIED_FLOOR)
				ceiling = COUNT_IMPLIED_FLOOR;
		}

		if (ceiling > COUNT_HARD_CEILING)
			ceiling = COUNT_HARD_CEILING;

		return ceiling;
	}

	//------------------------------------------------------------------------------------------------
	void BlockWorn(notnull RK29_ResolvedGroup source, RK29_ResolvedEntry culprit)
	{
		m_bBlocked = true;
		m_bBlockedMissing = false;
		m_sBlockedGroup = source.m_sId;
		m_sBlockedEntry = "";
		if (culprit)
			m_sBlockedEntry = culprit.m_sId;
		m_bByRule = false;
	}

	//------------------------------------------------------------------------------------------------
	ResourceName Mount()
	{
		if (!m_Attachment)
			return ResourceName.Empty;
		return m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	//! A cached array: read it, never write it.
	array<string> MountTypes()
	{
		return RK29_GunFacts.AttachTypesOf(Mount());
	}

	//------------------------------------------------------------------------------------------------
	bool IsDonorOnly()
	{
		return m_Def && m_Def.m_bDonorOnly;
	}

	//------------------------------------------------------------------------------------------------
	RK29_EBadge Badge()
	{
		RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(m_Def);
		if (!gun)
			return RK29_EBadge.NONE;
		return gun.m_eBadge;
	}

	//------------------------------------------------------------------------------------------------
	string Description()
	{
		RK29_EntrySpecialty specialty = RK29_EntrySpecialty.Cast(m_Def);
		if (!specialty)
			return "";
		return specialty.m_Kit.m_Specialty.m_sDescription;
	}

	//------------------------------------------------------------------------------------------------
	bool IsPinned()
	{
		return m_iMin == m_iMax && m_iMax > 0;
	}

	//------------------------------------------------------------------------------------------------
	ResourceName Picture()
	{
		RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(m_Def);
		if (gearSet)
			return gearSet.m_sIconPrefab;
		return m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	//! An item goes by what it issues before the row's own words, which for ammunition say only "ball".
	string Label()
	{
		bool isItem = RK29_EntryItem.Cast(m_Def) != null;
		string written;
		if (m_Def)
			written = m_Def.m_sDisplayName;
		if (written != "" && !isItem)
			return written;

		if (m_Gear && m_Gear.AuthoredName() != "")
			return m_Gear.AuthoredName();

		if (Picture() != ResourceName.Empty)
		{
			string itemName = RK29_ItemNames.Get(Picture());
			if (itemName != "")
				return itemName;
		}

		if (written != "")
			return written;
		return m_sId;
	}
}

//------------------------------------------------------------------------------------------------
class RK29_ContentsResult
{
	ref RK29_ResolvedGroup m_Group;
	ref array<string> m_aNotFound = {};
	ref array<string> m_aFaults = {};
	int m_iAdded;
	bool m_bShed;
}
