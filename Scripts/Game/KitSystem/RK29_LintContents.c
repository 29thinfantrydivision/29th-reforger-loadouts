//------------------------------------------------------------------------------------------------
//! Checks on what an override adds to a group or takes out.
//------------------------------------------------------------------------------------------------
class RK29_LintContents
{
	//------------------------------------------------------------------------------------------------
	//! Runs every kit's m_aContents as BuildOffer does and names what had no effect. A change may
	//! miss on one kit and hit on the next - one override serves every side - so it is an error only
	//! where it never hits.
	static void VerifyContents(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> warned = {};
		array<string> hits = {};
		array<string> misses = {};
		RK29_TagsOff withheld = new RK29_TagsOff();
		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp)
				continue;

			array<RK29_Override> overrides = {};
			RK29_KitOverrides.CollectOverrides(sideKit, comp, setup, overrides);
			array<RK29_OverrideSubstitute> subs = {};
			RK29_KitOverrides.CollectSubstitutions(sideKit, comp, setup, subs);
			array<ref RK29_ResolvedGroup> groups = {};
			RK29_OfferBuilder.CollectKitOwnGroups(sideKit, comp, overrides, subs, setup, withheld, groups);

			array<RK29_OverrideContents> pulledChanges = {};
			array<string> pulledSteps = {};
			foreach (RK29_Override step : overrides)
			{
				if (!step.m_aContents)
					continue;

				foreach (RK29_OverrideContents change : step.m_aContents)
				{
					if (!change || ComplainIfContentsMalformed(change, step.m_sId, said)
						|| ComplainIfContentsTargetWrong(setup, change, step.m_sId, said))
						continue;

					RK29_ContentsResult result = RK29_OverrideVerbs.ApplyContentsChange(change, setup,
						withheld, sideKit.m_sSideFactionKey, groups);
					if (result.m_Group)
					{
						TallyContents(sideKit, change, step.m_sId, result, hits, misses, said);
						continue;
					}
					pulledChanges.Insert(change);
					pulledSteps.Insert(step.m_sId);
				}
			}

			VerifyPulledContents(setup, sideKit, pulledChanges, pulledSteps, groups, subs, hits, misses, said,
				warned);
			foreach (RK29_ResolvedGroup own : groups)
				WarnIfStartless(sideKit, own, warned);
			RK29_LintClothes.ComplainIfWornListEmpty(sideKit, groups, said);
			RK29_LintClothes.ComplainIfWornListTaggedAway(setup, sideKit, comp, overrides, subs, groups, said);
		}

		foreach (string miss : misses)
		{
			if (!hits.Contains(miss))
				RK29_LintReport.Complain(miss, said);
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 mistake(s) in what the kits' lists hold",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! The changes that named none of the kit's own lists, tried on what its guns and gear sets bring.
	protected static void VerifyPulledContents(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		notnull array<RK29_OverrideContents> changes, notnull array<string> stepIds,
		notnull array<ref RK29_ResolvedGroup> kitLevel, notnull array<RK29_OverrideSubstitute> subs,
		notnull array<string> hits, notnull array<string> misses, notnull array<string> said,
		notnull array<string> warned)
	{
		RK29_TagsOff withheld = new RK29_TagsOff();
		map<string, ref array<ref RK29_ResolvedGroup>> listsOf
			= new map<string, ref array<ref RK29_ResolvedGroup>>();
		foreach (int i, RK29_OverrideContents change : changes)
		{
			string weaponId, groupId, entryId;
			RK29_OfferPath.SplitTarget(change.m_sGroup, weaponId, groupId, entryId);
			array<ref RK29_ResolvedGroup> lists = listsOf.Get(groupId);
			if (!lists)
			{
				lists = {};
				RK29_OfferReach.CollectPulledLists(groupId, kitLevel, setup, withheld, subs,
					sideKit.m_sSideFactionKey, lists);
				listsOf.Set(groupId, lists);
			}

			bool reached = false;
			foreach (RK29_ResolvedGroup g : lists)
			{
				if (!RK29_OfferPath.TargetsWeapon(weaponId, g.m_OwnerNames))
					continue;

				reached = true;
				bool keepsOwnPart = ComplainIfRemovesOwnPart(change, stepIds[i], g, said);
				string startedOn = g.NamedStart();
				array<ref RK29_ResolvedGroup> alone = {};
				alone.Insert(g);
				RK29_ContentsResult result = RK29_OverrideVerbs.ApplyContentsChange(change, setup, withheld,
					sideKit.m_sSideFactionKey, alone);
				TallyContents(sideKit, change, stepIds[i], result, hits, misses, said);
				if (!keepsOwnPart && startedOn != "" && g.NamedStart() == "")
					WarnIfStartless(sideKit, g, warned);
			}
			if (reached)
				continue;

			RK29_ContentsResult nothing = new RK29_ContentsResult();
			if (AnyPickUnloaded(kitLevel))
			{
				nothing.m_Group = new RK29_ResolvedGroup();
				nothing.m_Group.m_bShed = true;
				nothing.m_Group.m_bAllowEmpty = true;
			}
			TallyContents(sideKit, change, stepIds[i], nothing, hits, misses, said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A gun or gear set this session does not run may be the one a change is for.
	protected static bool AnyPickUnloaded(notnull array<ref RK29_ResolvedGroup> kitLevel)
	{
		foreach (RK29_ResolvedGroup g : kitLevel)
		{
			if (g && g.m_bShed && (g.IsWeaponGroup() || g.IsGearSetPick()))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Only the part a gun comes with is flagged in an attachment list.
	protected static bool ComplainIfRemovesOwnPart(notnull RK29_OverrideContents change, string stepId,
		notnull RK29_ResolvedGroup g, notnull array<string> said)
	{
		if (!change.m_aRemove)
			return false;

		foreach (string goneId : change.m_aRemove)
		{
			RK29_ResolvedEntry e = g.FindEntry(goneId);
			if (!e || !e.m_bDefault)
				continue;
			RK29_LintReport.Complain(string.Format("override '%1' removes '%2' from %3, but gun '%4' comes with that"
				+ " part, so it stays", stepId, goneId, ContentsWhere(change), g.m_sOwnerWeapon), said);
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void TallyContents(notnull RK29_SideKit sideKit,
		notnull RK29_OverrideContents change, string stepId, notnull RK29_ContentsResult result,
		notnull array<string> hits, notnull array<string> misses, notnull array<string> said)
	{
		ComplainIfCannotAdd(sideKit, change, stepId, result, said);
		TallyAdds(change, stepId, result, hits, misses);
		TallyRemovals(change, stepId, result, hits, misses);
		TallyStarts(change, stepId, result, hits, misses, said);
	}

	//------------------------------------------------------------------------------------------------
	protected static string ContentsWhere(notnull RK29_OverrideContents change)
	{
		return "list '" + change.m_sGroup + "'";
	}

	//------------------------------------------------------------------------------------------------
	static bool ComplainIfContentsMalformed(notnull RK29_OverrideContents change,
		string stepId, notnull array<string> said)
	{
		string place = string.Format("override '%1' changes %2", stepId, ContentsWhere(change));
		if (stepId == "")
			RK29_LintReport.Complain(place + ": give it a name that says why", said);
		if (change.m_sGroup == "")
		{
			RK29_LintReport.Complain(place + ": name the list in m_sGroup", said);
			return true;
		}

		bool removes = change.m_aRemove && !change.m_aRemove.IsEmpty();
		bool adds = change.m_aAdd && !change.m_aAdd.IsEmpty();
		bool starts = change.m_aDefaultList && !change.m_aDefaultList.IsEmpty();
		if (!removes && !adds && !starts)
		{
			RK29_LintReport.Complain(place + " but adds nothing, removes nothing and names no start", said);
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ComplainIfContentsTargetWrong(notnull RK29_KitSetup setup,
		notnull RK29_OverrideContents change, string stepId, notnull array<string> said)
	{
		string place = string.Format("override '%1' changes %2", stepId, ContentsWhere(change));
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(change.m_sGroup, weaponId, groupId, entryId);
		if (entryId != "")
		{
			RK29_LintReport.Complain(place + ", but m_sGroup takes a whole list - name the entry in m_aRemove or"
				+ " m_aDefaultList", said);
			return true;
		}
		if (weaponId != "" && !RK29_LintContext.NamesAGun(setup, weaponId))
		{
			RK29_LintReport.Complain(string.Format("%1, but '%2' is not a gun's name: %3", place, weaponId,
				RK29_LintContext.WhyUnknown(setup, weaponId, RK29_LintAttachments.FIT_GUNS)), said);
			return true;
		}
		if (RK29_LintContext.IsAmmoList(setup, groupId))
		{
			RK29_LintReport.Complain(place + ", but a gun's ammunition is what its magazine groups say - give the role"
				+ " others with m_aRoleChanges in the roster", said);
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfCannotAdd(notnull RK29_SideKit sideKit,
		notnull RK29_OverrideContents change, string stepId, notnull RK29_ContentsResult result,
		notnull array<string> said)
	{
		if (!change.m_aAdd || change.m_aAdd.IsEmpty())
			return;

		string place = string.Format("kit '%1' override '%2' adds to %3", sideKit.m_sKitName, stepId,
			ContentsWhere(change));
		if (!result.m_Group)
		{
			RK29_LintReport.Complain(place + ", but the kit has no such list of its own", said);
			return;
		}
		foreach (string fault : result.m_aFaults)
			RK29_LintReport.Complain(place + ": " + fault, said);
	}

	//------------------------------------------------------------------------------------------------
	//! Silent where ComplainIfCannotAdd has already spoken.
	protected static void TallyAdds(notnull RK29_OverrideContents change, string stepId,
		notnull RK29_ContentsResult result, notnull array<string> hits, notnull array<string> misses)
	{
		if (!change.m_aAdd || change.m_aAdd.IsEmpty() || !result.m_Group)
			return;

		string what = string.Format("override '%1' adds '%2' to %3, but on every kit using it that is"
			+ " for another side or switched off", stepId, SCR_StringHelper.Join("', '", change.m_aAdd),
			ContentsWhere(change));
		bool hit = result.m_iAdded > 0 || result.m_bShed || !result.m_aFaults.IsEmpty();
		RK29_LintReport.TallyChange(what, hit, hits, misses);
	}

	static const string NO_KIT_HAS_IT = ", which no kit using it has there";

	//------------------------------------------------------------------------------------------------
	protected static void TallyRemovals(notnull RK29_OverrideContents change, string stepId,
		notnull RK29_ContentsResult result, notnull array<string> hits, notnull array<string> misses)
	{
		string place = string.Format("override '%1'", stepId);
		if (!change.m_aRemove)
			return;

		foreach (string goneId : change.m_aRemove)
		{
			bool hit = result.m_Group
				&& (result.m_Group.m_bShed || !result.m_aNotFound.Contains(goneId));
			RK29_LintReport.TallyChange(place + " removes '" + goneId + "' from " + ContentsWhere(change)
				+ NO_KIT_HAS_IT, hit, hits, misses);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A shared override may name one start per side, so a name is wrong only where no kit using it
	//! has that entry.
	protected static void TallyStarts(notnull RK29_OverrideContents change, string stepId,
		notnull RK29_ContentsResult result, notnull array<string> hits, notnull array<string> misses,
		notnull array<string> said)
	{
		if (!change.m_aDefaultList)
			return;

		RK29_ResolvedGroup g = result.m_Group;
		string place = string.Format("override '%1' starts %2", stepId, ContentsWhere(change));
		foreach (string startId : change.m_aDefaultList)
		{
			if (g && g.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
				RK29_LintReport.Complain(place + " on '" + startId + "', but that is a list of amounts", said);

			bool hit = g && (g.m_bShed || g.FindEntry(startId) != null);
			// where a gun comes with a part, "none" is that part
			if (g && startId == RK29_KitResolve.NONE_ENTRY)
				hit = g.m_bAllowEmpty || (g.IsAttachmentGroup() && RK29_KitResolve.HasFlaggedDefault(g));
			RK29_LintReport.TallyChange(place + " on '" + startId + "'" + NO_KIT_HAS_IT, hit, hits, misses);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfStartless(notnull RK29_SideKit sideKit, notnull RK29_ResolvedGroup g,
		notnull array<string> said)
	{
		if (g.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
			return;

		string named = g.NamedStart();
		if (named != "" && named != g.m_sUnnamedStart)
			return;

		int answers = g.m_aEntries.Count();
		if (g.m_bAllowEmpty)
			answers++;
		if (answers < 2)
			return;

		string startId = RK29_KitResolve.NONE_ENTRY;
		RK29_ResolvedEntry start = g.DefaultEntry();
		if (start)
			startId = start.m_sId;
		RK29_LintReport.Warn(string.Format("kit '%1' has nothing that list '%2' names in"
			+ " m_aDefaultList and this session loads, so it starts on '%3'", sideKit.m_sKitName, g.m_sId, startId),
			said);
	}
}
