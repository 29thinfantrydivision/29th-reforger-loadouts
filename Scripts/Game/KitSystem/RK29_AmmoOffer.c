//------------------------------------------------------------------------------------------------
class RK29_AmmoOffer
{
	static const string SPARE_LIST_NAME = "Rockets";

	string m_sRow;
	ref RK29_ItemGroup m_Group;
	RK29_AmmoCell m_Cell;
	string m_sLoaded;
	string m_sExtra;

	//------------------------------------------------------------------------------------------------
	static void RowsOf(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull RK29_WeaponDef gun, notnull array<string> outRows)
	{
		if (gun.m_sAmmoRow == "")
			return;
		outRows.Insert(gun.m_sAmmoRow);
		if (gun.IsDisposable())
			return;

		array<RK29_MagazineGroup> fitting = {};
		GroupsOf(setup, cls, gun, fitting);
		array<string> fittingRows = {};
		foreach (RK29_MagazineGroup magazines : fitting)
		{
			fittingRows.Insert(magazines.RowFor(gun));
		}
		foreach (RK29_AmmoRow row : setup.m_aAmmoRows)
		{
			if (fittingRows.Contains(row.m_sId) && !outRows.Contains(row.m_sId))
				outRows.Insert(row.m_sId);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void GroupsOf(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull RK29_WeaponDef gun, notnull array<RK29_MagazineGroup> outGroups)
	{
		if (gun.IsDisposable())
			return;

		ResourceName prefab = RK29_KitResolve.WeaponPrefabOfId(setup, gun.m_sId, cls.m_sSideFactionKey);
		if (prefab == ResourceName.Empty)
			return;

		foreach (string id : setup.MagazineGroupsOf(cls, gun.m_sId))
		{
			RK29_MagazineGroup magazines = setup.FindMagazineGroup(id);
			if (magazines && !outGroups.Contains(magazines) && magazines.Fits(setup, prefab))
				outGroups.Insert(magazines);
		}
	}

	//------------------------------------------------------------------------------------------------
	static RK29_AmmoOffer Make(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull RK29_WeaponDef gun, string rowId, string load)
	{
		RK29_AmmoRow row = setup.FindAmmoRow(rowId);
		if (!row)
			return null;
		RK29_AmmoCell cell = row.CellFor(load);
		if (!cell || cell.m_iMax <= 0)
			return null;

		RK29_AmmoOffer offer = new RK29_AmmoOffer();
		offer.m_sRow = rowId;
		offer.m_Cell = cell;
		offer.m_Group = new RK29_ItemGroup();
		offer.m_Group.m_sId = RK29_AmmoRow.GroupIdOf(rowId);
		offer.m_Group.m_bEnabled = true;
		offer.m_Group.m_aEntries = {};
		if (gun.IsDisposable())
			offer.AddSpare(setup, cls, gun);
		else
			offer.AddMagazines(setup, cls, gun);
		if (offer.m_Group.m_aEntries.IsEmpty())
			return null;

		offer.SettleKind();
		return offer;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddSpare(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull RK29_WeaponDef gun)
	{
		ResourceName prefab = RK29_KitResolve.WeaponPrefabOfId(setup, gun.m_sId, cls.m_sSideFactionKey);
		if (prefab == ResourceName.Empty)
			return;

		m_Group.m_sDisplayName = SPARE_LIST_NAME;
		m_sLoaded = gun.m_sId;
		AddEntry(gun.m_sId, prefab, gun.m_sAmmoType, 1, "", gun.m_aTags);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddMagazines(notnull RK29_KitSetup setup, notnull RK29_ClassSetup cls,
		notnull RK29_WeaponDef gun)
	{
		array<RK29_MagazineGroup> fitting = {};
		GroupsOf(setup, cls, gun, fitting);
		array<string> held = {};
		foreach (RK29_MagazineGroup magazines : fitting)
		{
			if (!magazines.m_aMagazines || magazines.RowFor(gun) != m_sRow)
				continue;

			if (held.IsEmpty())
			{
				m_Group.m_sDisplayName = magazines.m_sDisplayName;
				m_sLoaded = magazines.m_sLoaded;
			}
			if (m_sExtra == "")
				m_sExtra = magazines.m_sExtra;
			string itemType = magazines.m_sItemType;
			if (itemType == "")
				itemType = gun.m_sAmmoType;

			foreach (string id : magazines.m_aMagazines)
			{
				RK29_Magazine magazine = setup.FindMagazine(id);
				if (!magazine || !magazine.IsOffered() || held.Contains(id))
					continue;
				held.Insert(id);
				AddEntry(id, magazine.PrefabIn(gun.m_sMagazineColour), itemType,
					Math.MaxInt(magazine.m_iCountsAs, 1), magazine.m_sDisplayName, magazine.m_aTags);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void AddEntry(string id, ResourceName prefab, string itemType, int countsAs,
		string displayName, array<string> tags)
	{
		RK29_EntryItem e = new RK29_EntryItem();
		e.m_sId = id;
		e.m_bEnabled = true;
		e.m_sPrefab = prefab;
		e.m_sType = itemType;
		e.m_iCost = countsAs;
		e.m_iMax = m_Cell.m_iMax / countsAs;
		e.m_sDisplayName = displayName;
		e.m_aTags = tags;
		m_Group.m_aEntries.Insert(e);
	}

	//------------------------------------------------------------------------------------------------
	protected void SettleKind()
	{
		bool floorBelowMax = m_Cell.m_iMin != 0 && m_Cell.m_iMin != m_Cell.m_iMax;
		if (floorBelowMax || m_Group.m_aEntries.Count() > 1)
		{
			m_Group.m_eKind = RK29_EChoiceKind.BUDGETED;
			m_Group.m_iBudget = m_Cell.m_iMax;
			m_Group.m_iBudgetMin = m_Cell.m_iMin;
			return;
		}

		m_Group.m_eKind = RK29_EChoiceKind.COUNTED;
		RK29_EntryItem only = RK29_EntryItem.Cast(m_Group.m_aEntries[0]);
		only.m_iMin = m_Cell.m_iMin / only.m_iCost;
	}

	//------------------------------------------------------------------------------------------------
	void SettleStart(notnull RK29_ResolvedGroup g)
	{
		if (m_Cell.StartCount() < 1)
			return;

		RK29_ResolvedEntry loaded = LoadedOf(g);
		if (!loaded)
			return;
		RK29_ResolvedEntry extra = ExtraOf(g, loaded);

		int count = m_Cell.m_iLoaded;
		if (extra)
			extra.m_iDefault = m_Cell.m_iExtra / CostOf(extra);
		else
			count = m_Cell.StartCount();
		loaded.m_iDefault = count / CostOf(loaded);
		loaded.m_bDefault = true;
	}

	//------------------------------------------------------------------------------------------------
	RK29_ResolvedEntry LoadedOf(notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry named = g.FindEntry(m_sLoaded);
		if (m_sLoaded != "" && named)
			return named;

		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && RK29_EntryItem.Cast(e.m_Def))
				return e;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	RK29_ResolvedEntry ExtraOf(notnull RK29_ResolvedGroup g, RK29_ResolvedEntry loaded)
	{
		if (m_sExtra == "")
			return null;
		RK29_ResolvedEntry named = g.FindEntry(m_sExtra);
		if (named == loaded)
			return null;
		return named;
	}

	//------------------------------------------------------------------------------------------------
	static int CostOf(notnull RK29_ResolvedEntry e)
	{
		RK29_EntryItem item = RK29_EntryItem.Cast(e.m_Def);
		if (!item)
			return 1;
		return Math.MaxInt(item.m_iCost, 1);
	}
}
