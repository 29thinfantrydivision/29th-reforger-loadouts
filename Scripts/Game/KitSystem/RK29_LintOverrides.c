//------------------------------------------------------------------------------------------------
//! Checks on exclusions, adjustments and substitutions.
//------------------------------------------------------------------------------------------------
class RK29_LintOverrides
{
	//------------------------------------------------------------------------------------------------
	//! What the names reach is VerifyTargetsReached's to say. An exclusion that blocks a weapon runs before the
	//! weapons are chosen, so its trigger has to be a list the kit itself has.
	static void VerifyExclusions(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		array<string> weaponOwned = {};
		CollectWeaponOwnedIds(run, weaponOwned);
		foreach (RK29_LintKit kit : run.m_aKits)
		{
			RK29_SideKit sideKit = kit.m_SideKit;
			RK29_KitComposition comp = kit.m_Comp;
			if (!comp.m_aExclusions)
				continue;

			foreach (RK29_Exclusion exclusion : comp.m_aExclusions)
			{
				if (!exclusion)
					continue;
				bool blocks = exclusion.m_aBlock && !exclusion.m_aBlock.IsEmpty();
				if (blocks == exclusion.IsAllowOnly())
				{
					RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' needs either m_aBlock or"
						+ " m_aAllowOnly", sideKit.NameAsPlayed(), exclusion.m_sWhen));
					continue;
				}
				ComplainIfNeverMoreThan(kit, exclusion);
				foreach (string aimed : exclusion.Named())
				{
					ComplainIfUndoesItself(setup, sideKit, exclusion, aimed);
					ComplainIfAimedTooLate(setup, kit, weaponOwned, exclusion.m_sWhen, aimed);
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfAimedTooLate(notnull RK29_KitSetup setup, notnull RK29_LintKit kit,
		notnull array<string> weaponOwned, string when, string aimed)
	{
		if (IsWeaponGroupTarget(kit, aimed)
			&& (IsWeaponOwnedTarget(setup, weaponOwned, when)
			|| IsGearSetOwnedTarget(kit, when)))
			RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' reaches '%3': a"
				+ " weapon can only be ruled out by a KIT-LEVEL choice; its trigger is a group"
				+ " a weapon or gear set brings, which exists only after the weapons are chosen",
				kit.m_SideKit.NameAsPlayed(), when, aimed));
		if (IsGearSetChoiceTarget(kit, aimed))
			RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' reaches '%3': a gear"
				+ " set and its variant are answered before exclusions run, so the ruled-out one's"
				+ " items are still issued - take it out with an override's m_aContents instead",
				kit.m_SideKit.NameAsPlayed(), when, aimed));
	}

	//------------------------------------------------------------------------------------------------
	//! A gear set pick or a variant pick: both are answered before the late exclusions run.
	protected static bool IsGearSetChoiceTarget(notnull RK29_LintKit kit, string path)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
		if (RK29_GearSetGroup.Cast(kit.FindAuthoredGroup(groupId)))
			return true;

		return kit.IsGearSetVariantGroup(groupId);
	}

	//------------------------------------------------------------------------------------------------
	//! A list only a gear set brings: it joins the offer after the weapon-blocking exclusions have run.
	protected static bool IsGearSetOwnedTarget(notnull RK29_LintKit kit, string path)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
		array<RK29_EntryGearSet> sets = {};
		kit.CollectGearSets(sets);
		array<string> ids = {};
		foreach (RK29_EntryGearSet gearSet : sets)
			gearSet.CollectGroupIds(ids);
		return ids.Contains(groupId);
	}

	//------------------------------------------------------------------------------------------------
	//! The block zeroes what fired it, so the exclusion flips off again on the next resolve.
	protected static void ComplainIfUndoesItself(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull RK29_Exclusion exclusion, string aimed)
	{
		string whenWeapon, whenGroup, whenEntry, aimedWeapon, aimedGroup, aimedEntry;
		RK29_OfferPath.SplitTarget(exclusion.m_sWhen, whenWeapon, whenGroup, whenEntry);
		RK29_OfferPath.SplitTarget(aimed, aimedWeapon, aimedGroup, aimedEntry);
		if (whenGroup != aimedGroup || !RK29_LintContext.SameGunAxis(setup, whenWeapon, aimedWeapon))
			return;

		bool hitsItself = (whenEntry == "" || aimedEntry == "" || whenEntry == aimedEntry)
			&& (aimedEntry != RK29_EntryNone.ID || whenEntry == RK29_EntryNone.ID);
		if (hitsItself || exclusion.IsAllowOnly())
			RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' names '%3', in the very list that"
				+ " triggers it, so it can undo itself", sideKit.NameAsPlayed(), exclusion.m_sWhen, aimed));
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNeverMoreThan(notnull RK29_LintKit kit,
		notnull RK29_Exclusion exclusion)
	{
		if (exclusion.m_iMoreThan <= 0)
			return;

		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(exclusion.m_sWhen, weaponId, groupId, entryId);
		RK29_ChoiceGroup def = kit.FindAuthoredGroup(groupId);
		RK29_ItemGroup item = RK29_ItemGroup.Cast(def);
		if (RK29_SlotGuns.Cast(def) || RK29_SlotClothes.Cast(def) || RK29_AttachmentGroup.Cast(def)
			|| (item && item.m_eKind == RK29_EChoiceKind.EXCLUSIVE))
			RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' waits for more than %3 of a list"
				+ " that holds one pick, so it never happens", kit.m_SideKit.NameAsPlayed(), exclusion.m_sWhen,
				exclusion.m_iMoreThan));
	}

	//------------------------------------------------------------------------------------------------
	//! One of the kit's weapon slots.
	protected static bool IsWeaponGroupTarget(notnull RK29_LintKit kit, string path)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
		return RK29_SlotGuns.Cast(kit.FindAuthoredGroup(groupId)) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether an exclusion target names a group that only a weapon brings into the offer: spelled with
	//! a weapon prefix, listed in a kit weapon slot's m_aAttachments (or substituted in for one of
	//! those), or a gun's ammunition.
	protected static bool IsWeaponOwnedTarget(notnull RK29_KitSetup setup,
		notnull array<string> weaponOwned, string path)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
		if (weaponId != "")
			return true;
		if (RK29_LintContext.IsAmmoList(setup, groupId))
			return true;
		return weaponOwned.Contains(groupId);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectWeaponOwnedIds(notnull RK29_LintRun run,
		notnull array<string> outIds)
	{
		foreach (RK29_LintKit kit : run.m_aKits)
		{
			RK29_KitComposition comp = kit.m_Comp;
			if (!comp.m_aSlotGuns)
				continue;
			foreach (RK29_SlotGuns slot : comp.m_aSlotGuns)
			{
				foreach (string kind : slot.m_aAttachments)
				{
					if (kind != "" && !outIds.Contains(kind))
						outIds.Insert(kind);
				}
			}
		}

		foreach (RK29_LintKit kit : run.m_aKits)
		{
			RK29_OfferContext ctx = kit.m_Ctx;
			foreach (RK29_OverrideSubstitute sub : ctx.m_aSubstitutes)
			{
				if (sub.m_sReplaceWith == "" || outIds.Contains(sub.m_sReplaceWith))
					continue;
				string subWeapon, subGroup, subEntry;
				RK29_OfferPath.SplitTarget(sub.m_sTarget, subWeapon, subGroup, subEntry);
				if (subWeapon != "" || outIds.Contains(subGroup))
					outIds.Insert(sub.m_sReplaceWith);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! None has no bounds, so an adjust naming it does nothing.
	protected static void ComplainIfAdjustTargetsNone(notnull RK29_SideKit sideKit, string path)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
		if (entryId != RK29_EntryNone.ID)
			return;

		RK29_LintReport.Complain(string.Format("kit '%1' adjusts '%2', but None has no"
			+ " numbers to change - to start on it or take it out of '%3', use m_aDefaultList or"
			+ " m_aRemove in m_aContents", sideKit.m_sKitName, path, groupId));
	}

	//------------------------------------------------------------------------------------------------
	//! Adjusts aimed at a list without amounts, and added groups that are in no catalog. The resolver
	//! skips both silently.
	static void VerifyOverrideTargets(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		foreach (RK29_LintKit kit : run.m_aKits)
		{
			RK29_SideKit sideKit = kit.m_SideKit;
			RK29_OfferContext ctx = kit.m_Ctx;
			foreach (RK29_Override p : ctx.m_aOverrides)
			{
				if (p.m_aAdjust)
				{
					foreach (RK29_OverrideAdjust adj : p.m_aAdjust)
					{
						if (!adj)
							continue;
						string adjWeapon, adjGroup, adjEntry;
						RK29_OfferPath.SplitTarget(adj.m_sTarget, adjWeapon, adjGroup, adjEntry);
						if (RK29_AttachmentGroup.Cast(setup.m_ChoiceGroups.Find(adjGroup))
							|| kit.IsGearSetVariantGroup(adjGroup))
							RK29_LintReport.Complain(string.Format("kit '%1' adjusts '%2', but that list has no amounts to"
								+ " change - its start and what it holds are changed in m_aContents",
								sideKit.m_sKitName, adj.m_sTarget));
						else if (!RK29_LintContext.IsAmmoList(setup, adjGroup))
							ComplainIfAdjustTargetsNone(sideKit, adj.m_sTarget);
					}
				}
				if (p.m_aAddGroups)
				{
					foreach (string addId : p.m_aAddGroups)
					{
						if (addId == "" || setup.m_ChoiceGroups.Find(addId))
							continue;
						RK29_LintReport.Complain(string.Format("kit '%1' override '%2' adds group"
							+ " '%3', which is in no catalog", sideKit.m_sKitName, p.m_sId, addId));
					}
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A role's overrides serve every side, so a miss is a mistake only where no kit having the rule reaches it.
	static void VerifyTargetsReached(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		RK29_LintTally tally = new RK29_LintTally();
		foreach (RK29_LintKit kit : run.m_aKits)
		{
			RK29_KitComposition comp = kit.m_Comp;
			RK29_OfferContext ctx = kit.m_Ctx;

			foreach (RK29_Override step : ctx.m_aOverrides)
			{
				if (!step.m_aAdjust)
					continue;
				foreach (RK29_OverrideAdjust adj : step.m_aAdjust)
				{
					if (!adj)
						continue;
					string what = string.Format("override '%1' adjusts '%2'", step.m_sId, adj.m_sTarget);
					string why = RK29_LintContext.WhyMissed(setup, adj.m_sTarget);
					if (adj.m_iMax == 0)
						RK29_LintReport.Complain(what + " to a max of 0 - take the row out instead: m_aRemove in"
							+ " m_aContents, or for ammunition a magazine group without it");
					tally.Note(what + why, kit.Reaches(adj.m_sTarget));
				}
			}

			if (!comp.m_aExclusions)
				continue;
			foreach (RK29_Exclusion exclusion : comp.m_aExclusions)
			{
				if (!exclusion)
					continue;
				string rule = string.Format("exclusion on '%1' names '", exclusion.m_sWhen);
				tally.Note(rule + exclusion.m_sWhen + "'" + RK29_LintContext.WhyMissed(setup, exclusion.m_sWhen), kit.Reaches(exclusion.m_sWhen));

				foreach (string aimed : exclusion.Named())
				{
					tally.Note(rule + aimed + "'" + RK29_LintContext.WhyMissed(setup, aimed), kit.Reaches(aimed));
				}
				ComplainIfNothingLeft(kit, exclusion);
			}
		}

		tally.Report();
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNothingLeft(notnull RK29_LintKit kit, notnull RK29_Exclusion exclusion)
	{
		array<RK29_ResolvedGroup> targets = {};
		RK29_ExclusionBlocks.CollectExclusionTargets(exclusion, kit.m_aOwn, targets);
		foreach (RK29_ResolvedGroup g : targets)
		{
			if (g.m_bShed || (g.m_eKind != RK29_EChoiceKind.EXCLUSIVE && !g.IsWeaponGroup()))
				continue;

			bool answered = g.m_bAllowEmpty && !RK29_ExclusionBlocks.IsRuledOut(exclusion, kit.m_aOwn, g, null);
			foreach (RK29_ResolvedEntry e : g.m_aEntries)
			{
				if (e && !RK29_ExclusionBlocks.IsRuledOut(exclusion, kit.m_aOwn, g, e))
					answered = true;
			}
			if (!answered)
				RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' leaves nothing to pick in '%3'",
					kit.m_SideKit.NameAsPlayed(), exclusion.m_sWhen, g.m_sId));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One that reaches nothing does nothing, and the kit looks like the stock one, so each is measured against
	//! every list its kit can name. A later file refining an earlier one's is meant; two in one file are not.
	static void VerifySubstitutions(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;

		foreach (RK29_LintKit kit : run.m_aKits)
		{
			RK29_SideKit sideKit = kit.m_SideKit;
			RK29_KitComposition comp = kit.m_Comp;

			// the order the resolver reads them in, and therefore what "later wins" is measured
			// against - as RK29_OfferContext collects them: in authored order
			array<RK29_Override> overrides = {};
			RK29_OfferContext.CollectSteps(comp.m_aOverrides, setup, overrides);
			bool substitutes = false;
			foreach (RK29_Override step : overrides)
			{
				if (step.m_aSubstitute && !step.m_aSubstitute.IsEmpty())
					substitutes = true;
			}
			if (!substitutes)
				continue;

			array<string> refs = {};
			kit.CollectGroupRefs(refs);
			array<int> depths = {};
			StepDepths(setup, sideKit.m_sComposition, overrides, depths);
			if (sideKit.m_Specialty)
			{
				array<RK29_Override> fromSpecialty = {};
				RK29_OfferContext.CollectSteps(sideKit.m_Specialty.m_aOverrides, setup, fromSpecialty);
				// a specialty's step is meant to win over every earlier one, as a deeper file's is
				for (int k = overrides.Count() - fromSpecialty.Count(); k < overrides.Count(); k++)
					depths[k] = -k;
			}
			map<string, RK29_Override> sideClaims = new map<string, RK29_Override>();
			CollectSideClaims(kit, overrides.Count(), refs, sideClaims);

			string place = "kit '" + sideKit.NameAsPlayed() + "'";
			// references an earlier substitution already took, so the second can say it replaces one
			map<string, int> claimed = new map<string, int>();
			foreach (int i, RK29_Override step : overrides)
			{
				if (!step.m_aSubstitute)
					continue;
				foreach (RK29_OverrideSubstitute sub : step.m_aSubstitute)
				{
					if (!sub)
						continue;
					array<string> reached = {};
					ComplainIfSubstitutionMisses(setup, place, sub, refs, reached);
					foreach (string offered : reached)
					{
						WarnIfSideOutranked(place, sideClaims, offered, step);
						int earlier;
						bool taken = claimed.Find(offered, earlier);
						if (taken && depths[i] >= depths[earlier])
							WarnSubstitutedTwice(place, offered, sub);
						claimed.Set(offered, i);
					}
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifySideSubstitutions(notnull RK29_LintRun run)
	{
		RK29_KitSetup setup = run.m_Setup;
		foreach (RK29_SideSetup side : setup.m_Sides.m_aAll)
		{
			if (!side.m_aOverrides)
				continue;

			array<string> refs = {};
			foreach (RK29_LintKit kit : run.m_aKits)
			{
				if (kit.m_SideKit.FactionKey() == side.m_sFactionKey)
					kit.CollectGroupRefs(refs);
			}

			array<RK29_Override> overrides = {};
			RK29_OfferContext.CollectSteps(side.m_aOverrides, setup, overrides);
			string place = "side '" + side.m_sFactionKey + "'";
			array<string> claimed = {};
			foreach (RK29_Override step : overrides)
			{
				if (!step.m_aSubstitute)
					continue;
				foreach (RK29_OverrideSubstitute sub : step.m_aSubstitute)
				{
					if (!sub)
						continue;
					array<string> reached = {};
					ComplainIfSubstitutionMisses(setup, place, sub, refs, reached);
					foreach (string offered : reached)
					{
						if (claimed.Contains(offered))
							WarnSubstitutedTwice(place, offered, sub);
						else
							claimed.Insert(offered);
					}
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void StepDepths(notnull RK29_KitSetup setup, ResourceName composition,
		notnull array<RK29_Override> steps, notnull array<int> outDepths)
	{
		for (int i = 0, n = steps.Count(); i < n; i++)
		{
			outDepths.Insert(0);
		}

		array<ref RK29_KitComposition> ancestors = {};
		array<ResourceName> files = {};
		RK29_LintKit.LoadAncestors(composition, ancestors, files);
		foreach (int depth, RK29_KitComposition ancestor : ancestors)
		{
			array<RK29_Override> inherited = {};
			RK29_OfferContext.CollectSteps(ancestor.m_aOverrides, setup, inherited);
			foreach (int k, RK29_Override step : steps)
			{
				if (HoldsStep(inherited, step))
					outDepths[k] = depth + 1;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HoldsStep(notnull array<RK29_Override> steps, notnull RK29_Override step)
	{
		if (steps.Contains(step))
			return true;
		if (step.m_sId == "")
			return false;

		foreach (RK29_Override other : steps)
		{
			if (other.m_sId == step.m_sId)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectSideClaims(notnull RK29_LintKit kit, int ownSteps, notnull array<string> refs,
		notnull map<string, RK29_Override> outClaims)
	{
		array<RK29_Override> all = kit.m_Ctx.m_aOverrides;
		int sideSteps = all.Count() - ownSteps;
		for (int i = 0; i < sideSteps; i++)
		{
			RK29_Override step = all[i];
			if (!step.m_aSubstitute)
				continue;
			foreach (RK29_OverrideSubstitute sub : step.m_aSubstitute)
			{
				if (!sub)
					continue;
				array<string> reached = {};
				SubstitutionReaches(kit.m_Ctx.m_Setup, sub, refs, reached);
				foreach (string offered : reached)
				{
					outClaims.Set(offered, step);
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnIfSideOutranked(string place,
		notnull map<string, RK29_Override> sideClaims, string offered,
		notnull RK29_Override kitStep)
	{
		RK29_Override sideStep = sideClaims.Get(offered);
		if (!sideStep)
			return;

		RK29_LintReport.Warn(string.Format("%1 substitutes '%2' in its side's override '%3' and again in its own"
			+ " override '%4' - the side's is read first and always loses, so it never runs on this"
			+ " kit; drop one of the two, or leave '%3' off this kit with m_aSideOptOuts",
			place, offered, sideStep.m_sId, kitStep.m_sId));
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnSubstitutedTwice(string place, string offered,
		notnull RK29_OverrideSubstitute later)
	{
		RK29_LintReport.Warn(string.Format("%1 substitutes '%2' twice -"
			+ " '%3' is the later step and wins",
			place, offered, later.m_sTarget));
	}

	//------------------------------------------------------------------------------------------------
	protected static void SubstitutionReaches(notnull RK29_KitSetup setup,
		notnull RK29_OverrideSubstitute sub, notnull array<string> refs,
		notnull array<string> outReached)
	{
		string subWeapon, subGroup, subEntry;
		RK29_OfferPath.SplitTarget(sub.m_sTarget, subWeapon, subGroup, subEntry);
		if (sub.m_sTarget == "" || subEntry != "")
			return;

		foreach (string offered : refs)
		{
			string refWeapon, refGroup, refEntry;
			RK29_OfferPath.SplitTarget(offered, refWeapon, refGroup, refEntry);
			if (refGroup != subGroup)
				continue;
			if (!RK29_OfferPath.TargetsWeapon(subWeapon, setup.GunNames(refWeapon)))
				continue;
			outReached.Insert(offered);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfSubstitutionMisses(notnull RK29_KitSetup setup, string place,
		notnull RK29_OverrideSubstitute sub,
		notnull array<string> refs, notnull array<string> outReached)
	{
		if (sub.m_sTarget == "")
		{
			RK29_LintReport.Complain(string.Format("%1 states a substitution with no"
				+ " target - it addresses nothing", place));
			return;
		}

		// Empty is the removal form, and is how "this weapon takes irons" is authored
		if (sub.m_sReplaceWith != "" && !setup.m_ChoiceGroups.Find(sub.m_sReplaceWith))
			RK29_LintReport.Complain(string.Format("%1 substitutes '%2' with '%3',"
				+ " which is not in any catalog",
				place, sub.m_sTarget, sub.m_sReplaceWith));

		string subWeapon, subGroup, subEntry;
		RK29_OfferPath.SplitTarget(sub.m_sTarget, subWeapon, subGroup, subEntry);
		if (subEntry != "")
		{
			RK29_LintReport.Complain(string.Format("%1 substitutes '%2', which names"
				+ " an ENTRY - a substitution swaps whole groups, so this substitution will never run",
				place, sub.m_sTarget));
			return;
		}

		if (subWeapon != "" && !RK29_LintContext.NamesAGun(setup, subWeapon))
		{
			RK29_LintReport.Complain(string.Format("%1 substitutes '%2', but '%3' is not a gun's name: %4", place,
				sub.m_sTarget, subWeapon, RK29_LintContext.WhyUnknown(setup, subWeapon, RK29_LintAttachments.FIT_GUNS)));
			return;
		}

		int before = outReached.Count();
		SubstitutionReaches(setup, sub, refs, outReached);
		if (outReached.Count() == before)
			RK29_LintReport.Warn(string.Format("%1 substitutes '%2', which"
				+ " matches no group offered there - the step does NOTHING, and a step meant to"
				+ " restrict a kit that does nothing hands the player more than the author"
				+ " intended", place, sub.m_sTarget));
	}
}
