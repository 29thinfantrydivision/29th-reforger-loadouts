//------------------------------------------------------------------------------------------------
//! Checks on what an override adds to a group or takes out.
//------------------------------------------------------------------------------------------------
class RK29_LintContents
{
	//------------------------------------------------------------------------------------------------
	//! Runs every kit's m_aContents as RK29_OfferBuilder.Build does and names what had no effect. A change may
	//! miss on one kit and hit on the next - one override serves every side - so it is an error only
	//! where it never hits.
	static void VerifyContents(notnull RK29_LintRun run)
	{
		RK29_LintTally tally = new RK29_LintTally();
		foreach (RK29_LintKit kit : run.m_aKits)
		{
			RK29_SideKit sideKit = kit.m_SideKit;
			RK29_OfferContext ctx = kit.m_Ctx;
			array<ref RK29_ResolvedGroup> groups = {};
			RK29_OfferBuilder.CollectNamedGroups(ctx, groups);

			array<RK29_OverrideContents> pulledChanges = {};
			array<string> pulledSteps = {};
			foreach (RK29_Override step : ctx.m_aOverrides)
			{
				if (!step.m_aContents)
					continue;

				foreach (RK29_OverrideContents change : step.m_aContents)
				{
					if (!change || ComplainIfContentsMalformed(change, step.m_sId)
						|| ComplainIfContentsTargetWrong(run.m_Setup, change, step.m_sId))
						continue;

					RK29_ContentsResult result = RK29_OverrideVerbs.ApplyContentsChange(ctx, change, groups);
					if (result.m_Group)
					{
						TallyContents(sideKit, change, step.m_sId, result, tally);
						continue;
					}
					pulledChanges.Insert(change);
					pulledSteps.Insert(step.m_sId);
				}
			}

			VerifyPulledContents(ctx, pulledChanges, pulledSteps, groups, tally);
			foreach (RK29_ResolvedGroup own : groups)
				WarnIfStartless(sideKit, own);
			RK29_LintClothes.ComplainIfWornListEmpty(sideKit, groups);
			RK29_LintClothes.ComplainIfWornListTaggedAway(ctx, groups);
		}

		tally.Report();
	}

	//------------------------------------------------------------------------------------------------
	//! The changes that named none of the kit's own lists, tried on what its guns and gear sets bring.
	protected static void VerifyPulledContents(notnull RK29_OfferContext ctx,
		notnull array<RK29_OverrideContents> changes, notnull array<string> stepIds,
		notnull array<ref RK29_ResolvedGroup> kitLevel, notnull RK29_LintTally tally)
	{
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
				CollectPulledLists(ctx, groupId, kitLevel, lists);
				listsOf.Set(groupId, lists);
			}

			bool reached = false;
			foreach (RK29_ResolvedGroup g : lists)
			{
				if (!RK29_OfferPath.TargetsWeapon(weaponId, g.m_OwnerNames))
					continue;

				reached = true;
				bool keepsOwnPart = ComplainIfRemovesOwnPart(change, stepIds[i], g);
				string startedOn = g.NamedStart();
				array<ref RK29_ResolvedGroup> alone = {};
				alone.Insert(g);
				RK29_ContentsResult result = RK29_OverrideVerbs.ApplyContentsChange(ctx, change, alone);
				TallyContents(ctx.m_SideKit, change, stepIds[i], result, tally);
				if (!keepsOwnPart && startedOn != "" && g.NamedStart() == "")
					WarnIfStartless(ctx.m_SideKit, g);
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
			TallyContents(ctx.m_SideKit, change, stepIds[i], nothing, tally);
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
		notnull RK29_ResolvedGroup g)
	{
		if (!change.m_aRemove)
			return false;

		foreach (string goneId : change.m_aRemove)
		{
			RK29_ResolvedEntry e = g.FindEntry(goneId);
			if (!e || !e.m_bDefault)
				continue;
			RK29_LintReport.Complain(string.Format("override '%1' removes '%2' from %3, but gun '%4' comes with that"
				+ " part, so it stays", stepId, goneId, ContentsWhere(change), g.m_sOwnerWeapon));
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void TallyContents(notnull RK29_SideKit sideKit,
		notnull RK29_OverrideContents change, string stepId, notnull RK29_ContentsResult result,
		notnull RK29_LintTally tally)
	{
		ComplainIfCannotAdd(sideKit, change, stepId, result);
		TallyAdds(change, stepId, result, tally);
		TallyRemovals(change, stepId, result, tally);
		TallyStarts(change, stepId, result, tally);
	}

	//------------------------------------------------------------------------------------------------
	protected static string ContentsWhere(notnull RK29_OverrideContents change)
	{
		return "list '" + change.m_sGroup + "'";
	}

	//------------------------------------------------------------------------------------------------
	static bool ComplainIfContentsMalformed(notnull RK29_OverrideContents change,
		string stepId)
	{
		string place = string.Format("override '%1' changes %2", stepId, ContentsWhere(change));
		if (stepId == "")
			RK29_LintReport.Complain(place + ": give it a name that says why");
		if (change.m_sGroup == "")
		{
			RK29_LintReport.Complain(place + ": name the list in m_sGroup");
			return true;
		}

		bool removes = change.m_aRemove && !change.m_aRemove.IsEmpty();
		bool adds = change.m_aAdd && !change.m_aAdd.IsEmpty();
		bool starts = change.m_aDefaultList && !change.m_aDefaultList.IsEmpty();
		if (!removes && !adds && !starts)
		{
			RK29_LintReport.Complain(place + " but adds nothing, removes nothing and names no start");
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ComplainIfContentsTargetWrong(notnull RK29_KitSetup setup,
		notnull RK29_OverrideContents change, string stepId)
	{
		string place = string.Format("override '%1' changes %2", stepId, ContentsWhere(change));
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(change.m_sGroup, weaponId, groupId, entryId);
		if (entryId != "")
		{
			RK29_LintReport.Complain(place + ", but m_sGroup takes a whole list - name the entry in m_aRemove or"
				+ " m_aDefaultList");
			return true;
		}
		if (weaponId != "" && !RK29_LintContext.NamesAGun(setup, weaponId))
		{
			RK29_LintReport.Complain(string.Format("%1, but '%2' is not a gun's name: %3", place, weaponId,
				RK29_LintContext.WhyUnknown(setup, weaponId, RK29_LintAttachments.FIT_GUNS)));
			return true;
		}
		if (RK29_LintContext.IsAmmoList(setup, groupId))
		{
			RK29_LintReport.Complain(place + ", but a gun's ammunition is what its magazine groups say - give the role"
				+ " others with m_aRoleChanges in the roster");
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfCannotAdd(notnull RK29_SideKit sideKit,
		notnull RK29_OverrideContents change, string stepId, notnull RK29_ContentsResult result)
	{
		if (!change.m_aAdd || change.m_aAdd.IsEmpty())
			return;

		string place = string.Format("kit '%1' override '%2' adds to %3", sideKit.m_sKitName, stepId,
			ContentsWhere(change));
		if (!result.m_Group)
		{
			RK29_LintReport.Complain(place + ", but the kit has no such list of its own");
			return;
		}
		foreach (string fault : result.m_aFaults)
			RK29_LintReport.Complain(place + ": " + fault);
	}

	//------------------------------------------------------------------------------------------------
	//! Silent where ComplainIfCannotAdd has already spoken.
	protected static void TallyAdds(notnull RK29_OverrideContents change, string stepId,
		notnull RK29_ContentsResult result, notnull RK29_LintTally tally)
	{
		if (!change.m_aAdd || change.m_aAdd.IsEmpty() || !result.m_Group)
			return;

		string what = string.Format("override '%1' adds '%2' to %3, but on every kit using it that is"
			+ " for another side or switched off", stepId, SCR_StringHelper.Join("', '", change.m_aAdd),
			ContentsWhere(change));
		bool hit = result.m_iAdded > 0 || result.m_bShed || !result.m_aFaults.IsEmpty();
		tally.Note(what, hit);
	}

	//------------------------------------------------------------------------------------------------
	static const string NO_KIT_HAS_IT = ", which no kit using it has there";

	//------------------------------------------------------------------------------------------------
	protected static void TallyRemovals(notnull RK29_OverrideContents change, string stepId,
		notnull RK29_ContentsResult result, notnull RK29_LintTally tally)
	{
		string place = string.Format("override '%1'", stepId);
		if (!change.m_aRemove)
			return;

		foreach (string goneId : change.m_aRemove)
		{
			bool hit = result.m_Group
				&& (result.m_Group.m_bShed || !result.m_aNotFound.Contains(goneId));
			tally.Note(place + " removes '" + goneId + "' from " + ContentsWhere(change)
				+ NO_KIT_HAS_IT, hit);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A shared override may name one start per side, so a name is wrong only where no kit using it
	//! has that entry.
	protected static void TallyStarts(notnull RK29_OverrideContents change, string stepId,
		notnull RK29_ContentsResult result, notnull RK29_LintTally tally)
	{
		if (!change.m_aDefaultList)
			return;

		RK29_ResolvedGroup g = result.m_Group;
		string place = string.Format("override '%1' starts %2", stepId, ContentsWhere(change));
		foreach (string startId : change.m_aDefaultList)
		{
			if (g && g.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
				RK29_LintReport.Complain(place + " on '" + startId + "', but that is a list of amounts");

			bool hit = g && (g.m_bShed || g.FindEntry(startId) != null);
			// where a gun comes with a part, "none" is that part
			if (g && startId == RK29_EntryNone.ID)
				hit = g.m_bAllowEmpty || (g.IsAttachmentGroup() && g.HasFlaggedDefault());
			tally.Note(place + " on '" + startId + "'" + NO_KIT_HAS_IT, hit);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfStartless(notnull RK29_SideKit sideKit, notnull RK29_ResolvedGroup g)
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

		string startId = RK29_EntryNone.ID;
		RK29_ResolvedEntry start = g.DefaultEntry();
		if (start)
			startId = start.m_sId;
		RK29_LintReport.Warn(string.Format("kit '%1' has nothing that list '%2' names in"
			+ " m_aDefaultList and this session loads, so it starts on '%3'", sideKit.m_sKitName, g.m_sId, startId));
	}

	//------------------------------------------------------------------------------------------------
	//! The lists of that id that the guns and gear sets of a kit bring, each as far as
	//! its gun can take it, before any m_aContents.
	protected static void CollectPulledLists(notnull RK29_OfferContext ctx, string listId,
		notnull array<ref RK29_ResolvedGroup> kitLevel, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		RK29_ChoiceGroup def = ctx.m_Setup.m_ChoiceGroups.Find(listId);
		foreach (RK29_ResolvedGroup host : kitLevel)
		{
			if (!host || (!host.IsWeaponGroup() && !host.IsGearSetPick()))
				continue;
			foreach (RK29_ResolvedEntry e : host.m_aEntries)
			{
				if (!e)
					continue;
				RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e.m_Def);
				if (gearSet && gearSet.m_aVariants && RK29_EntryGearSet.VariantIdOf(e.m_sId) == listId)
					outGroups.Insert(RK29_GearSetOffer.VariantPickOf(ctx, host, e.m_sId, gearSet));

				RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
				if (!gun || !RK29_AttachmentGroup.Cast(def) || !def.m_bEnabled
					|| !SlotBringsList(ctx, host, ctx.m_Setup.GunNames(gun.m_sWeapon), listId))
					continue;
				RK29_ResolvedGroup g = RK29_GroupResolver.ResolveGroup(ctx, def, gun.m_sWeapon);
				if (g.IsWhollyShed()
					|| RK29_GunOffer.PruneUnmountable(ctx, g, ctx.m_Setup.WeaponPrefab(gun.m_sWeapon)))
					outGroups.Insert(g);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool SlotBringsList(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup slot,
		RK29_GunNames gun, string listId)
	{
		if (!slot.m_aAttachmentKinds)
			return false;

		foreach (string kind : slot.m_aAttachmentKinds)
		{
			string useId;
			if (ctx.ListInstead(gun, kind, useId) && useId == listId)
				return true;
		}
		return false;
	}
}
