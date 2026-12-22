//------------------------------------------------------------------------------------------------
//! Checks on gear sets and their variants.
//------------------------------------------------------------------------------------------------
class RK29_LintGearSets
{
	//------------------------------------------------------------------------------------------------
	//! Every gear set group: what the resolver would read wrong without a word.
	//! The set's own inline groups get the ordinary group checks (budgets, wire ids, duplicates,
	//! faction keys, unloaded prefabs) through CollectInlineGroups; this is what only a set can get
	//! wrong.
	static void VerifyGearSets(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes)
	{
		array<string> said = {};
		array<string> warned = {};
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				ComplainIfGearSetGroupWrong(setup, g, "catalog", warned, said);
		}

		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
			ComplainIfSetGroupIdsCollide(setup, sideKit, said);

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 gear set authoring mistake(s)",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! One pick list of gear sets. Inline group ids are checked across the whole list, not per set:
	//! the picks the menu clears on a switch, and the targets overrides name, are keyed by group id
	//! alone, so two sets writing one id inline would answer for each other. Collisions with the
	//! kit's own groups are ComplainIfSetGroupIdsCollide's.
	protected static void ComplainIfGearSetGroupWrong(notnull RK29_KitSetup setup, RK29_ChoiceGroup g,
		string where, notnull array<string> warned, notnull array<string> said)
	{
		if (!g || !RK29_GearSetGroup.Cast(g) || !g.m_bEnabled || !g.m_aEntries)
			return;

		map<string, string> inlineOwners = new map<string, string>();
		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (!e || !e.m_bEnabled)
				continue;

			RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
			if (!gearSet)
			{
				RK29_LintReport.Complain(string.Format("gear set group '%1' (%2) holds an entry that"
					+ " is not a gear set - it can never issue anything", g.m_sId, where), said);
				continue;
			}
			if (gearSet.m_sId == "")
			{
				RK29_LintReport.Complain(string.Format("gear set in '%1' (%2) has no id - its"
					+ " variant pick cannot be addressed", g.m_sId, where), said);
				continue;
			}

			string place = "gear set '" + gearSet.m_sId + "' (" + where + ")";
			array<string> ownIds = {};
			ComplainIfGearSetGroupsWrong(setup, gearSet, place, inlineOwners, ownIds, said);
			ComplainIfVariantsWrong(setup, gearSet, place, ownIds, said);

			string variantId = RK29_KitResolve.GearSetVariantIdOf(gearSet.m_sId);
			if (gearSet.m_aVariants && !gearSet.m_aVariants.IsEmpty() && setup.FindChoiceGroup(variantId))
				RK29_LintReport.Warn(string.Format("%1: its variant pick '%2' is also a"
					+ " catalog group id - rename the set", place, variantId), warned);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The set's own group list: each element resolvable, named, and an ordinary carried-item group.
	//! `outIds` gets the id each element is offered under, for the variant checks.
	protected static void ComplainIfGearSetGroupsWrong(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, string place, notnull map<string, string> inlineOwners,
		notnull array<string> outIds, notnull array<string> said)
	{
		if (!gearSet.m_aGroups || gearSet.m_aGroups.IsEmpty())
		{
			RK29_LintReport.Complain(string.Format("%1 has no groups - picking it issues nothing",
				place), said);
			return;
		}

		foreach (RK29_ItemGroup authored : gearSet.m_aGroups)
		{
			if (!authored)
				continue;

			string id = RK29_KitResolve.GearSetGroupIdOf(gearSet.m_sId, authored);
			if (outIds.Contains(id))
			{
				RK29_LintReport.Complain(string.Format("%1 lists group '%2' twice - the second is"
					+ " never offered", place, id), said);
				continue;
			}
			outIds.Insert(id);

			RK29_ItemGroup def = authored;
			if (authored.RefId() != "")
			{
				def = RK29_ItemGroup.Cast(setup.FindChoiceGroup(authored.RefId()));
				if (!def)
				{
					RK29_LintReport.Complain(string.Format("%1 names group '%2', which is not an item"
						+ " group in any catalog - it issues nothing", place, authored.RefId()), said);
					continue;
				}
			}
			else
			{
				ComplainIfInlineSetGroupNamedWrong(setup, authored, id, place, inlineOwners, said);
			}

			if (RK29_GarmentAttachmentGroup.Cast(def))
				RK29_LintReport.Complain(string.Format("%1 group '%2' dresses a worn slot - a gear"
					+ " set issues carried items; dress the slot from the kit's clothing", place, id), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! An inline group's id is the only thing that addresses it, and the address space is the kit's.
	protected static void ComplainIfInlineSetGroupNamedWrong(notnull RK29_KitSetup setup,
		notnull RK29_ItemGroup authored, string id, string place,
		notnull map<string, string> inlineOwners, notnull array<string> said)
	{
		if (authored.m_sId == "")
		{
			RK29_LintReport.Complain(string.Format("%1 has a group with no id - it is offered as"
				+ " '%2', and a second unnamed group would collide with it; write a full id", place, id),
				said);
			return;
		}

		string other;
		if (inlineOwners.Find(id, other))
		{
			RK29_LintReport.Complain(string.Format("%1 and %2 both write group '%3' - overrides,"
				+ " exclusions and the reset on a switch reach both; give each its own id", place,
				other, id), said);
			return;
		}
		inlineOwners.Insert(id, place);

		if (setup.FindChoiceGroup(id))
			RK29_LintReport.Complain(string.Format("%1 group '%2' shares its id with a catalog"
				+ " group - name the catalog group with an RK29_ItemGroupRef, or rename this one",
				place, id), said);
	}

	//------------------------------------------------------------------------------------------------
	//! A set's groups share the kit's id space. Where a set group and a kit group share an id, one copy
	//! is refused and every set or variant switch clears the other's picks too (RK29_LoadoutMenu.
	//! ClearGearSetPicks). Sets inside ONE pick list may share a reference: only one is ever picked.
	protected static void ComplainIfSetGroupIdsCollide(notnull RK29_KitSetup setup, RK29_SideKit sideKit,
		notnull array<string> said)
	{
		if (!sideKit)
			return;
		RK29_KitComposition comp = sideKit.Composition();
		if (!comp)
			return;

		array<RK29_OverrideSubstitute> subs = {};
		RK29_KitOverrides.CollectSubstitutions(sideKit, comp, setup, subs);
		array<RK29_ChoiceGroup> groups = {};
		RK29_LintKit.CollectKitGroups(setup, comp, subs, groups);
		map<string, string> owners = new map<string, string>();
		foreach (RK29_ChoiceGroup kitDef : groups)
		{
			if (kitDef.m_bEnabled && !RK29_GearSetGroup.Cast(kitDef))
				owners.Set(kitDef.m_sId, "the kit");
		}

		foreach (RK29_ChoiceGroup listDef : groups)
		{
			if (!RK29_GearSetGroup.Cast(listDef) || !listDef.m_bEnabled || !listDef.m_aEntries)
				continue;

			array<string> listIds = {};
			foreach (RK29_ChoiceEntryBase e : listDef.m_aEntries)
			{
				RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
				if (!gearSet || !gearSet.m_bEnabled || gearSet.m_sId == "")
					continue;
				if (gearSet.m_aVariants && !gearSet.m_aVariants.IsEmpty())
					listIds.Insert(RK29_KitResolve.GearSetVariantIdOf(gearSet.m_sId));
				RK29_KitResolve.GearSetGroupIdsOf(gearSet, listIds, false);
			}

			foreach (string id : listIds)
			{
				string other;
				if (!owners.Find(id, other))
					continue;
				RK29_LintReport.Complain(string.Format("kit '%1': gear set group '%2' offers group '%3',"
					+ " which %4 also offers - one copy is refused and every set or variant switch clears"
					+ " the other's picks; give the set's group its own id", sideKit.m_sKitName, listDef.m_sId,
					id, other), said);
			}
			foreach (string taken : listIds)
				owners.Set(taken, "gear set group '" + listDef.m_sId + "'");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A variant's adjustments are fenced to its set's groups by construction (RK29_KitResolve.
	//! OfferGearSetGroups), so one aimed anywhere else is silently a no-op at resolve time. Named
	//! here instead.
	protected static void ComplainIfVariantsWrong(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, string place, notnull array<string> setIds,
		notnull array<string> said)
	{
		if (!gearSet.m_aVariants)
			return;

		array<RK29_GearSetVariant> seen = {};
		foreach (RK29_GearSetVariant v : gearSet.m_aVariants)
		{
			if (!v)
				continue;
			if (v.m_sId == "")
			{
				RK29_LintReport.Complain(string.Format("%1 has a variant without an id - a pick"
					+ " cannot name it", place), said);
				continue;
			}
			if (!v.m_bEnabled)
				continue;
			bool twice = false;
			foreach (RK29_GearSetVariant earlier : seen)
			{
				if (earlier.m_sId == v.m_sId && RK29_KitResolve.FactionsOverlap(earlier, v))
					twice = true;
			}
			if (twice)
			{
				RK29_LintReport.Complain(string.Format("%1 has two variants named '%2' for one"
					+ " faction - the second is never offered", place, v.m_sId), said);
				continue;
			}
			seen.Insert(v);

			string variantPlace = place + " variant '" + v.m_sId + "'";
			ComplainIfVariantContentsWrong(setup, gearSet, v, variantPlace, setIds, said);
			if (!v.m_aAdjust)
				continue;
			foreach (RK29_OverrideAdjust adj : v.m_aAdjust)
			{
				if (adj)
					ComplainIfVariantAdjustWrong(setup, gearSet, adj, variantPlace, setIds, said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Does the set group offered under `groupId` author a row of this id? True where the answer
	//! cannot be known from the authoring alone, so only a certain miss is named.
	static bool SetGroupHasRow(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, string groupId, string entryId, bool noneCounts)
	{
		foreach (RK29_ItemGroup authored : gearSet.m_aGroups)
		{
			if (!authored || RK29_KitResolve.GearSetGroupIdOf(gearSet.m_sId, authored) != groupId)
				continue;

			RK29_ChoiceGroup def = RK29_LintContext.DefinitionOf(setup, authored);
			if (!def || !def.m_aEntries)
				return true;

			foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
			{
				if (!e || (RK29_EntryNone.Cast(e) && !noneCounts))
					continue;
				if (RK29_KitResolve.EntryIdOf(e) == entryId)
					return true;
			}
			return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfVariantContentsWrong(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, notnull RK29_GearSetVariant variant, string place,
		notnull array<string> setIds, notnull array<string> said)
	{
		if (!variant.m_aContents)
			return;

		foreach (RK29_OverrideContents change : variant.m_aContents)
		{
			if (!change)
				continue;
			if (!setIds.Contains(change.m_sGroup))
			{
				RK29_LintReport.Complain(string.Format("%1 changes '%2', which is not one of this gear set's own groups"
					+ " - it never applies", place, change.m_sGroup), said);
				continue;
			}
			if (RK29_LintContents.ComplainIfContentsMalformed(change, place, said))
				continue;
			if (change.m_aRemove)
			{
				foreach (string goneId : change.m_aRemove)
				{
					if (!SetGroupHasRow(setup, gearSet, change.m_sGroup, goneId, true))
						RK29_LintReport.Complain(string.Format("%1 removes '%2' from '%3', which does not hold it", place,
							goneId, change.m_sGroup), said);
				}
			}
			if (change.m_aDefaultList && (!change.m_aAdd || change.m_aAdd.IsEmpty()))
			{
				foreach (string startId : change.m_aDefaultList)
				{
					if (!SetGroupHasRow(setup, gearSet, change.m_sGroup, startId, true))
						RK29_LintReport.Complain(string.Format("%1 starts '%2' on '%3', which it does not hold", place,
							change.m_sGroup, startId), said);
				}
			}
			if (!change.m_aAdd)
				continue;
			foreach (string what : change.m_aAdd)
			{
				string weaponId, listId, entryId;
				RK29_OfferPath.SplitTarget(what, weaponId, listId, entryId);
				if (what != RK29_KitResolve.NONE_ENTRY && !setup.FindChoiceGroup(listId))
					RK29_LintReport.Complain(string.Format("%1 adds '%2', which names no catalog list", place, what), said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfVariantAdjustWrong(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, notnull RK29_OverrideAdjust adj, string place,
		notnull array<string> setIds, notnull array<string> said)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(adj.m_sTarget, weaponId, groupId, entryId);
		if (weaponId != "" || !setIds.Contains(groupId))
		{
			RK29_LintReport.Complain(string.Format("%1 adjusts '%2', which is not one of this gear"
				+ " set's own groups (a variant reaches nothing else, its own variant pick included,"
				+ " and takes no weapon axis) - it never applies", place, adj.m_sTarget), said);
			return;
		}

		if (adj.m_iMax == 0)
		{
			RK29_LintReport.Complain(string.Format("%1 sets '%2' to a max of 0 - take it out with"
				+ " m_aContents instead", place, adj.m_sTarget), said);
			return;
		}

		if (entryId == "" || SetGroupHasRow(setup, gearSet, groupId, entryId, false))
			return;

		RK29_LintReport.Complain(string.Format("%1 adjusts '%2', but group '%3' has no row '%4' -"
			+ " it never applies", place, adj.m_sTarget, groupId, entryId), said);
	}
}
