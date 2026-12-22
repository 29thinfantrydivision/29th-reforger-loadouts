//------------------------------------------------------------------------------------------------
//! The group that asks what a gun is loaded with, made from the ammunition the gun is offered.
//------------------------------------------------------------------------------------------------
class RK29_LoadedChamber
{
	//------------------------------------------------------------------------------------------------
	//! One selector per chamber: a second group feeding the same muzzle (40mm smoke after explosive) adds its
	//! rows to the first one's. Runs after every pass that removes a row, or a selector could offer a round
	//! that is gone. It goes right after its ammo group, where the stable SortOfferByPlace keeps it.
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

			RK29_ResolvedGroup loaded = SynthesizeLoadedGroup(g);
			if (!loaded || RK29_KitOffer.FindGroup(groups, loaded.m_sId))
				continue;
			loaded.m_bNeverEmpty = loaderOwned;

			// InsertAt needs an index below Count()
			if (i + 1 < groups.Count())
				groups.InsertAt(loaded, i + 1);
			else
				groups.Insert(loaded);

			// past the selector just inserted
			i++;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Never used to find a selector: groups on one muzzle share one, so LoadedSiblingOf goes by chamber.
	static const string LOADED_SUFFIX = "_loaded";

	//------------------------------------------------------------------------------------------------
	protected static string LoadedIdOf(string groupId)
	{
		return groupId + LOADED_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	//! Null when no selector covers this group: its counts are then plain spares, or totals the gun's loader
	//! fills the gun from.
	static RK29_ResolvedGroup LoadedSiblingOf(notnull array<ref RK29_ResolvedGroup> groups, notnull RK29_ResolvedGroup g)
	{
		if (g.m_bLoaded || g.m_eKind == RK29_EChoiceKind.EXCLUSIVE
			|| g.m_eLoadedSeat == RK29_ELoadedSeat.NONE)
			return null;
		return FindLoadedSelector(groups, g.m_sOwnerWeapon, g.m_eLoadedSeat);
	}

	//------------------------------------------------------------------------------------------------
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
	//! An EXCLUSIVE group over the ammo group's rows, null when it has none. It has no counts of its own: the
	//! kit's total includes the loaded round, so RK29_KitIssue deducts it from the ammo group.
	protected static RK29_ResolvedGroup SynthesizeLoadedGroup(notnull RK29_ResolvedGroup ammoGroup)
	{
		RK29_ResolvedGroup g = new RK29_ResolvedGroup();
		g.m_sId = LoadedIdOf(ammoGroup.m_sId);
		g.m_sDisplayName = "Loaded magazine";
		g.m_eKind = RK29_EChoiceKind.EXCLUSIVE;
		g.m_eGroupType = RK29_EGroupType.ITEM;
		g.m_bLoaded = true;
		g.m_eLoadedSeat = ammoGroup.m_eLoadedSeat;
		g.m_sOwnerWeapon = ammoGroup.m_sOwnerWeapon;
		g.m_OwnerNames = ammoGroup.m_OwnerNames;
		g.m_iPlace = ammoGroup.m_iPlace;

		AppendSelectorEntries(g, ammoGroup);

		if (g.m_aEntries.IsEmpty())
			return null;
		return g;
	}

	//------------------------------------------------------------------------------------------------
	protected static void AppendSelectorEntries(notnull RK29_ResolvedGroup loaded,
		notnull RK29_ResolvedGroup ammoGroup)
	{
		foreach (RK29_ResolvedEntry src : ammoGroup.m_aEntries)
		{
			if (!src || !RK29_EntryItem.Cast(src.m_Def) || loaded.FindEntry(src.m_sId))
				continue;

			// no numbers: they stay with the ammo group. The block is copied, so that a round an exclusion
			// took away is not offered as the loaded one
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
			// -1 = not stated; 0 would mean none
			e.m_iMax = -1;
			loaded.m_aEntries.Insert(e);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Which row is in the gun; the menu, the cargo deduction and the seating all ask here. The picked row
	//! while the kit carries any of it, else the most carried one on this chamber, or the gun would go out
	//! empty beside full pouches. Worked out on every read, never written back as a pick.
	static RK29_ResolvedEntry SeatedLoadedEntry(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_ResolvedGroup loadedGroup, array<ref RK29_ChoicePick> picks)
	{
		RK29_ResolvedEntry seated = RK29_GroupAnswer.PickedEntry(loadedGroup, picks);
		if (!seated)
			return null;

		if (CarriedCountOfLoaded(groups, loadedGroup, seated, picks) > 0)
			return seated;

		// by the row's own id: a pick whose entry left the offer falls back to the default, without its flag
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
	//! On a selector's pick m_iCount is a flag: 0 = the player left this chamber empty on purpose, so
	//! SeatedLoadedEntry leaves the mark there. It holds only while that row is carried zero times. Written
	//! by RK29_KitEdit.PickLoaded.
	static const int LOADED_PICK_EMPTY = 0;

	//------------------------------------------------------------------------------------------------
	//! Null when every row on this chamber is at zero. Ties go to the row listed first.
	static RK29_ResolvedEntry FullestLoadedEntry(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_ResolvedGroup loadedGroup, array<ref RK29_ChoicePick> picks)
	{
		RK29_ResolvedEntry fullest = null;
		int most = 0;
		foreach (RK29_ResolvedEntry e : loadedGroup.m_aEntries)
		{
			// CarriedCountOfLoaded answers 1 for a row no group counts; a blocked row must not win by that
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
	//! Zero means an empty chamber. Answers 1 when no group counts the row: nothing says it is not carried.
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
