//------------------------------------------------------------------------------------------------
//! Checks on any list: its rows, start, order, budget and sides.
//------------------------------------------------------------------------------------------------
class RK29_LintLists
{
	//------------------------------------------------------------------------------------------------
	//! The resolver leaves out what does not load without a word, so this is the one place a mod left off the
	//! server or a mistyped GUID shows. It also warms RK29_Prefabs, so no offer build pays the first loads.
	static void ReportUnloadedContent(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		array<ResourceName> seen = {};
		int unloaded = 0;

		foreach (RK29_ItemAlias alias : setup.m_Aliases.m_aAll)
		{
			if (!alias || !alias.m_aPerFaction)
				continue;
			foreach (RK29_ItemAliasEntry aliasEntry : alias.m_aPerFaction)
			{
				if (aliasEntry)
					unloaded += ReportIfUnloaded(aliasEntry.m_sPrefab, "alias '" + alias.m_sAlias + "'", seen);
			}
		}

		foreach (RK29_Magazine magazine : setup.m_Magazines.m_aAll)
		{
			if (!magazine)
				continue;
			string magazineWhere = "magazine '" + magazine.m_sId + "'";
			unloaded += ReportIfUnloaded(magazine.m_sPrefab, magazineWhere, seen);
			if (!magazine.m_aColors)
				continue;
			foreach (RK29_MagazineColor painted : magazine.m_aColors)
			{
				if (painted)
					unloaded += ReportIfUnloaded(painted.m_sPrefab, magazineWhere + " in "
						+ painted.m_sColor, seen);
			}
		}

		foreach (RK29_AttachmentDef adef : setup.m_Attachments.m_aAll)
		{
			if (adef)
				unloaded += ReportIfUnloaded(adef.m_sPrefab, "attachment '" + adef.m_sId + "'", seen);
		}

		foreach (RK29_GarmentDef gdef : setup.m_Garments.m_aAll)
		{
			if (gdef)
				unloaded += ReportIfUnloaded(gdef.m_sPrefab, "garment '" + gdef.m_sId + "'", seen);
		}

		foreach (RK29_WeaponDef wdef : setup.m_Weapons.m_aAll)
		{
			if (wdef)
				unloaded += ReportIfUnloaded(wdef.m_sPrefab, "weapon '" + wdef.m_sId + "'", seen);
		}

		foreach (RK29_LintList list : run.m_aLists)
			unloaded += ReportGroupIfUnloaded(list.m_Group, list.m_sWhere, seen);

		if (unloaded > 0)
			Print(string.Format("[RK29] %1 prefab(s) the kit config names are not loaded this"
				+ " session - every entry offering one is left out of every kit. Expected when the"
				+ " mod supplying them is not on the server's mod list; otherwise the GUID is wrong",
				unloaded), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Alias and weapon rows are answered by the catalogs. A switched-off row is offered to nobody, loaded or not.
	protected static int ReportGroupIfUnloaded(RK29_ChoiceGroup g, string where,
		notnull array<ResourceName> seen)
	{
		if (!g || !g.m_bEnabled || !g.m_aEntries)
			return 0;

		int unloaded = 0;
		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (!e || !e.m_bEnabled)
				continue;
			RK29_EntryItem item = RK29_EntryItem.Cast(e);
			if (item)
				unloaded += ReportIfUnloaded(item.m_sPrefab, where + " group '" + g.m_sId + "'", seen);
		}
		return unloaded;
	}

	//------------------------------------------------------------------------------------------------
	//! 1 the first time an unloadable prefab is met, else 0.
	protected static int ReportIfUnloaded(ResourceName prefab, string where,
		notnull array<ResourceName> seen)
	{
		if (prefab == ResourceName.Empty || seen.Contains(prefab))
			return 0;
		seen.Insert(prefab);

		if (RK29_Prefabs.PrefabReadable(prefab))
			return 0;

		Print(string.Format("[RK29] not loaded, not offered - %1 (%2)", prefab, where),
			LogLevel.NORMAL);
		return 1;
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyNoneEntries(notnull RK29_LintRun run)
	{
		foreach (RK29_LintList list : run.m_aLists)
			ComplainIfNoneWrong(list.m_Group, list.m_sWhere);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNoneWrong(RK29_ChoiceGroup g, string where)
	{
		if (!g || !g.m_bEnabled || !g.m_aEntries || RK29_GearSetGroup.Cast(g))
			return;

		bool holdsNone = false;
		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			RK29_EntryNone noneEntry = RK29_EntryNone.Cast(e);
			if (!noneEntry || !noneEntry.m_bEnabled)
				continue;
			holdsNone = true;

			if (noneEntry.m_sId != "" || noneEntry.m_sDisplayName != ""
				|| noneEntry.m_bDonorOnly)
				RK29_LintReport.Complain(string.Format("%1 '%2': its None entry sets an id,"
					+ " name or donor mark - None only reads the faction keys", where, g.m_sId));
		}
		if (!holdsNone)
			return;

		RK29_ItemGroup item = RK29_ItemGroup.Cast(g);
		if (item && item.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
		{
			RK29_LintReport.Complain(string.Format("%1 '%2' is counted or budgeted, so its None"
				+ " entry does nothing - take zero of each row instead", where, g.m_sId));
			return;
		}

		if (RK29_AttachmentGroup.Cast(g) && (!g.m_aDefaultList || g.m_aDefaultList.IsEmpty()))
			RK29_LintReport.Complain(string.Format("%1 '%2' does not say what it starts on - name it in m_aDefaultList,"
				+ " \"none\" for nothing", where, g.m_sId));
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyStarts(notnull RK29_LintRun run)
	{
		foreach (RK29_LintList list : run.m_aLists)
			ComplainIfStartWrong(list.m_Group, list.m_sWhere);

		foreach (RK29_WeaponDef def : run.m_Setup.m_Weapons.m_aAll)
		{
			if (def && def.m_eType == RK29_EGunType.NONE)
				RK29_LintReport.Complain("weapon '" + def.m_sId + "' has no m_eType, which says where it is listed");
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifySorting(notnull RK29_LintRun run)
	{
		array<string> listIds = {};
		foreach (RK29_LintList list : run.m_aLists)
		{
			if (list.m_bInCatalog && list.m_Group.m_sId != "")
				listIds.Insert(list.m_Group.m_sId);
		}

		listIds.Insert(RK29_OfferBuilder.SPECIALTY_GROUP);
		VerifySectionOrder(run.m_Setup, listIds);

		foreach (RK29_LintList list : run.m_aLists)
			ComplainIfSortWrong(list.m_Group, list.m_sWhere);
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifySectionOrder(notnull RK29_KitSetup setup,
		notnull array<string> listIds)
	{
		if (!setup.m_aSectionOrder || !setup.m_aSectionOrder.Contains(RK29_KitSetup.GUN_SECTIONS))
		{
			RK29_LintReport.Complain("m_aSectionOrder in RK29_KitSetup.conf does not name '"
				+ RK29_KitSetup.GUN_SECTIONS + "', so nothing can sit above the guns");
			return;
		}

		if (setup.m_ChoiceGroups.Find(RK29_KitSetup.GUN_SECTIONS))
			RK29_LintReport.Complain("a list has the id '" + RK29_KitSetup.GUN_SECTIONS
				+ "', which m_aSectionOrder uses for the gun tiles");

		array<string> seen = {};
		foreach (string id : setup.m_aSectionOrder)
		{
			if (seen.Contains(id))
				RK29_LintReport.Complain("m_aSectionOrder names '" + id + "' twice");
			seen.Insert(id);

			if (id != RK29_KitSetup.GUN_SECTIONS && !listIds.Contains(id))
				RK29_LintReport.Complain("m_aSectionOrder names '" + id + "', which is not a list anywhere");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A sort that cannot read the rows would leave them as written without a word.
	protected static void ComplainIfSortWrong(RK29_ChoiceGroup g, string where)
	{
		if (!g || g.RefId() != "")
			return;

		string reads;
		if (g.m_eSort == RK29_ESort.GUN_TYPE && !RK29_SlotGuns.Cast(g))
			reads = "guns";
		else if (g.m_eSort == RK29_ESort.ZOOM && !RK29_AttachmentGroup.Cast(g))
			reads = "sights";
		else if (g.m_eSort == RK29_ESort.STORAGE)
			reads = "the Back clothing slot, on its own";

		if (reads != "")
			RK29_LintReport.Complain(string.Format("%1 '%2' is sorted by %3, which only reads %4", where, g.m_sId,
				typename.EnumToString(RK29_ESort, g.m_eSort), reads));
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfStartWrong(RK29_ChoiceGroup g, string where)
	{
		if (!g || g.RefId() != "")
			return;

		string place = string.Format("%1 '%2'", where, g.m_sId);
		bool names = g.m_aDefaultList && !g.m_aDefaultList.IsEmpty();
		if (g.m_aEntries)
		{
			foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
			{
				if (e)
					ComplainIfRowStartWrong(e, place + " row '" + e.Id() + "'");
			}
		}
		if (!names)
			return;

		RK29_ItemGroup item = RK29_ItemGroup.Cast(g);
		if (item && item.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
		{
			RK29_LintReport.Complain(place + " sets m_aDefaultList, but in a list of amounts the amounts say it");
			return;
		}

		foreach (string startId : g.m_aDefaultList)
		{
			if (!RK29_SlotFill.Holds(g, startId))
				RK29_LintReport.Complain(string.Format("%1 starts on '%2', which it does not hold", place, startId));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfRowStartWrong(notnull RK29_ChoiceEntryBase e, string place)
	{
		RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
		if (!gearSet || !gearSet.m_aVariants)
			return;

		array<string> variantIds = {};
		foreach (RK29_GearSetVariant v : gearSet.m_aVariants)
		{
			if (v)
				variantIds.Insert(v.m_sId);
		}

		if (!gearSet.m_aVariantDefaultList || gearSet.m_aVariantDefaultList.IsEmpty())
		{
			if (variantIds.Count() > 1)
				RK29_LintReport.Complain(place + " does not say which variant it starts on - set m_aVariantDefaultList");
			return;
		}
		foreach (string startId : gearSet.m_aVariantDefaultList)
		{
			if (!variantIds.Contains(startId))
				RK29_LintReport.Complain(string.Format("%1 starts on variant '%2', which it does not have", place,
					startId));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Faction keys are free text and a misspelt one fails silently - the entry is offered to
	//! nobody, survivable with two factions and not with four. The known set is whatever the
	//! rosters declare; an empty key means every faction.
	protected static void ComplainIfUnknownFaction(RK29_ChoiceGroup g, notnull array<string> known,
		string where)
	{
		if (!g || !g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (!e || !e.m_aFactionKeys)
				continue;

			foreach (string key : e.m_aFactionKeys)
			{
				if (key == "" || known.Contains(key))
					continue;

				RK29_LintReport.Complain(string.Format("%1 group '%2' entry '%3' names"
					+ " faction '%4', which no roster declares - it will be offered to nobody",
					where, g.m_sId, e.Id(), key));
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A misspelled side fails silently: the row is offered to nobody.
	static void VerifyFactionKeys(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		array<string> known = {};
		foreach (RK29_SideSetup side : setup.m_Sides.m_aAll)
			known.Insert(side.m_sFactionKey);

		if (known.IsEmpty())
			return;

		foreach (RK29_LintList list : run.m_aLists)
			ComplainIfUnknownFaction(list.m_Group, known, list.m_sWhere);

		foreach (RK29_ItemAlias alias : setup.m_Aliases.m_aAll)
		{
			if (!alias || !alias.m_aPerFaction)
				continue;
			array<string> aliasNamed = {};
			foreach (RK29_ItemAliasEntry e : alias.m_aPerFaction)
			{
				if (e)
					ComplainIfFactionKeysWrong(e.m_aFactionKeys, known, aliasNamed,
						"alias '" + alias.m_sAlias + "'");
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The first entry naming a side is the one read, so a later one naming it again never is.
	protected static void ComplainIfFactionKeysWrong(array<string> keys, notnull array<string> known,
		notnull array<string> named, string where)
	{
		if (!keys)
			return;

		foreach (string key : keys)
		{
			if (key == "")
				continue;

			if (!known.Contains(key))
				RK29_LintReport.Complain(string.Format("%1 names faction '%2', which no roster"
					+ " declares - that key can never be reached", where, key));
			else if (named.Contains(key))
				RK29_LintReport.Complain(string.Format("%1 names faction '%2' in two entries;"
					+ " the first wins and the second is never read for it", where, key));
			named.Insert(key);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The second copy is dropped in silence. Usually a child conf restating a row to change it: its rows join
	//! the parent's, so what the author wants is an override. One id split by m_aFactionKeys is correct.
	protected static void ComplainIfDuplicateEntries(RK29_ChoiceGroup g, string where)
	{
		if (!g || !g.m_aEntries)
			return;

		int n = g.m_aEntries.Count();
		for (int i = 0; i < n; i++)
		{
			RK29_ChoiceEntryBase a = g.m_aEntries[i];
			if (!a || !a.m_bEnabled)
				continue;
			string aid = a.Id();
			if (aid == "")
				continue;

			for (int j = i + 1; j < n; j++)
			{
				RK29_ChoiceEntryBase b = g.m_aEntries[j];
				if (!b || !b.m_bEnabled)
					continue;
				if (b.Id() != aid)
					continue;
				if (!a.SharesFaction(b))
					continue;

				RK29_LintReport.Warn(string.Format("%1 group '%2' states entry '%3'"
					+ " twice; the second is dropped. To change a count or a default, use a"
					+ " override step's m_aAdjust - a bare-brace child array MERGES with the"
					+ " parent's entries, it does not replace them",
					where, g.m_sId, aid));
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyDuplicateEntries(notnull RK29_LintRun run)
	{
		foreach (RK29_LintList list : run.m_aLists)
			ComplainIfDuplicateEntries(list.m_Group, list.m_sWhere);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectSidesReaching(notnull RK29_LintRun run, string listId,
		notnull array<string> outSides)
	{
		foreach (RK29_LintKit kit : run.m_aKits)
		{
			string side = kit.m_SideKit.FactionKey();
			if (!outSides.Contains(side) && kit.BringsList(listId))
				outSides.Insert(side);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Starts count against the budget, so a list can be over it before any pick, and then no row can be stepped,
	//! or under its minimum, and then every fresh kit is refused. Per side, since rows can name sides. Not covered:
	//! an override's m_aAdjust.
	protected static void ComplainIfBudgetUnworkable(notnull RK29_LintRun run, notnull RK29_LintList list)
	{
		string where = list.m_sWhere;
		RK29_ItemGroup g = RK29_ItemGroup.Cast(list.m_Group);
		if (!g || !g.m_bEnabled || g.m_eKind != RK29_EChoiceKind.BUDGETED || !g.m_aEntries)
			return;

		if (g.m_iBudgetMin > g.m_iBudget)
			RK29_LintReport.Complain(string.Format("%1 group '%2' authors a minimum of %3 against"
				+ " a budget of %4; nothing could ever spend that much and the floor is clamped to"
				+ " the budget at runtime", where, g.m_sId, g.m_iBudgetMin, g.m_iBudget));

		array<string> keys = {};
		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (!e || !e.m_bEnabled || !e.m_aFactionKeys)
				continue;
			foreach (string key : e.m_aFactionKeys)
			{
				if (!keys.Contains(key))
					keys.Insert(key);
			}
		}
		if (keys.IsEmpty())
			keys.Insert("");
		else
			CollectSidesReaching(run, g.m_sId, keys);

		foreach (string key : keys)
		{
			int spend = 0;
			foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
			{
				RK29_EntryItem item = RK29_EntryItem.Cast(e);
				if (!item || !item.m_bEnabled)
					continue;
				if (key != "" && item.m_aFactionKeys && !item.m_aFactionKeys.IsEmpty()
					&& !item.m_aFactionKeys.Contains(key))
					continue;
				spend += Math.MaxInt(item.m_iDefault, item.m_iMin) * item.m_iCost;
			}

			string side = key;
			if (side == "")
				side = "every faction";

			if (spend > g.m_iBudget)
			{
				RK29_LintReport.Complain(string.Format("%1 group '%2' authors defaults spending %3"
					+ " against a budget of %4 (%5); the group is over budget before any pick and no"
					+ " row of it can be stepped in either direction",
					where, g.m_sId, spend, g.m_iBudget, side));
				continue;
			}

			// against the clamped floor, so a group that already drew the pair complaint above is not
			// measured against a number the runtime will never use
			int floor = Math.MinInt(g.m_iBudgetMin, g.m_iBudget);
			if (floor > 0 && spend < floor)
				RK29_LintReport.Complain(string.Format("%1 group '%2' authors defaults spending %3"
					+ " against a minimum of %4 (%5); the kit as it starts would be refused"
					+ " at Apply", where, g.m_sId, spend, floor, side));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfMaxZero(RK29_ChoiceGroup group, string where)
	{
		RK29_ItemGroup g = RK29_ItemGroup.Cast(group);
		if (!g || !g.m_bEnabled || g.m_eKind == RK29_EChoiceKind.EXCLUSIVE || !g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			RK29_EntryItem item = RK29_EntryItem.Cast(e);
			if (!item || !item.m_bEnabled || item.m_iMax != 0)
				continue;
			RK29_LintReport.Complain(string.Format("%1 group '%2' entry '%3' has a max of 0 - clear"
				+ " its m_bEnabled, or take it out with an override's m_aContents", where, g.m_sId,
				item.Id()));
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyBudgets(notnull RK29_LintRun run)
	{
		foreach (RK29_LintList list : run.m_aLists)
		{
			ComplainIfBudgetUnworkable(run, list);
			ComplainIfMaxZero(list.m_Group, list.m_sWhere);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! An item of no known type is packed by nothing: no container of its own.
	static void VerifyItemTypes(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		array<string> seen = {};
		foreach (RK29_ItemType type : setup.m_ItemTypes.m_aAll)
		{
			if (type.m_sId == "" || seen.Contains(type.m_sId))
				RK29_LintReport.Complain(string.Format("item type '%1' has no name, or one another"
					+ " type already uses", type.m_sId));
			seen.Insert(type.m_sId);
			if (!type.m_aPreferredContainers || type.m_aPreferredContainers.IsEmpty())
				RK29_LintReport.Complain(string.Format("item type '%1' names no container",
					type.m_sId));
		}

		foreach (RK29_ItemAlias alias : setup.m_Aliases.m_aAll)
		{
			if (alias.m_sType != "")
				ComplainIfNoSuchType(setup, alias.m_sType, "item '" + alias.m_sAlias + "'");
		}

		foreach (RK29_WeaponDef def : setup.m_Weapons.m_aAll)
		{
			if (def.IsDisposable())
				ComplainIfNoSuchType(setup, def.m_sItemType, "weapon '" + def.m_sId + "'");
		}

		foreach (RK29_LintList list : run.m_aLists)
			ComplainIfRowsUntyped(run.m_Setup, list.m_Group, list.m_sWhere);
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfNoSuchType(notnull RK29_KitSetup setup, string typeId, string where)
	{
		if (!setup.m_ItemTypes.Find(typeId))
			RK29_LintReport.Complain(string.Format("%1 has the type '%2', which RK29_ItemTypes.conf"
				+ " does not have", where, typeId));
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfRowsUntyped(notnull RK29_KitSetup setup, RK29_ChoiceGroup group,
		string where)
	{
		RK29_ItemGroup g = RK29_ItemGroup.Cast(group);
		if (!g || !g.m_aEntries || RK29_GarmentAttachmentGroup.Cast(g))
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			RK29_EntryItem row = RK29_EntryItem.Cast(e);
			RK29_EntryEquipment worn = RK29_EntryEquipment.Cast(e);
			if (!row || (worn && worn.m_sSlot != ""))
				continue;

			string rowWhere = string.Format("%1 group '%2' row '%3'", where, g.m_sId,
				row.Id());
			if (row.m_sPrefab != ResourceName.Empty)
			{
				if (row.m_sType != "")
					ComplainIfNoSuchType(setup, row.m_sType, rowWhere);
				else
					RK29_LintReport.Complain(string.Format("%1 names a prefab but no m_sType",
						rowWhere));
				continue;
			}

			if (row.m_sType != "")
				RK29_LintReport.Complain(string.Format("%1 sets m_sType, which is only read beside"
					+ " an m_sPrefab", rowWhere));

			RK29_ItemAlias carried = setup.m_Aliases.Find(row.m_sAlias);
			if (row.m_sAlias != "" && (!carried || carried.m_sType == ""))
				RK29_LintReport.Complain(string.Format("%1 carries item '%2', which has no m_sType",
					rowWhere, row.m_sAlias));
		}
	}
}
