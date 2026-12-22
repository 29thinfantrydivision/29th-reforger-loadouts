//------------------------------------------------------------------------------------------------
//! Post-override view of one entry. m_Def is the catalog object and is never mutated - the
//! numbers overrides adjust live here as copies.
class RK29_ResolvedEntry
{
	//! No request, however built, turns into an absurd number of entities, whatever the config forgot.
	static const int COUNT_HARD_CEILING = 100;

	//! A row that states no m_iMax takes twice what it carries, the ratio the config uses itself...
	protected static const int COUNT_IMPLIED_FACTOR = 2;

	//! ...and never less than this, or an optional extra that starts at zero could not be taken.
	protected static const int COUNT_IMPLIED_FLOOR = 4;

	string m_sId;
	bool m_bDefault;
	ref RK29_ChoiceEntryBase m_Def;
	ResourceName m_sPrefab;             // what it issues to this side, empty where nothing states it
	RK29_GearDef m_Gear;                // the catalog gear it hands out, null for a row that names none
	RK29_AttachmentDef m_Attachment;    // the same when that is an attachment, else null
	int m_iMin;
	int m_iDefault;
	//! -1 = uncapped. Only ITEM entries copy a cap.
	int m_iMax = -1;
	int m_iCost = 1;

	//! The garment type or catalog list this entry came from; empty for the group's own. An exclusion
	//! naming that type or list reaches only these - RK29_OfferPath.TargetReaches.
	string m_sFromGroup;

	//! Set by EnforceAttachmentLegality: the entry stays in the offer and on screen, marked rather
	//! than removed. Stored as who, not as a sentence - the menu writes the wording. Empty
	//! m_sBlockedGroup means the weapon itself is the reason (a welded-on M203), so there is no
	//! row to point at.
	bool m_bBlocked;
	bool m_bBlockedMissing;   // true = it needs something absent; false = something present is in the way
	string m_sBlockedGroup;
	string m_sBlockedEntry;
	//! true = an exclusion or gear rule says so, false = the prefabs cannot go together.
	bool m_bByRule;
	int m_iBlockedMoreThan;   // how many of the culprit it takes, 0 = one is enough

	//! The exclusions taking this entry can fire, null when none. Filled whether or not one
	//! is firing - the player must see the consequence before the click, so it cannot be
	//! derived from what is already blocked.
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
	//! The count an entry cannot be stepped below - a negative authored minimum means none.
	int Floor()
	{
		if (m_iMin < 0)
			return 0;
		return m_iMin;
	}

	//------------------------------------------------------------------------------------------------
	//! Three rules in order: an authored m_iMax wins; an entry authoring none gets one implied from
	//! what it carries; the hard ceiling caps both. the one funnel every count passes through - the
	//! menu's steppers and the server's resolve both read it, so the two cannot disagree.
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
	//! What the row puts on a gun, empty for anything but an attachment.
	ResourceName Mount()
	{
		if (!m_Attachment)
			return ResourceName.Empty;
		return m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	//! The mounts it fits, none for anything but an attachment. A cached array: read it, never write it.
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
	//! One legal count only, so it is stated rather than asked.
	bool IsPinned()
	{
		return m_iMin == m_iMax && m_iMax > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! What it is pictured by. A gear set issues nothing itself and borrows a look.
	ResourceName Picture()
	{
		RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(m_Def);
		if (gearSet)
			return gearSet.m_sIconPrefab;
		return m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	//! The name players read. An item is named by what it issues before the row's own words, which
	//! for ammunition say only "ball"; everything else puts the row's words first.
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
