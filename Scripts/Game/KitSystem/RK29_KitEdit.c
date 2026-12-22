//------------------------------------------------------------------------------------------------
//! The kit open in the menu and the picks made on it so far. Every pick goes through here, and Refresh is
//! the one place the offer is built again. Nothing here is sent: the server builds its own.
//------------------------------------------------------------------------------------------------
class RK29_KitEdit
{
	//! Kit name -> its picks, for this session: unapplied changes survive a kit switch and a reopen.
	protected static ref map<string, ref array<ref RK29_ChoicePick>> s_mSavedPicks
		= new map<string, ref array<ref RK29_ChoicePick>>();
	protected static string s_sLastKitName;

	protected string m_sFactionKey;
	protected ref array<RK29_Kit> m_aKits = {};
	protected int m_iKit;

	protected ref array<ref RK29_ChoicePick> m_aPicks = {};
	protected ref array<ref RK29_ResolvedGroup> m_aGroups = {};
	protected ref RK29_ResolvedKit m_Resolved;

	//------------------------------------------------------------------------------------------------
	static void ForgetSession()
	{
		s_sLastKitName = "";
		s_mSavedPicks.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! Starts on the kit last edited. False for a side with no kits.
	bool Open(notnull RK29_KitRegistry kits, string factionKey)
	{
		m_sFactionKey = factionKey;
		foreach (RK29_Kit kit : kits.OfSide(factionKey))
		{
			if (!kit.IsOffered())
				continue;

			if (kit.m_sName == s_sLastKitName)
				m_iKit = m_aKits.Count();
			m_aKits.Insert(kit);
		}

		if (m_aKits.IsEmpty())
			return false;

		Load();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		m_aGroups.Clear();
		m_Resolved = null;
	}

	//------------------------------------------------------------------------------------------------
	string FactionKey()
	{
		return m_sFactionKey;
	}

	//------------------------------------------------------------------------------------------------
	array<RK29_Kit> Kits()
	{
		return m_aKits;
	}

	//------------------------------------------------------------------------------------------------
	RK29_Kit Kit()
	{
		if (!m_aKits.IsIndexValid(m_iKit))
			return null;
		return m_aKits[m_iKit];
	}

	//------------------------------------------------------------------------------------------------
	//! False when it is already open.
	bool SelectKit(notnull RK29_Kit kit)
	{
		int at = m_aKits.Find(kit);
		if (at < 0 || at == m_iKit)
			return false;

		Save();
		m_iKit = at;
		Load();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The list itself is parked, not a copy: a reopen goes on with the same one.
	void Save()
	{
		RK29_Kit kit = Kit();
		if (!kit)
			return;

		s_mSavedPicks.Set(kit.m_sName, m_aPicks);
		s_sLastKitName = kit.m_sName;
	}

	//------------------------------------------------------------------------------------------------
	//! This session's changes, else the kit the server says is worn, else the saved kit last applied, else
	//! the defaults.
	protected void Load()
	{
		m_aPicks = new array<ref RK29_ChoicePick>();

		RK29_Kit kit = Kit();
		if (!kit)
			return;

		array<ref RK29_ChoicePick> saved;
		if (s_mSavedPicks.Find(kit.m_sName, saved) && saved)
		{
			m_aPicks = saved;
			return;
		}

		if (RK29_LocalStash.Kit() == kit.m_sName)
		{
			RK29_ChoicePicks.ParsePicks(RK29_LocalStash.Picks(), m_aPicks);
			return;
		}

		RK29_KitLastUsedStore store = RK29_KitLastUsedStore.GetInstance();
		if (!store)
			return;

		RK29_ELastUsedStatus status;
		string presetName;
		RK29_ChoicePicks.ParsePicks(store.WireFor(kit.m_sName, status, presetName), m_aPicks);
	}

	//============================================================================================
	// Asking
	//============================================================================================
	//------------------------------------------------------------------------------------------------
	array<ref RK29_ResolvedGroup> Groups()
	{
		return m_aGroups;
	}

	//------------------------------------------------------------------------------------------------
	array<ref RK29_ChoicePick> Picks()
	{
		return m_aPicks;
	}

	//------------------------------------------------------------------------------------------------
	RK29_ResolvedGroup Group(string id)
	{
		return RK29_KitOffer.FindGroup(m_aGroups, id);
	}

	//------------------------------------------------------------------------------------------------
	RK29_ResolvedKit Resolved()
	{
		return m_Resolved;
	}

	//------------------------------------------------------------------------------------------------
	//! The entry picked, a greyed one included. Null for None.
	RK29_ResolvedEntry Answer(notnull RK29_ResolvedGroup g)
	{
		return RK29_GroupAnswer.PickedEntry(g, m_aPicks);
	}

	//------------------------------------------------------------------------------------------------
	//! The entry the kit is issued: the default where the one picked is greyed.
	RK29_ResolvedEntry Issued(notnull RK29_ResolvedGroup g)
	{
		return RK29_GroupAnswer.ExclusiveAnswer(g, m_aPicks);
	}

	//------------------------------------------------------------------------------------------------
	int CountOf(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e)
	{
		return RK29_GroupAnswer.PickedCount(g, e, m_aPicks);
	}

	//------------------------------------------------------------------------------------------------
	int SpendOf(notnull RK29_ResolvedGroup g)
	{
		return RK29_GroupAnswer.SpendOf(g, m_aPicks);
	}

	//------------------------------------------------------------------------------------------------
	//! The highest count the budget leaves this entry. Never below `current`: a group already over is
	//! stepped back down, not cut.
	int BudgetCeilingOf(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e, int current)
	{
		if (g.m_eKind != RK29_EChoiceKind.BUDGETED || g.m_iBudget <= 0 || e.m_iCost <= 0)
			return RK29_ResolvedEntry.COUNT_HARD_CEILING;

		return current + Math.MaxInt(0, (g.m_iBudget - SpendOf(g)) / e.m_iCost);
	}

	//------------------------------------------------------------------------------------------------
	//! The selector saying which of these magazines the gun starts with, or null.
	RK29_ResolvedGroup LoadedSiblingOf(notnull RK29_ResolvedGroup g)
	{
		return RK29_LoadedChamber.LoadedSiblingOf(m_aGroups, g);
	}

	//------------------------------------------------------------------------------------------------
	//! The entry the gun starts with, "" for none.
	string SeatedIdOf(RK29_ResolvedGroup loaded)
	{
		if (!loaded)
			return "";

		RK29_ResolvedEntry seated = RK29_LoadedChamber.SeatedLoadedEntry(m_aGroups, loaded, m_aPicks);
		if (!seated)
			return "";
		return seated.m_sId;
	}

	//------------------------------------------------------------------------------------------------
	//! The id of the gun picked, "" for none.
	string GunOf(notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry e = Answer(g);
		if (!e)
			return "";

		RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
		if (!gun)
			return "";
		return gun.m_sWeapon;
	}

	//------------------------------------------------------------------------------------------------
	//! Null where there is only one variant, and so nothing to choose.
	RK29_ResolvedGroup VariantChoiceOf(string setId)
	{
		RK29_ResolvedGroup variants = Group(RK29_EntryGearSet.VariantIdOf(setId));
		if (variants && variants.AnswerCount() > 1)
			return variants;
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! What a one-answer group gives the kit, with its variant for a gear set: "BGM-71 TOW - Assistant".
	string AnswerText(notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry chosen = Answer(g);
		if (!chosen)
			return "None";

		string label = chosen.Label();

		if (g.IsGearSetPick())
		{
			RK29_ResolvedGroup variants = VariantChoiceOf(chosen.m_sId);
			if (variants)
			{
				RK29_ResolvedEntry variant = Answer(variants);
				if (variant)
					label += " - " + variant.Label();
			}
		}

		return label;
	}

	//------------------------------------------------------------------------------------------------
	//! The kit as it stands, as every apply sends it and every saved kit stores it.
	string Wire()
	{
		array<ref RK29_ChoicePick> full = {};
		RK29_SavedPicks.ExpandPicks(m_aGroups, m_aPicks, full);
		return RK29_ChoicePicks.EncodePicks(full);
	}

	//------------------------------------------------------------------------------------------------
	//! What Wire answers while the kit stands at its defaults.
	string StandardWire()
	{
		RK29_Kit kit = Kit();
		if (!kit)
			return "";
		return RK29_SavedPicks.StandardWire(kit.m_SideKit, RK29_KitManager.CurrentSetup());
	}

	//============================================================================================
	// Changing
	//============================================================================================
	//------------------------------------------------------------------------------------------------
	//! One answer for the group. A real change of gear set or variant puts what it brings back at its
	//! defaults, and a part put on a seat empties the other groups for that seat.
	void Pick(string groupId, string entryId, int count = 1)
	{
		RK29_ResolvedGroup g = Group(groupId);
		RK29_ResolvedEntry previous = null;
		if (g && g.IsGearSetGroup())
			previous = Answer(g);

		Drop(groupId);
		RK29_ChoicePicks.AddPick(m_aPicks, groupId, entryId, count);

		if (!g)
			return;

		if (g.IsGearSetGroup() && (!previous || previous.m_sId != entryId))
			DropGearSetPicks(g);

		if (g.IsAttachmentGroup() && entryId != "")
			EmptySharedSeats(g);
	}

	//------------------------------------------------------------------------------------------------
	//! Written as picks: a group with none would only fall back to its default.
	protected void EmptySharedSeats(notnull RK29_ResolvedGroup picked)
	{
		foreach (RK29_ResolvedGroup g : m_aGroups)
		{
			if (g && g.m_sId != picked.m_sId && picked.SharesSeatWith(g))
				Pick(g.m_sId, "");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A set's groups keep their ids whichever variant is picked, so a Gunner's 3 pods would ride over to
	//! the Assistant.
	protected void DropGearSetPicks(notnull RK29_ResolvedGroup g)
	{
		array<string> cleared = {};
		if (g.m_sOwnerGearSet != "")
		{
			RK29_EntryGearSet gearSet = RK29_GearSetOffer.GearSetDefIn(m_aGroups, g.m_sOwnerGearSet);
			if (gearSet)
				gearSet.CollectGroupIds(cleared, false);
		}
		else
		{
			foreach (RK29_ResolvedEntry e : g.m_aEntries)
			{
				RK29_EntryGearSet each = null;
				if (e)
					each = RK29_EntryGearSet.Cast(e.m_Def);
				if (each)
					each.CollectGroupIds(cleared);
			}
		}

		for (int i = m_aPicks.Count() - 1; i >= 0; i--)
		{
			if (m_aPicks[i] && cleared.Contains(m_aPicks[i].m_sGroup))
				m_aPicks.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	void SetCount(string groupId, string entryId, int count)
	{
		for (int i = m_aPicks.Count() - 1; i >= 0; i--)
		{
			if (m_aPicks[i] && m_aPicks[i].m_sGroup == groupId && m_aPicks[i].m_sEntry == entryId)
				m_aPicks.RemoveOrdered(i);
		}

		RK29_ChoicePicks.AddPick(m_aPicks, groupId, entryId, count);
	}

	//------------------------------------------------------------------------------------------------
	//! The magazine the gun starts with. One carried zero times, while others are carried, asks for an empty
	//! gun; only this click can tell that from a count that went down later.
	void PickLoaded(notnull RK29_ResolvedGroup loaded, notnull RK29_ResolvedEntry e)
	{
		int count = 1;
		if (RK29_LoadedChamber.CarriedCountOfLoaded(m_aGroups, loaded, e, m_aPicks) <= 0
			&& RK29_LoadedChamber.FullestLoadedEntry(m_aGroups, loaded, m_aPicks))
			count = RK29_LoadedChamber.LOADED_PICK_EMPTY;

		Pick(loaded.m_sId, e.m_sId, count);
	}

	//------------------------------------------------------------------------------------------------
	//! Everything at once, from a saved kit; "" for the defaults. A new list: the old one may be parked.
	void LoadWire(string wire)
	{
		m_aPicks = new array<ref RK29_ChoicePick>();
		RK29_ChoicePicks.ParsePicks(wire, m_aPicks);
	}

	//------------------------------------------------------------------------------------------------
	//! The offer again, after the picks moved: a gun brings its own groups. Picks it rules out are dropped,
	//! and it was built with them, so then it is built once more.
	void Refresh()
	{
		Release();

		RK29_Kit kit = Kit();
		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		if (!kit || !setup)
			return;

		RK29_KitOffer offer = kit.Offer(setup, m_aPicks);
		m_aGroups = offer.m_aGroups;
		if (DropRuledOut())
		{
			offer = kit.Offer(setup, m_aPicks);
			m_aGroups = offer.m_aGroups;
		}

		m_Resolved = RK29_KitIssue.Resolve(kit.m_Base, offer);
	}

	//------------------------------------------------------------------------------------------------
	//! Dropped rather than kept: a vest coming back several picks later reads as the menu acting by itself.
	//! Also how an outdated saved kit loads. Picks of a group not offered stay, so the other rifle's
	//! ammunition comes back with it.
	protected bool DropRuledOut()
	{
		bool changed = false;
		foreach (RK29_ResolvedGroup ammo : m_aGroups)
		{
			if (ammo && RK29_GroupAnswer.PicksGoneAmmo(ammo, m_aPicks) && Drop(ammo.m_sId))
				changed = true;
		}

		for (int i = m_aPicks.Count() - 1; i >= 0; i--)
		{
			RK29_ChoicePick pick = m_aPicks[i];
			if (!pick)
				continue;

			RK29_ResolvedGroup g = Group(pick.m_sGroup);
			if (!g)
				continue;

			// a bare pick is an answer only where the group offers None - and only while a rule has
			// not withheld it, or the wire would keep saying None while the kit issues the default
			if (pick.m_sEntry == "")
			{
				if (!g.NoneAllowed())
				{
					m_aPicks.RemoveOrdered(i);
					changed = true;
				}
				continue;
			}

			// an entry the group no longer has (a catalog revision) goes the same way as a blocked one
			RK29_ResolvedEntry e = g.FindEntry(pick.m_sEntry);
			if (!e || e.m_bBlocked)
			{
				m_aPicks.RemoveOrdered(i);
				changed = true;
				continue;
			}

			if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
				continue;

			// a count outside the entry's bounds is read clamped everywhere; write the clamp back
			array<ref RK29_ChoicePick> single = {};
			single.Insert(pick);
			int bounded = RK29_GroupAnswer.PickedCount(g, e, single);
			if (bounded != pick.m_iCount)
			{
				pick.m_iCount = bounded;
				changed = true;
			}
		}

		// a BUDGETED group whose picks overspend is issued as its authored defaults wholesale
		// (ResolveCounts); its picks go the same way so the wire says what the kit issues
		foreach (RK29_ResolvedGroup budgeted : m_aGroups)
		{
			if (!budgeted || budgeted.m_eKind != RK29_EChoiceKind.BUDGETED || budgeted.m_iBudget <= 0)
				continue;
			if (SpendOf(budgeted) <= budgeted.m_iBudget)
				continue;
			if (Drop(budgeted.m_sId))
				changed = true;
		}
		return changed;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Drop(string groupId)
	{
		bool dropped = false;
		for (int i = m_aPicks.Count() - 1; i >= 0; i--)
		{
			if (!m_aPicks[i] || m_aPicks[i].m_sGroup != groupId)
				continue;
			m_aPicks.RemoveOrdered(i);
			dropped = true;
		}
		return dropped;
	}
}
