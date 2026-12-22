//------------------------------------------------------------------------------------------------
//! The order a group's entries are listed in on screen, as its m_eSort asks.
//------------------------------------------------------------------------------------------------
class RK29_RowList
{
	//! Puts badge guns after every RK29_EGunType.
	protected static const int BADGE_GUNS = 100;

	//------------------------------------------------------------------------------------------------
	//! The rows as RK29_ResolvedGroup.m_eSort wants them, donors still last. Drawing only: see
	//! RK29_ResolvedGroup.PutDonorsLast. Insertion, so rows that tie keep the order of m_aEntries.
	static void Collect(notnull RK29_ResolvedGroup g, notnull array<RK29_ResolvedEntry> outRows)
	{
		bool byName = g.m_eSort == RK29_ESort.NAME || g.m_eSort == RK29_ESort.GUN_TYPE;
		array<float> ranks = {};
		array<string> names = {};
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;

			bool donorOnly = e.IsDonorOnly();
			float rank = RankOf(g, e);
			string name;
			if (byName)
				name = e.Label();

			int at = outRows.Count();
			while (at > 0 && outRows[at - 1].IsDonorOnly() == donorOnly
				&& (rank < ranks[at - 1] || (byName && rank == ranks[at - 1]
				&& name.Compare(names[at - 1], false) < 0)))
				at--;

			outRows.InsertAt(e, at);
			ranks.InsertAt(rank, at);
			names.InsertAt(name, at);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static float RankOf(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e)
	{
		if (g.m_eSort == RK29_ESort.STORAGE)
			return RK29_GarmentFacts.StorageSizeOf(e.Picture());

		if (g.m_eSort == RK29_ESort.ZOOM)
		{
			float minZoom;
			float maxZoom;
			RK29_ZoomRange.ReadZoomRange(e.Picture(), minZoom, maxZoom);
			return maxZoom;
		}

		if (g.m_eSort != RK29_ESort.GUN_TYPE)
			return 0;

		RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		if (!gun || !setup)
			return 0;

		RK29_WeaponDef def = setup.m_Weapons.Find(gun.m_sWeapon);
		if (!def)
			return 0;

		int rank = def.m_eType;
		if (gun.m_eBadge != RK29_EBadge.NONE)
			rank += BADGE_GUNS;
		return rank;
	}
}
