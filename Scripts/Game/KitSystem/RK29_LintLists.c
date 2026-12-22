//------------------------------------------------------------------------------------------------
//! Checks on any list: its rows, start, order, budget and sides.
//------------------------------------------------------------------------------------------------
class RK29_LintLists
{
	//------------------------------------------------------------------------------------------------
	//! Every prefab the config names that does not load this session, once each, and where it is
	//! named. The kit config may name content from any mod, dependency or not: the resolver leaves
	//! out whatever does not load (RK29_GroupResolver.IsEntryUnloaded), silently, so this list is the
	//! one place a mod left off the server's mod list - or a mistyped GUID, which looks the same -
	//! shows. Also warms RK29_KitCompose.PrefabReadable, so no offer build pays the first loads.
	static void ReportUnloadedContent(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<ResourceName> seen = {};
		int unloaded = 0;

		foreach (RK29_ItemAlias alias : setup.m_aAliases)
		{
			if (!alias || !alias.m_aPerFaction)
				continue;
			foreach (RK29_ItemAliasEntry aliasEntry : alias.m_aPerFaction)
			{
				if (aliasEntry)
					unloaded += ReportIfUnloaded(aliasEntry.m_sPrefab, "alias '" + alias.m_sAlias + "'", seen);
			}
		}

		foreach (RK29_Magazine magazine : setup.m_aMagazines)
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

		foreach (RK29_AttachmentDef adef : setup.m_aAttachments)
		{
			if (adef)
				unloaded += ReportIfUnloaded(adef.m_sPrefab, "attachment '" + adef.m_sId + "'", seen);
		}

		foreach (RK29_GarmentDef gdef : setup.m_aGarments)
		{
			if (gdef)
				unloaded += ReportIfUnloaded(gdef.m_sPrefab, "garment '" + gdef.m_sId + "'", seen);
		}

		foreach (RK29_WeaponDef wdef : setup.m_aWeaponDefs)
		{
			if (wdef)
				unloaded += ReportIfUnloaded(wdef.m_sPrefab, "weapon '" + wdef.m_sId + "'", seen);
		}

		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				unloaded += ReportGroupIfUnloaded(g, "catalog", seen);
			else if (homes[i] == RK29_LintContext.HOME_INLINE)
				unloaded += ReportGroupIfUnloaded(g, inlineWhere[i], seen);
		}

		if (unloaded > 0)
			Print(string.Format("[RK29] %1 prefab(s) the kit config names are not loaded this"
				+ " session - every entry offering one is left out of every kit. Expected when the"
				+ " mod supplying them is not on the server's mod list; otherwise the GUID is wrong",
				unloaded), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! The literal prefabs of one group's entries. Alias and weapon entries resolve
	//! through the catalogs swept above. Parked authoring is skipped - it is not offered either way.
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
	//! 1 and one line the first time an unloadable prefab is met, 0 otherwise. An empty name is not
	//! an unloaded one.
	protected static int ReportIfUnloaded(ResourceName prefab, string where,
		notnull array<ResourceName> seen)
	{
		if (prefab == ResourceName.Empty || seen.Contains(prefab))
			return 0;
		seen.Insert(prefab);

		if (RK29_KitCompose.PrefabReadable(prefab))
			return 0;

		Print(string.Format("[RK29] not loaded, not offered - %1 (%2)", prefab, where),
			LogLevel.NORMAL);
		return 1;
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyNoneEntries(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i] + " group";
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				where = "catalog";
			ComplainIfNoneWrong(g, where, said);
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 None entry mistake(s)", said.Count()),
				LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNoneWrong(RK29_ChoiceGroup g, string where,
		notnull array<string> said)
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
					+ " name or donor mark - None only reads the faction keys", where, g.m_sId), said);
		}
		if (!holdsNone)
			return;

		RK29_ItemGroup item = RK29_ItemGroup.Cast(g);
		if (item && item.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
		{
			RK29_LintReport.Complain(string.Format("%1 '%2' is counted or budgeted, so its None"
				+ " entry does nothing - take zero of each row instead", where, g.m_sId), said);
			return;
		}

		if (RK29_AttachmentGroup.Cast(g) && (!g.m_aDefaultList || g.m_aDefaultList.IsEmpty()))
			RK29_LintReport.Complain(string.Format("%1 '%2' does not say what it starts on - name it in m_aDefaultList,"
				+ " \"none\" for nothing", where, g.m_sId), said);
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyStarts(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i] + " group";
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				where = "catalog";
			ComplainIfStartWrong(g, where, said);
		}

		foreach (RK29_WeaponDef def : setup.m_aWeaponDefs)
		{
			if (def && def.m_eType == RK29_EGunType.NONE)
				RK29_LintReport.Complain("weapon '" + def.m_sId + "' has no m_eType, which says where it is listed", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifySorting(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		array<string> listIds = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			if (!g)
				continue;
			if (homes[i] == RK29_LintContext.HOME_INLINE)
				continue;
			if (g.m_sId != "")
				listIds.Insert(g.m_sId);
		}
		listIds.Insert(RK29_OfferBuilder.SPECIALTY_GROUP);
		VerifySectionOrder(setup, listIds, said);

		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i] + " group";
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				where = "catalog";
			ComplainIfSortWrong(g, where, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifySectionOrder(notnull RK29_KitSetup setup,
		notnull array<string> listIds, notnull array<string> said)
	{
		if (!setup.m_aSectionOrder || !setup.m_aSectionOrder.Contains(RK29_KitResolve.GUN_SECTIONS))
		{
			RK29_LintReport.Complain("m_aSectionOrder in RK29_KitSetup.conf does not name '"
				+ RK29_KitResolve.GUN_SECTIONS + "', so nothing can sit above the guns", said);
			return;
		}

		if (setup.FindChoiceGroup(RK29_KitResolve.GUN_SECTIONS))
			RK29_LintReport.Complain("a list has the id '" + RK29_KitResolve.GUN_SECTIONS
				+ "', which m_aSectionOrder uses for the gun tiles", said);

		array<string> seen = {};
		foreach (string id : setup.m_aSectionOrder)
		{
			if (seen.Contains(id))
				RK29_LintReport.Complain("m_aSectionOrder names '" + id + "' twice", said);
			seen.Insert(id);

			if (id != RK29_KitResolve.GUN_SECTIONS && !listIds.Contains(id))
				RK29_LintReport.Complain("m_aSectionOrder names '" + id + "', which is not a list anywhere", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A sort that cannot read the rows would leave them as written without a word.
	protected static void ComplainIfSortWrong(RK29_ChoiceGroup g, string where,
		notnull array<string> said)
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
				typename.EnumToString(RK29_ESort, g.m_eSort), reads), said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfStartWrong(RK29_ChoiceGroup g, string where,
		notnull array<string> said)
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
					ComplainIfRowStartWrong(e, place + " row '" + RK29_KitResolve.EntryIdOf(e) + "'", said);
			}
		}
		if (!names)
			return;

		RK29_ItemGroup item = RK29_ItemGroup.Cast(g);
		if (item && item.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
		{
			RK29_LintReport.Complain(place + " sets m_aDefaultList, but in a list of amounts the amounts say it", said);
			return;
		}

		foreach (string startId : g.m_aDefaultList)
		{
			if (!RK29_LintContext.HoldsId(g, startId))
				RK29_LintReport.Complain(string.Format("%1 starts on '%2', which it does not hold", place, startId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfRowStartWrong(notnull RK29_ChoiceEntryBase e, string place,
		notnull array<string> said)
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
				RK29_LintReport.Complain(place + " does not say which variant it starts on - set m_aVariantDefaultList", said);
			return;
		}
		foreach (string startId : gearSet.m_aVariantDefaultList)
		{
			if (!variantIds.Contains(startId))
				RK29_LintReport.Complain(string.Format("%1 starts on variant '%2', which it does not have", place,
					startId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Faction keys are free text and a misspelt one fails silently - the entry is offered to
	//! nobody, survivable with two factions and not with four. The known set is whatever the
	//! rosters declare; an empty key means every faction.
	protected static void ComplainIfUnknownFaction(RK29_ChoiceGroup g, notnull array<string> known,
		string where, notnull array<string> said)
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
					where, g.m_sId, RK29_KitResolve.EntryIdOf(e), key), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Every faction key an author can write: choice entries in both authoring homes, plus
	//! the alias catalog.
	static void VerifyFactionKeys(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> known = {};
		foreach (RK29_SideKit c : setup.m_aKits)
		{
			if (c && c.m_sSideFactionKey != "" && !known.Contains(c.m_sSideFactionKey))
				known.Insert(c.m_sSideFactionKey);
		}
		if (known.IsEmpty())
			return;

		array<string> said = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				where = "catalog";
			ComplainIfUnknownFaction(g, known, where, said);
		}

		foreach (RK29_ItemAlias alias : setup.m_aAliases)
		{
			if (!alias || !alias.m_aPerFaction)
				continue;
			array<string> aliasNamed = {};
			foreach (RK29_ItemAliasEntry e : alias.m_aPerFaction)
			{
				if (e)
					ComplainIfFactionKeysWrong(e.m_aFactionKeys, known, aliasNamed,
						"alias '" + alias.m_sAlias + "'", said);
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 faction key(s) match no roster or are"
				+ " named twice", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! One per-faction prefab entry's keys. named collects the keys earlier entries of the same
	//! alias already took: the resolver returns the first entry naming a faction, so a
	//! later entry naming it again is never read for that faction.
	protected static void ComplainIfFactionKeysWrong(array<string> keys, notnull array<string> known,
		notnull array<string> named, string where, notnull array<string> said)
	{
		if (!keys)
			return;

		foreach (string key : keys)
		{
			if (key == "")
				continue;

			if (!known.Contains(key))
				RK29_LintReport.Complain(string.Format("%1 names faction '%2', which no roster"
					+ " declares - that key can never be reached", where, key), said);
			else if (named.Contains(key))
				RK29_LintReport.Complain(string.Format("%1 names faction '%2' in two entries;"
					+ " the first wins and the second is never read for it", where, key), said);
			named.Insert(key);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One entry id stated twice inside a single group. ResolveGroup keeps the first and drops
	//! the rest, so the twin is absorbed in silence. Usually not a typo: bare-brace arrays in a
	//! child conf merge with the parent's entries, so restating an entry to "override" its count
	//! appends a second copy - what that author wants is an override step's m_aAdjust.
	//! Faction-aware, and it has to be: one id written twice and split by m_aFactionKeys is correct.
	protected static void ComplainIfDuplicateEntries(RK29_ChoiceGroup g, string where,
		notnull array<string> said)
	{
		if (!g || !g.m_aEntries)
			return;

		int n = g.m_aEntries.Count();
		for (int i = 0; i < n; i++)
		{
			RK29_ChoiceEntryBase a = g.m_aEntries[i];
			if (!a || !a.m_bEnabled)
				continue;
			string aid = RK29_KitResolve.EntryIdOf(a);
			if (aid == "")
				continue;

			for (int j = i + 1; j < n; j++)
			{
				RK29_ChoiceEntryBase b = g.m_aEntries[j];
				if (!b || !b.m_bEnabled)
					continue;
				if (RK29_KitResolve.EntryIdOf(b) != aid)
					continue;
				if (!RK29_KitResolve.FactionsOverlap(a, b))
					continue;

				RK29_LintReport.Warn(string.Format("%1 group '%2' states entry '%3'"
					+ " twice; the second is dropped. To change a count or a default, use a"
					+ " override step's m_aAdjust - a bare-brace child array MERGES with the"
					+ " parent's entries, it does not replace them",
					where, g.m_sId, aid), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Sweeps both authoring homes: a group can live in a catalog or inline in a gear set. A gear
	//! set's *Ref elements are skipped - the catalog sweep already read the definitions they name.
	static void VerifyDuplicateEntries(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				where = "catalog";
			ComplainIfDuplicateEntries(g, where, said);
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config WARNING - %1 duplicate entry statement(s) were"
				+ " dropped; each is a row an author wrote that the offer never shows",
				said.Count()), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectSidesReaching(notnull RK29_KitSetup setup,
		notnull map<string, ref array<string>> outSides)
	{
		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;

			array<string> reached = {};
			RK29_OfferReach.CollectReachableGroupIds(sideKit, setup, reached);
			foreach (string groupId : reached)
			{
				array<string> sides = outSides.Get(groupId);
				if (!sides)
				{
					sides = {};
					outSides.Set(groupId, sides);
				}
				if (!sides.Contains(sideKit.m_sSideFactionKey))
					sides.Insert(sideKit.m_sSideFactionKey);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Both ways an authored budget leaves a group unusable before anyone has picked anything.
	//!
	//! Over the ceiling: spend is measured with defaults standing in for unpicked rows, so the group
	//! is over budget with no picks at all, DropBlockedPicks then discards every pick of it on each
	//! rebuild, and the stepper's down-step lands back on the default - the player can neither raise
	//! nor lower a row.
	//!
	//! Under the floor: the defaults are what an untouched kit and the Standard preset carry, so a
	//! floor they do not reach refuses every fresh kit at Apply, and the player is told to raise
	//! something in a group they never touched. A floor above the ceiling is the same mistake
	//! stated twice - the runtime clamps it, the authoring is still wrong.
	//!
	//! Per faction, because a list can hold a US and a USSR "he" row and only one
	//! reaches any player. Not covered: an override's m_aAdjust moving a default or a budget per kit.
	protected static void ComplainIfBudgetUnworkable(RK29_ChoiceGroup group, string where,
		array<string> reaching, notnull array<string> said)
	{
		RK29_ItemGroup g = RK29_ItemGroup.Cast(group);
		if (!g || !g.m_bEnabled || g.m_eKind != RK29_EChoiceKind.BUDGETED || !g.m_aEntries)
			return;

		if (g.m_iBudgetMin > g.m_iBudget)
			RK29_LintReport.Complain(string.Format("%1 group '%2' authors a minimum of %3 against"
				+ " a budget of %4; nothing could ever spend that much and the floor is clamped to"
				+ " the budget at runtime", where, g.m_sId, g.m_iBudgetMin, g.m_iBudget), said);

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
		{
			keys.Insert("");
		}
		else if (reaching)
		{
			foreach (string reachedSide : reaching)
			{
				if (!keys.Contains(reachedSide))
					keys.Insert(reachedSide);
			}
		}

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
					where, g.m_sId, spend, g.m_iBudget, side), said);
				continue;
			}

			// against the clamped floor, so a group that already drew the pair complaint above is not
			// measured against a number the runtime will never use
			int floor = Math.MinInt(g.m_iBudgetMin, g.m_iBudget);
			if (floor > 0 && spend < floor)
				RK29_LintReport.Complain(string.Format("%1 group '%2' authors defaults spending %3"
					+ " against a minimum of %4 (%5); the kit as it starts would be refused"
					+ " at Apply", where, g.m_sId, spend, floor, side), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfMaxZero(RK29_ChoiceGroup group, string where,
		notnull array<string> said)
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
				RK29_KitResolve.EntryIdOf(item)), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Same authoring homes as VerifyDuplicateEntries.
	static void VerifyBudgets(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		map<string, ref array<string>> sidesOf = new map<string, ref array<string>>();
		CollectSidesReaching(setup, sidesOf);

		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				where = "catalog";
			array<string> reaching;
			if (g)
				reaching = sidesOf.Get(g.m_sId);
			ComplainIfBudgetUnworkable(g, where, reaching, said);
			ComplainIfMaxZero(g, where, said);
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 group(s) whose amounts cannot work as"
				+ " authored", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! A type that is not there packs an item by nothing: no container of its own, and the middling
	//! number for what gives way. Worn rows go to a slot and need none.
	static void VerifyItemTypes(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		array<string> seen = {};
		foreach (RK29_ItemType type : setup.m_aItemTypes)
		{
			if (type.m_sId == "" || seen.Contains(type.m_sId))
				RK29_LintReport.Complain(string.Format("item type '%1' has no name, or one another"
					+ " type already uses", type.m_sId), said);
			seen.Insert(type.m_sId);
			if (!type.m_aPreferredContainers || type.m_aPreferredContainers.IsEmpty())
				RK29_LintReport.Complain(string.Format("item type '%1' names no container",
					type.m_sId), said);
		}

		foreach (RK29_ItemAlias alias : setup.m_aAliases)
		{
			if (alias.m_sType != "")
				ComplainIfNoSuchType(setup, alias.m_sType, "item '" + alias.m_sAlias + "'", said);
		}

		foreach (RK29_WeaponDef def : setup.m_aWeaponDefs)
		{
			if (def.IsDisposable())
				ComplainIfNoSuchType(setup, def.m_sItemType, "weapon '" + def.m_sId + "'", said);
		}

		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				where = "catalog";
			ComplainIfRowsUntyped(setup, g, where, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfNoSuchType(notnull RK29_KitSetup setup, string typeId, string where,
		notnull array<string> said)
	{
		if (!setup.FindItemType(typeId))
			RK29_LintReport.Complain(string.Format("%1 has the type '%2', which RK29_ItemTypes.conf"
				+ " does not have", where, typeId), said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfRowsUntyped(notnull RK29_KitSetup setup, RK29_ChoiceGroup group,
		string where, notnull array<string> said)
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
				RK29_KitResolve.EntryIdOf(row));
			if (row.m_sPrefab != ResourceName.Empty)
			{
				if (row.m_sType != "")
					ComplainIfNoSuchType(setup, row.m_sType, rowWhere, said);
				else
					RK29_LintReport.Complain(string.Format("%1 names a prefab but no m_sType",
						rowWhere), said);
				continue;
			}

			if (row.m_sType != "")
				RK29_LintReport.Complain(string.Format("%1 sets m_sType, which is only read beside"
					+ " an m_sPrefab", rowWhere), said);

			if (row.m_sAlias != "" && setup.ResolveAliasType(row.m_sAlias) == "")
				RK29_LintReport.Complain(string.Format("%1 carries item '%2', which has no m_sType",
					rowWhere, row.m_sAlias), said);
		}
	}
}
