//------------------------------------------------------------------------------------------------
//! Checks on magazines, their groups and what each gun is offered.
//------------------------------------------------------------------------------------------------
class RK29_LintAmmo
{
	//------------------------------------------------------------------------------------------------
	static void VerifyAmmo(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		ComplainIfMagazinesWrong(setup, said);
		ComplainIfMagazineGroupsWrong(setup, said);
		ComplainIfSharedListsWrong(setup, said);
		array<string> loads = {};
		ComplainIfAmountsWrong(setup, loads, said);
		ComplainIfGunAmmoWrong(setup, said);

		array<string> askedLoads = {};
		array<string> checkedOffers = {};
		array<string> handedOut = {};
		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (sideKit)
				ComplainIfKitAmmoWrong(setup, sideKit, loads, askedLoads, checkedOffers, handedOut, said);
		}
		foreach (string load : loads)
		{
			if (!askedLoads.Contains(load))
				RK29_LintReport.Warn(string.Format("RK29_AmmoLoads.conf has amounts for load '%1', which no kit has", load),
					said);
		}
		ComplainIfSideMagazinesWrong(setup, handedOut, said);

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 ammunition mistake(s)", said.Count()),
				LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfMagazinesWrong(notnull RK29_KitSetup setup,
		notnull array<string> said)
	{
		array<string> grouped = {};
		foreach (RK29_MagazineGroup magazines : setup.m_MagazineGroups.m_aAll)
		{
			if (magazines && magazines.m_aMagazines)
				grouped.InsertAll(magazines.m_aMagazines);
		}

		array<string> seen = {};
		foreach (RK29_Magazine magazine : setup.m_Magazines.m_aAll)
		{
			if (!magazine)
				continue;
			string place = "magazine '" + magazine.m_sId + "'";
			RK29_LintReport.ComplainIfBadName(magazine.m_sId, place, said);
			RK29_LintReport.ComplainIfReserved("magazine id", magazine.m_sId, ";:|/", place, said);
			if (magazine.m_sId == RK29_EntryNone.ID)
				RK29_LintReport.Complain(place + " has the name lists use for nothing at all", said);
			if (seen.Contains(magazine.m_sId))
				RK29_LintReport.Complain(place + " is written twice", said);
			seen.Insert(magazine.m_sId);
			if (magazine.m_sPrefab == ResourceName.Empty)
				RK29_LintReport.Complain(place + " names no prefab", said);
			if (magazine.m_iCountsAs < 1)
				RK29_LintReport.Complain(place + " counts for less than one", said);
			RK29_LintLists.ComplainIfNoSuchType(setup, magazine.m_sType, place, said);
			ComplainIfColorsWrong(magazine, place, said);
			if (!grouped.Contains(magazine.m_sId))
				RK29_LintReport.Warn(place + " is in no magazine group", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfMagazineGroupsWrong(notnull RK29_KitSetup setup,
		notnull array<string> said)
	{
		array<string> named = {};
		CollectNamedGroups(setup, named);

		array<string> seen = {};
		foreach (RK29_MagazineGroup magazines : setup.m_MagazineGroups.m_aAll)
		{
			if (!magazines)
				continue;
			string place = "magazine group '" + magazines.m_sId + "'";
			RK29_LintReport.ComplainIfBadName(magazines.m_sId, place, said);
			if (seen.Contains(magazines.m_sId))
				RK29_LintReport.Complain(place + " is written twice", said);
			seen.Insert(magazines.m_sId);
			if (magazines.m_sAmmoRow != "" && !setup.m_AmmoRows.Find(magazines.m_sAmmoRow))
				RK29_LintReport.Complain(string.Format("%1 has the ammunition row '%2', which RK29_AmmoLoads.conf does not"
					+ " have", place, magazines.m_sAmmoRow), said);
			ComplainIfGroupMagazinesWrong(setup, magazines, place, said);
			if (!named.Contains(magazines.m_sId))
				RK29_LintReport.Warn(place + " is named by no roster or shared list, so nobody gets it", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectNamedGroups(notnull RK29_KitSetup setup, notnull array<string> outNamed)
	{
		foreach (RK29_SideKit sideKit : setup.m_Kits.m_aAll)
		{
			if (!sideKit || !sideKit.m_Side.m_aMagazines)
				continue;
			foreach (RK29_SideMagazines magazines : sideKit.m_Side.m_aMagazines)
			{
				if (!magazines)
					continue;
				outNamed.Insert(magazines.m_sGroup);
				CollectChangedGroups(magazines.m_aRoleChanges, outNamed);
			}
		}
		foreach (RK29_MagazineList shared : setup.m_MagazineLists.m_aAll)
		{
			if (shared && shared.m_aGroups)
				outNamed.InsertAll(shared.m_aGroups);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectChangedGroups(array<ref RK29_RoleMagazines> changes,
		notnull array<string> outNamed)
	{
		if (!changes)
			return;

		foreach (RK29_RoleMagazines change : changes)
		{
			if (change)
				outNamed.Insert(change.m_sGroup);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSharedListsWrong(notnull RK29_KitSetup setup,
		notnull array<string> said)
	{
		array<string> seen = {};
		foreach (RK29_MagazineList shared : setup.m_MagazineLists.m_aAll)
		{
			if (!shared)
				continue;
			string place = "shared magazine list '" + shared.m_sId + "'";
			RK29_LintReport.ComplainIfBadName(shared.m_sId, place, said);
			if (seen.Contains(shared.m_sId))
				RK29_LintReport.Complain(place + " is written twice", said);
			seen.Insert(shared.m_sId);
			if (setup.m_MagazineGroups.Find(shared.m_sId))
				RK29_LintReport.Complain(place + " has the name of a magazine group, so rosters cannot name that group", said);
			if (!shared.m_aGroups || shared.m_aGroups.IsEmpty())
			{
				RK29_LintReport.Complain(place + " holds no group", said);
				continue;
			}
			foreach (string id : shared.m_aGroups)
			{
				if (!setup.m_MagazineGroups.Find(id))
					RK29_LintReport.Complain(string.Format("%1 names group '%2', which the file does not have", place, id), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfGroupMagazinesWrong(notnull RK29_KitSetup setup,
		notnull RK29_MagazineGroup magazines, string place, notnull array<string> said)
	{
		if (!magazines.m_aMagazines || magazines.m_aMagazines.IsEmpty())
		{
			RK29_LintReport.Complain(place + " holds no magazine", said);
			return;
		}

		array<string> held = {};
		array<string> offered = {};
		foreach (string id : magazines.m_aMagazines)
		{
			RK29_Magazine magazine = setup.m_Magazines.Find(id);
			if (!magazine)
				RK29_LintReport.Complain(string.Format("%1 names magazine '%2', which the file does not have", place, id), said);
			else if (held.Contains(id))
				RK29_LintReport.Complain(string.Format("%1 names magazine '%2' twice", place, id), said);
			else if (magazine.IsOffered())
				offered.Insert(id);
			held.Insert(id);
		}

		string loaded = magazines.m_sLoaded;
		if (loaded == "" && !offered.IsEmpty())
			loaded = offered[0];
		if (loaded != "" && !offered.Contains(loaded))
			RK29_LintReport.Complain(string.Format("%1 loads '%2', which it does not offer", place, loaded), said);
		if (magazines.m_sExtra != "" && !offered.Contains(magazines.m_sExtra))
			RK29_LintReport.Complain(string.Format("%1 has the extra '%2', which it does not offer", place,
				magazines.m_sExtra), said);
		else if (magazines.m_sExtra != "" && magazines.m_sExtra == loaded)
			RK29_LintReport.Complain(string.Format("%1 has '%2' as both the loaded and the extra one - leave m_sExtra"
				+ " empty", place, loaded), said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfColorsWrong(notnull RK29_Magazine magazine, string where,
		notnull array<string> said)
	{
		if (!magazine.m_aColors)
			return;

		array<string> seen = {};
		foreach (RK29_MagazineColor painted : magazine.m_aColors)
		{
			if (!painted)
				continue;
			if (painted.m_sColor == "" || painted.m_sPrefab == ResourceName.Empty)
				RK29_LintReport.Complain(where + " has a color without a name or a prefab", said);
			else if (seen.Contains(painted.m_sColor))
				RK29_LintReport.Complain(string.Format("%1 has the color '%2' twice", where, painted.m_sColor), said);
			seen.Insert(painted.m_sColor);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfAmountsWrong(notnull RK29_KitSetup setup,
		notnull array<string> outLoads, notnull array<string> said)
	{
		array<string> seenRows = {};
		foreach (RK29_AmmoRow row : setup.m_AmmoRows.m_aAll)
		{
			if (!row)
				continue;
			string place = "ammunition row '" + row.m_sId + "'";
			RK29_LintReport.ComplainIfBadName(row.m_sId, place, said);
			if (seenRows.Contains(row.m_sId))
				RK29_LintReport.Complain(place + " is written twice", said);
			seenRows.Insert(row.m_sId);
			if (setup.m_ChoiceGroups.Find(RK29_AmmoRow.GroupIdOf(row.m_sId)))
				RK29_LintReport.Complain(string.Format("%1 makes the list '%2', which a catalog also has", place,
					RK29_AmmoRow.GroupIdOf(row.m_sId)), said);
			if (!row.m_aCells || row.m_aCells.IsEmpty())
			{
				RK29_LintReport.Complain(place + " has no amounts", said);
				continue;
			}

			array<string> seenCells = {};
			foreach (RK29_AmmoCell cell : row.m_aCells)
			{
				if (!cell)
					continue;
				string where = place + " load '" + cell.m_sLoad + "'";
				RK29_LintReport.ComplainIfBadName(cell.m_sLoad, where, said);
				if (seenCells.Contains(cell.m_sLoad))
					RK29_LintReport.Complain(where + " is written twice", said);
				seenCells.Insert(cell.m_sLoad);
				if (!outLoads.Contains(cell.m_sLoad))
					outLoads.Insert(cell.m_sLoad);
				ComplainIfCellWrong(cell, where, said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfCellWrong(notnull RK29_AmmoCell cell, string where,
		notnull array<string> said)
	{
		if (cell.m_iMin < 0 || cell.m_iMax < cell.m_iMin)
			RK29_LintReport.Complain(string.Format("%1 has a max of %2 and a min of %3", where, cell.m_iMax, cell.m_iMin), said);
		if (cell.m_iLoaded < 0 || cell.m_iExtra < 0)
			RK29_LintReport.Complain(where + " starts with less than none", said);
		if (cell.m_iExtra > 0 && cell.m_iLoaded < 1)
			RK29_LintReport.Complain(where + " starts with extra magazines and no loaded one", said);
		if (cell.StartCount() < cell.m_iMin || cell.StartCount() > cell.m_iMax)
			RK29_LintReport.Complain(string.Format("%1 starts with %2, outside its own min %3 and max %4", where,
				cell.StartCount(), cell.m_iMin, cell.m_iMax), said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfGunAmmoWrong(notnull RK29_KitSetup setup,
		notnull array<string> said)
	{
		array<string> colors = {};
		foreach (RK29_Magazine magazine : setup.m_Magazines.m_aAll)
		{
			if (!magazine || !magazine.m_aColors)
				continue;
			foreach (RK29_MagazineColor painted : magazine.m_aColors)
			{
				if (painted && !colors.Contains(painted.m_sColor))
					colors.Insert(painted.m_sColor);
			}
		}

		foreach (RK29_WeaponDef gun : setup.m_Weapons.m_aAll)
		{
			if (!gun)
				continue;
			string place = "weapon '" + gun.m_sId + "'";
			if (gun.m_sMagazineColor != "" && !colors.Contains(gun.m_sMagazineColor))
				RK29_LintReport.Complain(string.Format("%1 prefers magazine color '%2', which no magazine has",
					place, gun.m_sMagazineColor), said);
			if (gun.m_sAmmoRow != "" && !setup.m_AmmoRows.Find(gun.m_sAmmoRow))
				RK29_LintReport.Complain(string.Format("%1 has the ammunition row '%2', which RK29_AmmoLoads.conf"
					+ " does not have", place, gun.m_sAmmoRow), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSideMagazinesWrong(notnull RK29_KitSetup setup,
		notnull array<string> handedOut, notnull array<string> said)
	{
		array<string> sides = {};
		foreach (RK29_SideKit sideKit : setup.m_Kits.m_aAll)
		{
			if (!sideKit || !sideKit.m_Side.m_aMagazines || sides.Contains(sideKit.FactionKey()))
				continue;
			sides.Insert(sideKit.FactionKey());

			array<string> everyone = {};
			foreach (RK29_SideMagazines magazines : sideKit.m_Side.m_aMagazines)
			{
				if (magazines)
					setup.SpreadMagazines(magazines.m_sGroup, everyone);
			}

			string place = string.Format("side '%1' m_aMagazines", sideKit.FactionKey());
			array<string> seen = {};
			foreach (string id : everyone)
			{
				if (!setup.m_MagazineGroups.Find(id))
					RK29_LintReport.Complain(string.Format("%1 names '%2', which is no group or shared list of"
						+ " RK29_Magazines.conf", place, id), said);
				else if (seen.Contains(id))
					RK29_LintReport.Complain(string.Format("%1 has group '%2' more than once, by name or in a shared list",
						place, id), said);
				else if (!setup.SharedListOf(id) && !handedOut.Contains(sideKit.FactionKey() + "|" + id))
					RK29_LintReport.Warn(string.Format("%1 names group '%2', which no gun of this side is given", place, id), said);
				seen.Insert(id);
			}

			foreach (RK29_SideMagazines changed : sideKit.m_Side.m_aMagazines)
			{
				if (changed)
					ComplainIfRoleMagazinesWrong(setup, sideKit.FactionKey(), changed,
						string.Format("%1 '%2'", place, changed.m_sGroup), everyone, handedOut, said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfRoleMagazinesWrong(notnull RK29_KitSetup setup, string factionKey,
		notnull RK29_SideMagazines line, string place, notnull array<string> everyone,
		notnull array<string> handedOut, notnull array<string> said)
	{
		if (!line.m_aRoleChanges)
			return;

		foreach (RK29_RoleMagazines change : line.m_aRoleChanges)
		{
			if (!change)
				continue;
			if (change.m_eChange == RK29_EMagazineChange.REPLACE && setup.m_MagazineLists.Find(line.m_sGroup))
				RK29_LintReport.Complain(place + " is a shared list, and REPLACE would take all of it away - name the"
					+ " group to replace on a line of its own", said);
			if (change.m_sRole == "" && change.m_sGun == "")
				RK29_LintReport.Complain(string.Format("%1 gives nobody the group '%2' - give it a role or a gun", place,
					change.m_sGroup), said);
			else if (change.m_sRole != "" && !RK29_LintContext.SideHasRole(setup, factionKey, change.m_sRole))
				RK29_LintReport.Complain(string.Format("%1 names role '%2', which no kit of this side has", place,
					change.m_sRole), said);
			else if (change.m_sGun != "" && !RK29_LintContext.NamesAGun(setup, change.m_sGun))
				RK29_LintReport.Complain(string.Format("%1 names '%2', %3", place, change.m_sGun,
					RK29_LintContext.WhyUnknown(setup, change.m_sGun, RK29_LintAttachments.FIT_GUNS)), said);
			else if (!setup.m_MagazineGroups.Find(change.m_sGroup))
				RK29_LintReport.Complain(string.Format("%1 gives '%2' the group '%3', which is not in RK29_Magazines.conf",
					place, change.Describe(), change.m_sGroup), said);
			else if (change.m_eChange == RK29_EMagazineChange.APPEND && everyone.Contains(change.m_sGroup))
				RK29_LintReport.Complain(string.Format("%1 gives '%2' the group '%3', which every role of this side has"
					+ " already", place, change.Describe(), change.m_sGroup), said);
			else if (!handedOut.Contains(ChangeKey(factionKey, line, change)))
				RK29_LintReport.Warn(string.Format("%1 gives '%2' the group '%3', and no gun ends up with it - none"
					+ " of them takes it, or other entries name them more closely", place,
					change.Describe(), change.m_sGroup), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string ChangeKey(string factionKey, notnull RK29_SideMagazines line,
		notnull RK29_RoleMagazines change)
	{
		return factionKey + "|" + line.m_sGroup + "|" + change.Describe() + "|" + change.m_sGroup;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfChangesMixed(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull RK29_WeaponDef gun,
		notnull array<RK29_MagazineGroup> given, notnull array<string> outHandedOut,
		notnull array<string> said)
	{
		foreach (RK29_SideMagazines line : sideKit.m_Side.m_aMagazines)
		{
			if (!line)
				continue;

			array<RK29_RoleMagazines> deciding = {};
			line.CollectDeciding(setup, sideKit.Role(), gun.m_sId, deciding);
			if (RK29_SideMagazines.HasKind(deciding, RK29_EMagazineChange.REPLACE)
				&& RK29_SideMagazines.HasKind(deciding, RK29_EMagazineChange.APPEND))
				RK29_LintReport.Complain(string.Format("side '%1' m_aMagazines '%2' both replaces and appends for '%3' -"
					+ " make them all REPLACE, or all APPEND to keep '%2'", sideKit.FactionKey(),
					line.m_sGroup, deciding[0].Describe()), said);

			foreach (RK29_RoleMagazines change : deciding)
			{
				string handed = ChangeKey(sideKit.FactionKey(), line, change);
				if (given.Contains(setup.m_MagazineGroups.Find(change.m_sGroup)) && !outHandedOut.Contains(handed))
					outHandedOut.Insert(handed);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfKitAmmoWrong(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull array<string> loads, notnull array<string> outAskedLoads,
		notnull array<string> outChecked, notnull array<string> outHandedOut, notnull array<string> said)
	{
		RK29_OfferContext ctx = RK29_OfferContext.EveryTagOn(sideKit, setup);
		if (!ctx.m_Kit)
			return;

		string load = ctx.Load();
		if (!loads.Contains(load))
		{
			RK29_LintReport.Complain(string.Format("kit '%1' has the ammunition load '%2', which no row of"
				+ " RK29_AmmoLoads.conf has", sideKit.m_sKitName, load), said);
			return;
		}
		outAskedLoads.Insert(load);

		string role = sideKit.Role();
		RK29_TagsOff withheld = new RK29_TagsOff();
		RK29_KitTags.CollectOffIn(setup, null, sideKit.FactionKey(), role, withheld);

		array<ref RK29_ResolvedGroup> own = {};
		RK29_OfferBuilder.CollectOwnGroups(ctx, own);
		map<string, int> slotOf = new map<string, int>();
		foreach (int slot, RK29_ResolvedGroup g : own)
		{
			if (!g || !g.IsWeaponGroup())
				continue;
			foreach (RK29_ResolvedEntry e : g.m_aEntries)
			{
				RK29_EntryWeapon entry = RK29_EntryWeapon.Cast(e.m_Def);
				if (!entry)
					continue;
				RK29_WeaponDef gun = setup.m_Weapons.Find(entry.m_sWeapon);
				if (!gun)
					continue;

				string key = gun.m_sId + "|" + load + "|" + sideKit.FactionKey() + "|" + role;
				if (!outChecked.Contains(key))
				{
					outChecked.Insert(key);
					ComplainIfOfferWrong(setup, sideKit, gun, load, withheld, outHandedOut, said);
				}
				ComplainIfRowShared(setup, sideKit, gun, slot, slotOf, said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfRowShared(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull RK29_WeaponDef gun, int slot,
		notnull map<string, int> slotOf, notnull array<string> said)
	{
		array<string> rows = {};
		RK29_AmmoOffer.RowsOf(setup, sideKit, gun, rows);
		foreach (string row : rows)
		{
			int other;
			if (!slotOf.Find(row, other))
				slotOf.Set(row, slot);
			else if (other != slot)
				RK29_LintReport.Complain(string.Format("kit '%1' has guns with the ammunition row '%2' in two weapon"
					+ " slots - with both picked, only the first gets any", sideKit.m_sKitName, row), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfOfferWrong(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull RK29_WeaponDef gun, string load,
		notnull RK29_TagsOff withheld, notnull array<string> outHandedOut, notnull array<string> said)
	{
		ResourceName prefab = setup.WeaponPrefab(gun.m_sId);
		if (!RK29_Prefabs.PrefabReadable(prefab))
			return;

		array<RK29_MagazineGroup> given = {};
		RK29_AmmoOffer.GroupsOf(setup, sideKit, gun, given);
		foreach (RK29_MagazineGroup magazines : given)
		{
			string handed = sideKit.FactionKey() + "|" + magazines.m_sId;
			if (!outHandedOut.Contains(handed))
				outHandedOut.Insert(handed);
			ComplainIfSharedOverlaps(setup, sideKit, gun, magazines, given, said);
		}
		if (sideKit.m_Side.m_aMagazines)
			ComplainIfChangesMixed(setup, sideKit, gun, given, outHandedOut, said);

		map<string, string> rowOf = new map<string, string>();
		array<string> rows = {};
		RK29_AmmoOffer.RowsOf(setup, sideKit, gun, rows);
		foreach (string rowId : rows)
		{
			RK29_AmmoRow row = setup.m_AmmoRows.Find(rowId);
			if (!row)
				continue;

			string place = string.Format("weapon '%1' row '%2' load '%3' side '%4'", gun.m_sId, rowId,
				load, sideKit.FactionKey());
			RK29_AmmoCell cell = row.CellFor(load);
			if (!cell)
			{
				RK29_LintReport.Complain(place + ": the row has amounts for neither that load nor normal", said);
				continue;
			}
			if (cell.m_iMax <= 0)
				continue;
			if (cell.m_iMin < 1 && RK29_ChungusShotgunLoader.Cast(gun.m_Loader))
				RK29_LintReport.Complain(place + ": a kit may carry no shells, and this gun's loader needs one", said);

			RK29_AmmoOffer offer = RK29_AmmoOffer.Make(setup, sideKit, gun, rowId, load);
			if (!offer)
			{
				RK29_LintReport.Complain(place + ": none of the side's magazine groups fits this gun",
					said);
				continue;
			}
			ComplainIfOfferedRowsWrong(offer, gun, prefab, place, rowOf, said);
			ComplainIfAllWithheld(setup, offer, withheld, place, said);
			ComplainIfStartUneven(offer, place, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSharedOverlaps(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull RK29_WeaponDef gun, notnull RK29_MagazineGroup magazines,
		notnull array<RK29_MagazineGroup> given, notnull array<string> said)
	{
		RK29_MagazineList shared = setup.SharedListOf(magazines.m_sId);
		if (!shared)
			return;

		array<string> forRoles = {};
		foreach (RK29_SideMagazines line : sideKit.m_Side.m_aMagazines)
		{
			if (!line)
				continue;
			CollectChangedGroups(line.m_aRoleChanges, forRoles);
		}

		foreach (RK29_MagazineGroup other : given)
		{
			if (other != magazines && !forRoles.Contains(other.m_sId) && other.RowFor(gun) == magazines.RowFor(gun))
				RK29_LintReport.Complain(string.Format("side '%1' weapon '%2' gets group '%3' from shared list '%4' and"
					+ " group '%5' on top - take '%3' out of the shared list and name it in the rosters"
					+ " that want it", sideKit.FactionKey(), gun.m_sId, magazines.m_sId, shared.m_sId,
					other.m_sId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfOfferedRowsWrong(notnull RK29_AmmoOffer offer,
		notnull RK29_WeaponDef gun, ResourceName prefab, string place,
		notnull map<string, string> rowOf, notnull array<string> said)
	{
		foreach (RK29_ChoiceEntryBase e : offer.m_Group.m_aEntries)
		{
			RK29_EntryItem magazine = RK29_EntryItem.Cast(e);
			if (!magazine)
				continue;

			string other;
			if (rowOf.Find(magazine.m_sId, other))
				RK29_LintReport.Complain(string.Format("%1: '%2' is also in the gun's row '%3' - the loaded round is"
					+ " known by that name alone", place, magazine.m_sId, other), said);
			else
				rowOf.Set(magazine.m_sId, offer.m_sRow);
			if (magazine.m_iMax < 1)
				RK29_LintReport.Complain(string.Format("%1: '%2' counts for more than the whole allowance", place,
					magazine.m_sId), said);
			if (gun.IsDisposable() || !RK29_Prefabs.PrefabReadable(magazine.m_sPrefab))
				continue;

			RK29_ELoadedSeat seat = RK29_MagazineFacts.DeriveLoadedSeat(prefab, magazine.m_sPrefab);
			if (seat == RK29_ELoadedSeat.NONE)
				RK29_LintReport.Complain(string.Format("%1: '%2' does not fit the gun, so it does not belong in the group"
					+ " it is in", place, magazine.m_sId), said);
			else if (seat == RK29_ELoadedSeat.UNDERBARREL && offer.m_sRow == gun.m_sAmmoRow)
				RK29_LintReport.Complain(string.Format("%1: '%2' goes in the gun's launcher, so its group needs an"
					+ " m_sAmmoRow of its own", place, magazine.m_sId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfAllWithheld(notnull RK29_KitSetup setup,
		notnull RK29_AmmoOffer offer, notnull RK29_TagsOff withheld, string place,
		notnull array<string> said)
	{
		foreach (RK29_ChoiceEntryBase e : offer.m_Group.m_aEntries)
		{
			array<string> tags = {};
			RK29_KitTags.TagsOf(setup, null, e, tags);
			if (!withheld.Withholds(tags))
				return;
		}
		RK29_LintReport.Complain(place + ": a tag that is off at start keeps every magazine of it away", said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfStartUneven(notnull RK29_AmmoOffer offer, string place,
		notnull array<string> said)
	{
		RK29_EntryItem loaded;
		RK29_EntryItem extra;
		foreach (RK29_ChoiceEntryBase e : offer.m_Group.m_aEntries)
		{
			RK29_EntryItem magazine = RK29_EntryItem.Cast(e);
			if (!magazine)
				continue;
			if (magazine.m_sId == offer.m_sLoaded || (offer.m_sLoaded == "" && !loaded))
				loaded = magazine;
			if (magazine.m_sId == offer.m_sExtra)
				extra = magazine;
		}

		int count = offer.m_Cell.StartCount();
		if (extra && extra != loaded)
		{
			count = offer.m_Cell.m_iLoaded;
			ComplainIfUneven(offer.m_Cell.m_iExtra, extra, place, said);
		}
		if (loaded)
			ComplainIfUneven(count, loaded, place, said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfUneven(int count, notnull RK29_EntryItem magazine, string place,
		notnull array<string> said)
	{
		if (magazine.m_iCost > 1 && count % magazine.m_iCost != 0)
			RK29_LintReport.Complain(string.Format("%1: it starts with %2 of '%3', which counts for %4 each", place, count,
				magazine.m_sId, magazine.m_iCost), said);
	}
}
