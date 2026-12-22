//------------------------------------------------------------------------------------------------
//! Runtime shadow of the authored group class; nothing authors this. ITEM must stay the zero value
//! - the synthesized "<id>_loaded" selector has no authored group behind it and its rows are item
//! entries.
enum RK29_EGroupType
{
	ITEM = 0,
	WEAPON = 1,
	ATTACHMENT = 2,
	CLOTHING = 3,
	GARMENT_ATTACHMENT = 4,
	FACE_PAINT = 5,
	//! A gear set pick, or the variant pick under one (m_sOwnerGearSet set). Issues nothing itself:
	//! the set's own item groups do, as ITEM groups stamped with m_sOwnerGearSet.
	GEAR_SET = 6,
	SPECIALTY = 7,
}

//------------------------------------------------------------------------------------------------
//! Post-override view of one group as offered to one kit. Deliberately does not split the way the
//! authored classes do: picker, wire, apply pass and validator all walk a mixed array of these, and
//! carrying every field is what keeps those loops flat.
class RK29_ResolvedGroup
{
	string m_sId;
	string m_sDisplayName;

	//! What the config declared. Copied in ResolveGroup and never derived again - sniffing whichever
	//! entries survived filtering let a group answer to two kinds at once.
	RK29_EGroupType m_eGroupType;

	RK29_EChoiceKind m_eKind;
	int m_iBudget;
	int m_iBudgetMin;        // BUDGETED: spend the kit must reach to be issued, 0 = no floor. Never above m_iBudget - RK29_KitResolve.ClampBudgetMin holds that
	bool m_bAllowEmpty;      // taking nothing is an answer: a bare seat, or a weapon slot left empty
	bool m_bNoneBlocked;     // a rule withheld that answer; m_bAllowEmpty stays as authored - ask NoneAllowed()
	ref array<ref RK29_Exclusion> m_aNoneExcludes; // RK29_ResolvedEntry.m_aExcludes for the None answer
	bool m_bIsOpticsPoint;   // attachment groups: this point holds sights - badge, zoom, tally
	bool m_bMagnifiedExempt; // attachment groups: an optic taken here is not magnified DOCTRINE
	string m_sOwnerWeapon;   // weapon id whose definition owns this group; "" = kit-level
	ref RK29_GunNames m_OwnerNames; // what a setting can call that weapon; null = kit-level
	ref array<string> m_aAttachmentKinds = {};
	string m_sOwnerGearSet;         // gear set whose variant pick or own item group this is, "" = none; edited in that set's panel, never a tile of its own
	string m_sOwnerGearSetLabel;     // that set's display name, so a label can say whose "Equipment" it is
	bool m_bAmmo;
	bool m_bLoaded;          // synthesized loaded-magazine selector, not authored config
	bool m_bNeverEmpty;      // loaded selector over a loader that refuses an empty chamber: LOADED_PICK_EMPTY is ignored
	bool m_bOffersLoadOrder;
	RK29_ELoadedSeat m_eLoadedSeat; // whether this group seats a round, and which muzzle takes it
	int m_iPlace;                    // place among the sections, higher sinks - see RK29_KitResolve.PlaceOf
	RK29_ESort m_eSort;              // how the menu sorts the rows; m_aEntries itself keeps the written order
	string m_sWornSlot;              // CLOTHING groups: the garment slot every entry fills
	string m_sGarmentSlot;           // GARMENT_ATTACHMENT groups: loadout slot of the host garment (Hat)
	string m_sSlotOnGarment;         // GARMENT_ATTACHMENT groups: the slot ON that garment (NVG)
	bool m_bSignpostInLoadout;       // GARMENT_ATTACHMENT groups: named in the Loadout tab too, as a link
	bool m_bShed;                    // entries were left out: their prefab does not load this session, or a tag of theirs is off - see RK29_GroupResolver.IsEntryLeftOut
	string m_sFitRefusedStart;
	string m_sFitRule;
	ref array<ref RK29_ResolvedEntry> m_aEntries = {};

	//! The garment types a clothing slot takes and the catalog lists an override added to this one, by
	//! id. An override or exclusion naming one of them reaches the group holding it.
	ref array<string> m_aIncludedGroups = {};

	//! What the group starts on, best first; a name it does not hold is passed over.
	ref array<string> m_aDefaultList = {};

	//! Where the kit would have started had an override not added to a list that names nothing it
	//! has. Pinned in m_aDefaultList so the addition does not take over; RK29_KitLint warns of it.
	string m_sUnnamedStart;

	//! Every mount type this group's surviving entries declare, filled by
	//! RK29_GroupResolver.DeriveSeatTypes and authored by nobody - a hand-stated slot type could be
	//! wrong (smaw_optics said AttachmentOptics for a sight seating in RHS's AttachmentMBS).
	//! Empty on every non-attachment group, which is what makes SharesSeatWith safe across a whole
	//! offer.
	ref array<string> m_aSeatTypes = {};

	//------------------------------------------------------------------------------------------------
	//! Is taking nothing an answer the player may still give? The authored flag says the group has a
	//! None row at all; an exclusion addressed to "<group>/none" withholds it per kit without
	//! touching the authoring. Every reader asks this rather than m_bAllowEmpty, because None is not
	//! an entry: nothing can mark it blocked, so a block that only cleared a flag on some row would
	//! grey the row and still issue the bare answer.
	bool NoneAllowed()
	{
		return m_bAllowEmpty && !m_bNoneBlocked;
	}

	//------------------------------------------------------------------------------------------------
	RK29_ResolvedEntry FindEntry(string id)
	{
		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (e && e.m_sId == id)
				return e;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The first name in m_aDefaultList that can be answered here, None's included, or "".
	string NamedStart()
	{
		foreach (string id : m_aDefaultList)
		{
			if (id == RK29_KitResolve.NONE_ENTRY)
			{
				if (NoneAllowed())
					return id;
				continue;
			}

			RK29_ResolvedEntry e = FindEntry(id);
			if (e && !e.m_bBlocked)
				return id;
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	void StartOn(string id)
	{
		int at = m_aDefaultList.Find(id);
		if (at >= 0)
			m_aDefaultList.RemoveOrdered(at);
		m_aDefaultList.InsertAt(id, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! The canonical pick: the named start, else the flagged entry (ammunition, and a part the gun comes with), else
	//! bare (when legal), else the first entry.
	RK29_ResolvedEntry DefaultEntry()
	{
		string named = NamedStart();
		if (named == RK29_KitResolve.NONE_ENTRY)
			return null;
		if (named != "")
			return FindEntry(named);

		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (e && e.m_bDefault && !e.m_bBlocked)
				return e;
		}
		// a withheld None is not an answer to fall back on, so the group owes a real one
		if (NoneAllowed())
			return null;

		// the first surviving entry, not simply the first: where two exclusions block each other's
		// answer, the flagged default is exactly the one that got blocked
		return FirstUnblockedEntry();
	}

	//------------------------------------------------------------------------------------------------
	//! DefaultEntry's fallback, exposed for callers that must name something where DefaultEntry
	//! legitimately answers null (a weapon slot left empty).
	RK29_ResolvedEntry FirstUnblockedEntry()
	{
		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (e && !e.m_bBlocked)
				return e;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	bool WornBarred()
	{
		if (!IsClothingGroup())
			return false;

		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (e && e.m_bBlocked && !e.m_bByRule && e.m_sBlockedGroup != "")
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool IsWeaponGroup()
	{
		return m_eGroupType == RK29_EGroupType.WEAPON;
	}

	//------------------------------------------------------------------------------------------------
	bool IsClothingGroup()
	{
		return m_eGroupType == RK29_EGroupType.CLOTHING;
	}

	//------------------------------------------------------------------------------------------------
	bool IsAttachmentGroup()
	{
		return m_eGroupType == RK29_EGroupType.ATTACHMENT;
	}

	//------------------------------------------------------------------------------------------------
	bool IsGarmentAttachmentGroup()
	{
		return m_eGroupType == RK29_EGroupType.GARMENT_ATTACHMENT;
	}

	//------------------------------------------------------------------------------------------------
	bool IsFacePaintGroup()
	{
		return m_eGroupType == RK29_EGroupType.FACE_PAINT;
	}

	//------------------------------------------------------------------------------------------------
	bool IsGearSetGroup()
	{
		return m_eGroupType == RK29_EGroupType.GEAR_SET;
	}

	//------------------------------------------------------------------------------------------------
	bool IsSpecialtyGroup()
	{
		return m_eGroupType == RK29_EGroupType.SPECIALTY;
	}

	//------------------------------------------------------------------------------------------------
	//! The pick of the set itself, not the variant pick under it.
	bool IsGearSetPick()
	{
		return IsGearSetGroup() && m_sOwnerGearSet == "";
	}

	//------------------------------------------------------------------------------------------------
	//! Do these two groups compete for one seat on one gun - two lists of sights over a
	//! rifle's single rail - so seating out of one has to bare the other? Mount-compatible rather
	//! than string-identical, tried both ways round through RK29_KitResolve.SharesSeatWithType.
	bool SharesSeatWith(notnull RK29_ResolvedGroup other)
	{
		if (m_sOwnerWeapon != other.m_sOwnerWeapon)
			return false;

		foreach (string theirs : other.m_aSeatTypes)
		{
			if (RK29_KitResolve.SharesSeatWithType(this, theirs))
				return true;
		}
		return false;
	}
}
