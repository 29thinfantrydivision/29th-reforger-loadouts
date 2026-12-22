//------------------------------------------------------------------------------------------------
//! The group that asks what a gun is loaded with, made from the ammunition the gun is offered.
//------------------------------------------------------------------------------------------------
class RK29_LoadedChamber
{
	//------------------------------------------------------------------------------------------------
	//! The loaded-round selector each surviving totals group earns, built from its final
	//! entries. Late on purpose: a selector is a copy of its group's entries, so synthesizing it any
	//! earlier leaves a ghost row offering to chamber a round a later pass took away. Every pass that
	//! removes an entry has run by here - the two Enforce passes mark rows, they never remove them.
	//!
	//! Only a weapon-owned group can earn one: DeriveGroupLoadedSeat leaves a kit-level group at NONE
	//! (nothing to chamber into), and an EXCLUSIVE group states no total for a seated round to come
	//! out of - which is also what keeps a weapon's attachment points out. Nor does a chamber its
	//! gun's loader takes over (RK29_WeaponLoader.TakesOver), unless that loader still offers the
	//! pick (OffersLoadedPick) - its selector then never stands on an empty row (m_bNeverEmpty).
	//!
	//! Directly after its totals group, not appended: the pair shares an m_iPlace, so their array
	//! order is what the stable SortOfferByPlace preserves, and Apply emits in that same order.
	//!
	//! One selector per chamber, not per group: a later group feeding the same muzzle of the same
	//! gun (the 40mm smoke and flare pools after the explosive pool) adds its rows to the selector
	//! the first one earned, so three pools share one loaded mark, one seat order and one
	//! deduction. The selector keeps the first group's id and place; the lint holds every pool a
	//! gun owns to one entry-id space, which is what lets a row be found by id alone.
	static void OfferLoadedSelectors(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_KitSetup setup)
	{
		for (int i = 0; i < groups.Count(); i++)
		{
			RK29_ResolvedGroup g = groups[i];
			if (!g || g.m_bLoaded || g.m_eLoadedSeat == RK29_ELoadedSeat.NONE
				|| g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
				continue;

			RK29_WeaponLoader loader = setup.LoaderOf(g.m_sOwnerWeapon);
			bool loaderOwned = loader && loader.TakesOver(g.m_eLoadedSeat);
			g.m_bOffersLoadOrder = loaderOwned && loader.OffersLoadOrder(g.m_eLoadedSeat);
			if (loaderOwned && !loader.OffersLoadedPick(g.m_eLoadedSeat))
				continue;

			RK29_ResolvedGroup shared = FindLoadedSelector(groups, g.m_sOwnerWeapon, g.m_eLoadedSeat);
			if (shared)
			{
				AppendSelectorEntries(shared, g);
				continue;
			}

			// null when nothing is left to chamber - the group itself then goes to DropEmptyGroups
			RK29_ResolvedGroup loaded = SynthesizeLoadedGroup(g);
			if (!loaded || RK29_KitOffer.FindGroup(groups, loaded.m_sId))
				continue;
			loaded.m_bNeverEmpty = loaderOwned;

			// InsertAt's contract wants an index below Count(), so the last group appends instead
			if (i + 1 < groups.Count())
				groups.InsertAt(loaded, i + 1);
			else
				groups.Insert(loaded);

			// over the selector just inserted, which is no candidate of its own
			i++;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The suffix is stated here only - the selector's id, asked through LoadedIdOf. Never used to
	//! find a selector: LoadedSiblingOf goes by chamber.
	static const string LOADED_SUFFIX = "_loaded";

	//------------------------------------------------------------------------------------------------
	protected static string LoadedIdOf(string groupId)
	{
		return groupId + LOADED_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	//! Null when the offer carries no selector for this group - its counts are then plain spares,
	//! or, where the gun's loader takes over the chamber, totals that loader fills the gun from.
	//! By chamber, not by name: the selector over a gun's muzzle is shared by every counted group
	//! feeding it, and only the first of them gave it its id.
	static RK29_ResolvedGroup LoadedSiblingOf(notnull array<ref RK29_ResolvedGroup> groups, notnull RK29_ResolvedGroup g)
	{
		if (g.m_bLoaded || g.m_eKind == RK29_EChoiceKind.EXCLUSIVE
			|| g.m_eLoadedSeat == RK29_ELoadedSeat.NONE)
			return null;
		return FindLoadedSelector(groups, g.m_sOwnerWeapon, g.m_eLoadedSeat);
	}

	//------------------------------------------------------------------------------------------------
	//! The synthesized selector standing over one gun's muzzle, or null. The pair (owner, seat) is
	//! the chamber's identity; a rifle with a launcher has two.
	protected static RK29_ResolvedGroup FindLoadedSelector(notnull array<ref RK29_ResolvedGroup> groups,
		string owner, RK29_ELoadedSeat seat)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (g && g.m_bLoaded && g.m_sOwnerWeapon == owner && g.m_eLoadedSeat == seat)
				return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The round the weapon starts with, as an EXCLUSIVE group over the ammo group's entries. no
	//! counts of its own - the kit's stated total includes the loaded one, so ApplyItemGroup deducts
	//! the seated magazine from the ammo group. Null when the ammo group offers no items. The mark
	//! is never stored against a row - SeatedLoadedEntry derives which row wears it - so a pick here
	//! is a preference, not the answer. Reads the resolved ammo group, so it needs no faction or
	//! parked filtering of its own.
	protected static RK29_ResolvedGroup SynthesizeLoadedGroup(notnull RK29_ResolvedGroup ammoGroup)
	{
		RK29_ResolvedGroup g = new RK29_ResolvedGroup();
		g.m_sId = LoadedIdOf(ammoGroup.m_sId);
		g.m_sDisplayName = "Loaded magazine";
		g.m_eKind = RK29_EChoiceKind.EXCLUSIVE;
		// no authored group behind this one, so the type is stated rather than copied
		g.m_eGroupType = RK29_EGroupType.ITEM;
		g.m_bLoaded = true;
		// the destination travels with the selector: an underbarrel group's selector seats there
		g.m_eLoadedSeat = ammoGroup.m_eLoadedSeat;
		g.m_sOwnerWeapon = ammoGroup.m_sOwnerWeapon;
		g.m_OwnerNames = ammoGroup.m_OwnerNames;
		// same place as the group it spends from, so the stable sort keeps it directly after it
		g.m_iPlace = ammoGroup.m_iPlace;

		AppendSelectorEntries(g, ammoGroup);

		if (g.m_aEntries.IsEmpty())
			return null;
		return g;
	}

	//------------------------------------------------------------------------------------------------
	//! One ammo group's rows into a selector - the group's own at synthesis, and every later group
	//! on the same chamber's after it. A row already offered by id is not offered twice: the lint
	//! forbids that case, so this is the runtime's half of the same contract.
	protected static void AppendSelectorEntries(notnull RK29_ResolvedGroup loaded,
		notnull RK29_ResolvedGroup ammoGroup)
	{
		foreach (RK29_ResolvedEntry src : ammoGroup.m_aEntries)
		{
			if (!src || !RK29_EntryItem.Cast(src.m_Def) || loaded.FindEntry(src.m_sId))
				continue;

			// the payload only: the numbers stay with the ammo group this spends from. The block
			// travels: a round an exclusion took away cannot be offered as the one in the chamber
			RK29_ResolvedEntry e = new RK29_ResolvedEntry();
			e.m_sId = src.m_sId;
			e.m_bDefault = src.m_bDefault;
			e.m_Def = src.m_Def;
			e.m_sPrefab = src.m_sPrefab;
			e.m_bBlocked = src.m_bBlocked;
			e.m_bBlockedMissing = src.m_bBlockedMissing;
			e.m_sBlockedGroup = src.m_sBlockedGroup;
			e.m_sBlockedEntry = src.m_sBlockedEntry;
			e.m_bByRule = src.m_bByRule;
			e.m_iBlockedMoreThan = src.m_iBlockedMoreThan;
			e.m_iMin = 0;
			e.m_iDefault = 0;
			// -1, not 0: these numbers are inert here, and 0 now means zero
			e.m_iMax = -1;
			loaded.m_aEntries.Insert(e);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Which row of a chamber's selector the mark stands on - the one read by the menu, by the cargo
	//! deduction and by the seat order alike, so the three cannot disagree about what is in the gun.
	//!
	//! The picked row while the kit carries any of it. Carrying none of it moves the mark to the
	//! most-carried row on this chamber rather than sending the gun out empty beside full pouches;
	//! ties go to the row listed first. With every row on the chamber at zero there is nowhere to
	//! move, so the mark stays where it is and the chamber is empty - and it re-homes by itself the
	//! moment one of those rows is raised, because the answer is derived on every read and never
	//! written back as a pick.
	//!
	//! The exception is the chamber the player asked to leave empty - LOADED_PICK_EMPTY - which is
	//! never moved. Stored state cannot tell a mark PUT on an empty row from a mark the counts were
	//! emptied UNDER, and those are opposite instructions, so the menu decides it at the click and
	//! writes the answer into the pick.
	static RK29_ResolvedEntry SeatedLoadedEntry(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_ResolvedGroup loadedGroup, array<ref RK29_ChoicePick> picks)
	{
		RK29_ResolvedEntry seated = RK29_GroupAnswer.PickedEntry(loadedGroup, picks);
		if (!seated)
			return null;

		if (CarriedCountOfLoaded(groups, loadedGroup, seated, picks) > 0)
			return seated;

		// read against the seated row's own id: a pick naming an entry the offer no longer has falls
		// back to the default, and the flag must not travel with it onto a row nobody marked
		RK29_ChoicePick pick = RK29_ChoicePicks.FindPick(picks, loadedGroup.m_sId);
		if (pick && pick.m_iCount == LOADED_PICK_EMPTY && pick.m_sEntry == seated.m_sId
			&& !loadedGroup.m_bNeverEmpty)
			return seated;

		RK29_ResolvedEntry fullest = FullestLoadedEntry(groups, loadedGroup, picks);
		if (fullest)
			return fullest;

		return seated;
	}

	//------------------------------------------------------------------------------------------------
	//! m_iCount is inert on an EXCLUSIVE group's pick, and a loaded selector spends it as a flag: 0
	//! is a mark the player put on a row carried zero times while the chamber had stock elsewhere -
	//! a chamber deliberately left empty, which SeatedLoadedEntry then never re-homes. It rides the
	//! wire, since EncodePicks writes any count that is not 1, so a preset keeps an empty chamber
	//! empty. Written by RK29_MenuDetailPanel.OnLoadedToggle and nowhere else.
	//!
	//! Only while that row is still at zero: stocking the row the flag names seats it like any
	//! other, and emptying it again leaves it empty again. The flag is about one row, not the gun.
	static const int LOADED_PICK_EMPTY = 0;

	//------------------------------------------------------------------------------------------------
	//! The most-carried row on one chamber, null when every row feeding it is at zero. Ties go to
	//! the row listed first: the selector's entry order is the row order the player reads. Also the
	//! menu's test for "this chamber has ammo somewhere", which is what separates a mark put on an
	//! empty row from a mark put on a chamber that is empty whatever it names.
	static RK29_ResolvedEntry FullestLoadedEntry(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_ResolvedGroup loadedGroup, array<ref RK29_ChoicePick> picks)
	{
		RK29_ResolvedEntry fullest = null;
		int most = 0;
		foreach (RK29_ResolvedEntry e : loadedGroup.m_aEntries)
		{
			// a blocked row is carried zero times anyway, but CarriedCountOfLoaded answers 1 for a
			// row no group states a total for, and a blocked row must not take the chamber on that
			if (!e || e.m_bBlocked)
				continue;

			int carried = CarriedCountOfLoaded(groups, loadedGroup, e, picks);
			if (carried > most)
			{
				most = carried;
				fullest = e;
			}
		}

		return fullest;
	}

	//------------------------------------------------------------------------------------------------
	//! How many of the chambered row the kit carries, off whichever ammo group on this chamber
	//! offers that row. Zero means an empty chamber. Answers 1 when no group states a total for the
	//! row - nothing says the round is not carried, so it seats. Public for the menu's sake: the
	//! LOADED toggle has to know whether the row under the cursor is carried before it writes.
	static int CarriedCountOfLoaded(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_ResolvedGroup loadedGroup, notnull RK29_ResolvedEntry chosen,
		array<ref RK29_ChoicePick> picks)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || LoadedSiblingOf(groups, g) != loadedGroup)
				continue;

			array<int> counts = {};
			int overspend;
			RK29_GroupAnswer.ResolveCounts(g, picks, counts, overspend);
			foreach (int idx, RK29_ResolvedEntry e : g.m_aEntries)
			{
				if (e && e.m_sId == chosen.m_sId)
					return counts[idx];
			}
		}
		return 1;
	}
}
