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
	//! Id of the row for a gun's own part, where its list does not name that part itself.
	static const string STANDARD_ENTRY = "standard";

	string m_sId;
	string m_sDisplayName;

	//! What the config declared. Copied in ResolveGroup and never derived again - sniffing whichever
	//! entries survived filtering let a group answer to two kinds at once.
	RK29_EGroupType m_eGroupType;

	RK29_EChoiceKind m_eKind;
	int m_iBudget;
	int m_iBudgetMin;        // BUDGETED: spend the kit must reach to be issued, 0 = no floor. Never above m_iBudget - ClampBudgetMin holds that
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
	int m_iPlace;                    // place among the sections, higher sinks - see RK29_KitSetup.PlaceOf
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
	//! The canonical pick: the named start, else the flagged entry (ammunition, and a part the gun comes with), else
	//! bare (when legal), else the first entry.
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
	//! than string-identical, tried both ways round through TakesMount.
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
	//! A group that lost every entry to unloaded content or an off tag resolves as if parked: not
	//! offered. Only the shed ones - an authored entry-less group (the worn slot that exists
	//! to go empty) keeps its meaning.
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
	//! Whether one mount type sits in the seat this group speaks for. Both directions, because
	//! either side may be the broader type (AttachmentOpticsRIS1913Short vs ...Medium on one rail).
	//! RK29_ResolvedGroup.SharesSeatWith is this run over another group's seats - one body.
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
	//! Donor rows after the others, both keeping the order they arrived in. The one place that rule
	//! is held, for every list and every sort. The rest of the sorting is the menu's, as it draws
	//! (RK29_MenuDetailPanel.CollectRows): names differ per language and the other sorts read
	//! prefabs, while this order has to be the same on the server and every client.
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
	//! Would this spend overrun the group's budget? False for anything that is not BUDGETED.
	bool OverBudget(int spend)
	{
		return m_eKind == RK29_EChoiceKind.BUDGETED && m_iBudget > 0 && spend > m_iBudget;
	}

	//------------------------------------------------------------------------------------------------
	//! Does this spend fall short of the group's floor? False for anything that is not BUDGETED and
	//! for a group that authored none.
	//!
	//! Not a clamp anywhere, and deliberately so: unlike overspending, a short group is left as the
	//! player set it - the counts stand, the preview wears them, and only Apply refuses (see
	//! RK29_LoadoutMenu.RefuseApply). Resetting it to defaults on the way through would fight the
	//! player mid-trade, since emptying one row to fill another passes through short.
	bool UnderMin(int spend)
	{
		return m_eKind == RK29_EChoiceKind.BUDGETED && m_iBudgetMin > 0
			&& spend < m_iBudgetMin;
	}

	//------------------------------------------------------------------------------------------------
	//! A floor above the ceiling is a group nothing could ever satisfy, so the ceiling wins. Said
	//! here once for both the authored pair and whatever an override leaves behind; the lint
	//! complains about the authoring separately, this only keeps the runtime answerable.
	void ClampBudgetMin()
	{
		if (m_iBudgetMin > m_iBudget)
			m_iBudgetMin = m_iBudget;
	}

	//------------------------------------------------------------------------------------------------
	//! Where the list would start bare, the part that comes on it stands in.
	void StartOnStandard(notnull RK29_ResolvedEntry standard)
	{
		int bare = m_aDefaultList.Find(RK29_EntryNone.ID);
		if (bare >= 0)
			m_aDefaultList.Set(bare, standard.m_sId);

		if (!HasFlaggedDefault())
			standard.m_bDefault = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a sight taken here counts as magnified: the catalog's word, unless this list is exempt.
	//! The menu's badge and the HUD's count both ask this.
	bool IsMagnified(notnull RK29_ResolvedEntry e)
	{
		return !m_bMagnifiedExempt && e.m_Attachment && e.m_Attachment.m_bMagnified;
	}

	//------------------------------------------------------------------------------------------------
	//! A group's derived seat - the union of the mount types its entries' prefabs declare. Called at
	//! the three points the entry list is settled: end of ResolveGroup, end
	//! of PruneUnmountable (a group speaks for the seat its survivors fill), and after
	//! BlockIllegalEntries. Never per query.
	//!
	//! Non-attachment groups keep an empty list, which is what lets SharesSeatWith be asked of any
	//! pair of groups.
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
	//! The name on its caption.
	string Label()
	{
		if (m_sDisplayName != "")
			return m_sDisplayName;
		return m_sId;
	}

	//------------------------------------------------------------------------------------------------
	//! How many answers there are to give, None included. A blocked row is not one of them.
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
	//! How many things could be taken from it. Never None: an empty group is already answering that.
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
	//! Whether it issues something and none of it can be changed.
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
	//! Whether any row of it can still be moved. Not the opposite of IsFixed: a counted group that
	//! issues nothing is neither.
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
	//! Whether the garment it seats on cannot take it. A gun's seat never answers true: what cannot
	//! mount on a gun leaves the offer.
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
