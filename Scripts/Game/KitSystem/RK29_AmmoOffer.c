//------------------------------------------------------------------------------------------------
class RK29_EntryMagazine : RK29_EntryItem
{
	string m_sAmmoType;
	RK29_EMagSize m_eSize;
}

//------------------------------------------------------------------------------------------------
class RK29_AmmoOffer
{
	ref RK29_ItemGroup m_Group;
	RK29_AmmoCell m_Cell;
	ref array<RK29_EMagSize> m_aSizes = {};

	//------------------------------------------------------------------------------------------------
	static void SourcesOf(notnull RK29_WeaponDef gun, notnull array<ref RK29_GunAmmo> outSources)
	{
		if (gun.m_sAmmoRow != "")
		{
			RK29_GunAmmo own = new RK29_GunAmmo();
			own.m_sAmmoRow = gun.m_sAmmoRow;
			own.m_sMagazineSet = gun.m_sMagazineSet;
			outSources.Insert(own);
		}
		if (!gun.m_aMoreAmmo)
			return;

		foreach (RK29_GunAmmo more : gun.m_aMoreAmmo)
		{
			if (more && more.m_sAmmoRow != "")
				outSources.Insert(more);
		}
	}

	//------------------------------------------------------------------------------------------------
	static RK29_AmmoOffer Make(notnull RK29_KitSetup setup, notnull RK29_WeaponDef gun,
		notnull RK29_GunAmmo source, string load, string factionKey)
	{
		RK29_AmmoRow row = setup.FindAmmoRow(source.m_sAmmoRow);
		if (!row)
			return null;
		RK29_AmmoCell cell = row.CellFor(load);
		if (!cell || cell.m_iMax <= 0)
			return null;

		array<RK29_MagazineSet> sets = {};
		SetsFor(setup, gun, source.m_sMagazineSet, factionKey, sets);
		array<RK29_Magazine> magazines = {};
		CollectMagazines(sets, factionKey, magazines);

		RK29_AmmoOffer offer = new RK29_AmmoOffer();
		offer.m_Cell = cell;
		SizesFor(gun, setup.FindAmmoLoad(load), magazines, offer.m_aSizes);
		offer.m_Group = GroupOf(setup, gun, source, cell, sets, magazines, offer.m_aSizes);
		if (offer.m_Group.m_aEntries.IsEmpty())
			return null;
		return offer;
	}

	//------------------------------------------------------------------------------------------------
	void SettleStart(notnull RK29_ResolvedGroup g)
	{
		if (!m_Cell.m_aStart)
			return;

		array<RK29_EntryMagazine> offered = {};
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			RK29_EntryMagazine magazine = RK29_EntryMagazine.Cast(e.m_Def);
			if (magazine)
				offered.Insert(magazine);
		}

		bool loaded = false;
		foreach (RK29_AmmoStart line : m_Cell.m_aStart)
		{
			if (!line)
				continue;
			RK29_EntryMagazine start = StartOf(line, offered);
			if (!start)
				continue;

			RK29_ResolvedEntry row = g.FindEntry(start.m_sId);
			row.m_iDefault = row.m_iDefault + line.m_iCount / start.m_iCost;
			if (!loaded)
				row.m_bDefault = true;
			loaded = true;
		}
	}

	//------------------------------------------------------------------------------------------------
	RK29_EntryMagazine StartOf(notnull RK29_AmmoStart line,
		notnull array<RK29_EntryMagazine> offered)
	{
		if (!line.m_aTypes)
			return null;

		foreach (string type : line.m_aTypes)
		{
			foreach (RK29_EMagSize size : m_aSizes)
			{
				foreach (RK29_EntryMagazine magazine : offered)
				{
					if (magazine.m_sAmmoType == type && magazine.m_eSize == size)
						return magazine;
				}
			}
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	static void SetsFor(notnull RK29_KitSetup setup, notnull RK29_WeaponDef gun, string setId,
		string factionKey, notnull array<RK29_MagazineSet> outSets)
	{
		if (setId != "")
		{
			RK29_MagazineSet named = setup.FindMagazineSet(setId);
			if (named)
				outSets.Insert(named);
			return;
		}

		ResourceName prefab = RK29_KitResolve.WeaponPrefabOfId(setup, gun.m_sId, factionKey);
		if (prefab == ResourceName.Empty)
			return;
		array<string> wells = RK29_KitCompose.WellsOf(prefab);
		setup.CollectMagazineSets(wells, "", outSets);
		if (gun.m_sMagazineColour != "")
			setup.CollectMagazineSets(wells, gun.m_sMagazineColour, outSets);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectMagazines(notnull array<RK29_MagazineSet> sets, string factionKey,
		notnull array<RK29_Magazine> outMagazines)
	{
		array<string> ids = {};
		array<int> ranks = {};
		foreach (RK29_MagazineSet magSet : sets)
		{
			if (!magSet.m_aMagazines)
				continue;

			foreach (RK29_Magazine magazine : magSet.m_aMagazines)
			{
				if (!magazine || !magazine.m_bEnabled || magazine.m_sPrefab == ResourceName.Empty)
					continue;

				int rank = RankOf(magSet, magazine, factionKey);
				if (rank == 0)
					continue;

				int at = ids.Find(magazine.EntryId());
				if (at < 0)
				{
					ids.Insert(magazine.EntryId());
					ranks.Insert(rank);
					outMagazines.Insert(magazine);
				}
				else if (rank > ranks[at])
				{
					ranks[at] = rank;
					outMagazines[at] = magazine;
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static int RankOf(notnull RK29_MagazineSet magSet, notnull RK29_Magazine magazine,
		string factionKey)
	{
		int rank = 1;
		if (magazine.m_aFactionKeys && !magazine.m_aFactionKeys.IsEmpty())
		{
			if (!magazine.m_aFactionKeys.Contains(factionKey))
				return 0;
			rank = 3;
		}
		if (magSet.m_sColour != "")
			rank++;
		return rank;
	}

	//------------------------------------------------------------------------------------------------
	protected static void SizesFor(notnull RK29_WeaponDef gun, RK29_AmmoLoad load,
		notnull array<RK29_Magazine> magazines, notnull array<RK29_EMagSize> outSizes)
	{
		array<RK29_EMagSize> asked = {};
		if (load && load.m_aSizes)
		{
			foreach (RK29_EMagSize size : load.m_aSizes)
			{
				if (HasSize(magazines, size))
					asked.Insert(size);
			}
		}

		if (!gun.m_aSizes || gun.m_aSizes.IsEmpty())
		{
			outSizes.Copy(asked);
			if (outSizes.IsEmpty())
				outSizes.Insert(RK29_EMagSize.STANDARD);
			return;
		}

		foreach (RK29_EMagSize own : gun.m_aSizes)
		{
			if (asked.Contains(own))
				outSizes.Insert(own);
		}
		if (outSizes.IsEmpty())
			outSizes.Copy(gun.m_aSizes);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HasSize(notnull array<RK29_Magazine> magazines, RK29_EMagSize size)
	{
		foreach (RK29_Magazine magazine : magazines)
		{
			if (magazine.m_eSize == size)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_ItemGroup GroupOf(notnull RK29_KitSetup setup, notnull RK29_WeaponDef gun,
		notnull RK29_GunAmmo source, notnull RK29_AmmoCell cell,
		notnull array<RK29_MagazineSet> sets, notnull array<RK29_Magazine> magazines,
		notnull array<RK29_EMagSize> sizes)
	{
		RK29_ItemGroup group = new RK29_ItemGroup();
		group.m_sId = source.GroupId();
		group.m_bEnabled = true;
		group.m_aEntries = {};
		string itemType = gun.m_sAmmoType;
		if (!sets.IsEmpty())
		{
			group.m_sDisplayName = sets[0].m_sDisplayName;
			if (sets[0].m_sItemType != "")
				itemType = sets[0].m_sItemType;
		}

		bool counted = IsCounted(sets, cell);
		if (counted)
		{
			group.m_eKind = RK29_EChoiceKind.COUNTED;
		}
		else
		{
			group.m_eKind = RK29_EChoiceKind.BUDGETED;
			group.m_iBudget = cell.m_iMax;
			group.m_iBudgetMin = cell.m_iMin;
		}

		foreach (RK29_Magazine magazine : magazines)
		{
			if (!sizes.Contains(magazine.m_eSize))
				continue;

			RK29_EntryMagazine e = new RK29_EntryMagazine();
			e.m_sId = magazine.EntryId();
			e.m_bEnabled = true;
			e.m_sPrefab = magazine.m_sPrefab;
			e.m_sType = itemType;
			e.m_sAmmoType = magazine.m_sType;
			e.m_eSize = magazine.m_eSize;
			e.m_iCost = Math.MaxInt(magazine.m_iCountsAs, 1);
			e.m_iMax = cell.m_iMax / e.m_iCost;
			if (counted)
				e.m_iMin = cell.m_iMin / e.m_iCost;

			e.m_sDisplayName = magazine.m_sDisplayName;
			RK29_AmmoType type = setup.FindAmmoType(magazine.m_sType);
			if (type)
			{
				if (e.m_sDisplayName == "")
					e.m_sDisplayName = type.m_sDisplayName;
				e.m_aTags = type.m_aTags;
			}
			group.m_aEntries.Insert(e);
		}
		return group;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsCounted(notnull array<RK29_MagazineSet> sets, notnull RK29_AmmoCell cell)
	{
		if (cell.m_iMin != 0 && cell.m_iMin != cell.m_iMax)
			return false;

		string only;
		foreach (RK29_MagazineSet magSet : sets)
		{
			if (!magSet.m_aMagazines)
				continue;
			foreach (RK29_Magazine magazine : magSet.m_aMagazines)
			{
				if (!magazine || !magazine.m_bEnabled)
					continue;
				if (only != "" && magazine.EntryId() != only)
					return false;
				only = magazine.EntryId();
			}
		}
		return true;
	}
}
