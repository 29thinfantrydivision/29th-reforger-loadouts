//------------------------------------------------------------------------------------------------
enum RK29_EGroupType
{
	ITEM = 0,
	WEAPON = 1,
	ATTACHMENT = 2,
	CLOTHING = 3,
	GARMENT_ATTACHMENT = 4,
	FACE_PAINT = 5,
	//! The pick of a set, or of a set's variant (m_sOwnerGearSet is then set). Issues nothing itself.
	GEAR_SET = 6,
	SPECIALTY = 7,
}

//------------------------------------------------------------------------------------------------
//! One group as a kit is offered it, overrides applied. One class for every kind, because the menu, the wire
//! and the apply all walk a mixed array.
class RK29_ResolvedGroup
{
	//! Id of the row for a gun's own part, where its list does not name that part itself.
	static const string STANDARD_ENTRY = "standard";

	string m_sId;
	string m_sDisplayName;

	//! Copied from the config, never worked out from the entries that are left.
	RK29_EGroupType m_eGroupType;

	RK29_EChoiceKind m_eKind;
	int m_iBudget;
	int m_iBudgetMin;        // BUDGETED: the least that has to be spent, 0 = none. ClampBudgetMin keeps it within m_iBudget
	bool m_bAllowEmpty;      // taking nothing is an answer: a bare seat, or a weapon slot left empty
	bool m_bNoneBlocked;     // a rule took that answer away - ask NoneAllowed()
	ref array<ref RK29_Exclusion> m_aNoneExcludes; // RK29_ResolvedEntry.m_aExcludes for the None answer
	bool m_bIsOpticsPoint;   // attachments: this group holds sights
	bool m_bMagnifiedExempt; // attachments: no sight taken here counts as magnified
	string m_sOwnerWeapon;   // the gun that brings this group, "" = the kit's own
	ref RK29_GunNames m_OwnerNames; // null = the kit's own
	ref array<string> m_aAttachmentKinds = {};
	string m_sOwnerGearSet;         // the gear set this group belongs to, "" = none
	string m_sOwnerGearSetLabel;     // that set's display name
	bool m_bAmmo;
	bool m_bLoaded;          // a selector made by RK29_LoadedChamber
	bool m_bNeverEmpty;      // the gun's loader refuses an empty chamber: LOADED_PICK_EMPTY is ignored
	bool m_bOffersLoadOrder;
	RK29_ELoadedSeat m_eLoadedSeat; // which muzzle its round goes into
	int m_iPlace;                    // see RK29_KitSetup.PlaceOf
	RK29_ESort m_eSort;              // the menu's order; m_aEntries keeps the written one
	string m_sWornSlot;              // CLOTHING: the garment slot every entry fills
	string m_sGarmentSlot;           // GARMENT_ATTACHMENT: the slot of the garment it sits on (Hat)
	string m_sSlotOnGarment;         // GARMENT_ATTACHMENT: the slot on that garment (NVG)
	bool m_bSignpostInLoadout;       // GARMENT_ATTACHMENT: also a link in the Loadout tab
	bool m_bShed;                    // entries were left out, see RK29_GroupResolver.IsEntryLeftOut
	string m_sFitRefusedStart;
	string m_sFitRule;
	ref array<ref RK29_ResolvedEntry> m_aEntries = {};

	//! The garment types a clothing slot takes and the lists an override added, by id. An override or
	//! exclusion naming one of them reaches this group.
	ref array<string> m_aIncludedGroups = {};

	//! What the group starts on, best first; a name it does not hold is passed over.
	ref array<string> m_aDefaultList = {};

	//! Set when an override adds to a list that names no start: where the kit would have started without it,
	//! pinned in m_aDefaultList so that the addition does not take over. The lint warns of it.
	string m_sUnnamedStart;

	//! Every mount type the entries declare, filled by DeriveSeatTypes. Empty on anything but attachments.
	ref array<string> m_aSeatTypes = {};

	//------------------------------------------------------------------------------------------------
	//! Ask this and not m_bAllowEmpty: an exclusion can take None away, and None is not an entry that could
	//! be marked blocked.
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
			if (id == RK29_EntryNone.ID)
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
	//! The named start, else the flagged entry (ammunition, and a part the gun comes with), else None where
	//! it is allowed (null), else the first entry that is not blocked.
	RK29_ResolvedEntry DefaultEntry()
	{
		string named = NamedStart();
		if (named == RK29_EntryNone.ID)
			return null;
		if (named != "")
			return FindEntry(named);

		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (e && e.m_bDefault && !e.m_bBlocked)
				return e;
		}
		if (NoneAllowed())
			return null;

		return FirstUnblockedEntry();
	}

	//------------------------------------------------------------------------------------------------
	//! For callers that must name something where DefaultEntry answers null.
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
	//! Whether both groups fill one seat on one gun, like two lists of sights over a single rail, so that a
	//! pick in one has to clear the other.
	bool SharesSeatWith(notnull RK29_ResolvedGroup other)
	{
		if (m_sOwnerWeapon != other.m_sOwnerWeapon)
			return false;

		foreach (string theirs : other.m_aSeatTypes)
		{
			if (TakesMount(theirs))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! False for a group that was authored without entries: a worn slot that exists to go empty.
	bool IsWhollyShed()
	{
		return m_bShed && m_aEntries.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	bool HasFlaggedDefault()
	{
		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (e && e.m_bDefault)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool CanOfferNone()
	{
		return m_eKind == RK29_EChoiceKind.EXCLUSIVE && !IsGearSetGroup();
	}

	//------------------------------------------------------------------------------------------------
	//! Asked both ways round, because either type may be the broader one (AttachmentOpticsRIS1913Short and
	//! ...Medium on one rail).
	bool TakesMount(string mountedType)
	{
		foreach (string seat : m_aSeatTypes)
		{
			if (RK29_GunFacts.MountFits(seat, mountedType)
				|| RK29_GunFacts.MountFits(mountedType, seat))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Not left to the menu's sort (RK29_RowList): this order has to be the same on server and clients.
	void PutDonorsLast()
	{
		array<ref RK29_ResolvedEntry> donors = {};
		for (int i = m_aEntries.Count() - 1; i >= 0; i--)
		{
			RK29_ResolvedEntry e = m_aEntries[i];
			if (!e || !e.m_Def || !e.m_Def.m_bDonorOnly)
				continue;

			donors.InsertAt(e, 0);
			m_aEntries.RemoveOrdered(i);
		}

		foreach (RK29_ResolvedEntry donor : donors)
			m_aEntries.Insert(donor);
	}

	//------------------------------------------------------------------------------------------------
	bool OverBudget(int spend)
	{
		return m_eKind == RK29_EChoiceKind.BUDGETED && m_iBudget > 0 && spend > m_iBudget;
	}

	//------------------------------------------------------------------------------------------------
	//! Nothing clamps a short group, because trading one row for another passes through short. Only the apply
	//! refuses it (RK29_LoadoutMenu.RefuseApply).
	bool UnderMin(int spend)
	{
		return m_eKind == RK29_EChoiceKind.BUDGETED && m_iBudgetMin > 0
			&& spend < m_iBudgetMin;
	}

	//------------------------------------------------------------------------------------------------
	//! A minimum above the budget could never be met.
	void ClampBudgetMin()
	{
		if (m_iBudgetMin > m_iBudget)
			m_iBudgetMin = m_iBudget;
	}

	//------------------------------------------------------------------------------------------------
	void StartOnStandard(notnull RK29_ResolvedEntry standard)
	{
		int bare = m_aDefaultList.Find(RK29_EntryNone.ID);
		if (bare >= 0)
			m_aDefaultList.Set(bare, standard.m_sId);

		if (!HasFlaggedDefault())
			standard.m_bDefault = true;
	}

	//------------------------------------------------------------------------------------------------
	//! The menu's badge and the HUD's count both ask this.
	bool IsMagnified(notnull RK29_ResolvedEntry e)
	{
		return !m_bMagnifiedExempt && e.m_Attachment && e.m_Attachment.m_bMagnified;
	}

	//------------------------------------------------------------------------------------------------
	//! Call whenever the entries have changed, never per query.
	void DeriveSeatTypes()
	{
		m_aSeatTypes.Clear();
		if (!IsAttachmentGroup())
			return;

		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (!e)
				continue;

			foreach (string t : e.MountTypes())
			{
				if (!m_aSeatTypes.Contains(t))
					m_aSeatTypes.Insert(t);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	string Label()
	{
		if (m_sDisplayName != "")
			return m_sDisplayName;
		return m_sId;
	}

	//------------------------------------------------------------------------------------------------
	//! None included, blocked rows not.
	int AnswerCount()
	{
		int count = 0;
		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (e && !e.m_bBlocked)
				count++;
		}

		if (NoneAllowed())
			count++;
		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! AnswerCount with the versions of one piece of gear counted once, as the menu lists them.
	int RowCount()
	{
		array<string> families = {};
		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (!e || e.m_bBlocked)
				continue;

			string family = RK29_Versions.FamilyOf(e);
			if (!families.Contains(family))
				families.Insert(family);
		}

		int count = families.Count();
		if (NoneAllowed())
			count++;
		return count;
	}

	//------------------------------------------------------------------------------------------------
	bool FoldsVersions()
	{
		return RowCount() < AnswerCount();
	}

	//------------------------------------------------------------------------------------------------
	//! How many things could be taken from it. None is not one.
	int TakeableCount()
	{
		int count = 0;
		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (e && !e.m_bBlocked && RK29_EntryItem.Cast(e.m_Def) && e.Ceiling() > 0)
				count++;
		}
		return count;
	}

	//------------------------------------------------------------------------------------------------
	bool IsFixed()
	{
		if (m_eKind == RK29_EChoiceKind.EXCLUSIVE)
			return AnswerCount() < 2;

		bool issues = false;
		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (!e || !RK29_EntryItem.Cast(e.m_Def))
				continue;

			issues = true;
			if (!e.IsPinned())
				return false;
		}
		return issues;
	}

	//------------------------------------------------------------------------------------------------
	//! Not the opposite of IsFixed: a counted group that issues nothing is neither.
	bool IsEditable()
	{
		if (m_eKind == RK29_EChoiceKind.EXCLUSIVE)
			return AnswerCount() > 1;

		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (e && RK29_EntryItem.Cast(e.m_Def) && !e.IsPinned())
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool HasBlockedEntry()
	{
		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (e && e.m_bBlocked)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether an entry needs something that is absent, such as a helmet with the right slot.
	bool IsRefusedByHost()
	{
		return RefusedEntry() != null;
	}

	//------------------------------------------------------------------------------------------------
	RK29_ResolvedEntry RefusedEntry()
	{
		foreach (RK29_ResolvedEntry e : m_aEntries)
		{
			if (e && e.m_bBlockedMissing)
				return e;
		}
		return null;
	}
}
