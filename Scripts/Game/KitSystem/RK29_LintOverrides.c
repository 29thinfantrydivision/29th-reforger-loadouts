//------------------------------------------------------------------------------------------------
//! Checks on exclusions, adjustments and substitutions.
//------------------------------------------------------------------------------------------------
class RK29_LintOverrides
{
	//------------------------------------------------------------------------------------------------
	//! The shape of each exclusion. What its names reach is VerifyTargetsReached's to say.
	//! An exclusion that blocks a weapon runs before the weapons are chosen (RK29_OfferBuilder.BuildOffer),
	//! so its trigger must be a kit-level group: one a weapon owns does not exist yet.
	static void VerifyExclusions(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> weaponOwned = {};
		CollectWeaponOwnedIds(setup, weaponOwned);
		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp || !comp.m_aExclusions)
				continue;

			foreach (RK29_Exclusion exclusion : comp.m_aExclusions)
			{
				if (!exclusion)
					continue;
				bool blocks = exclusion.m_aBlock && !exclusion.m_aBlock.IsEmpty();
				if (blocks == exclusion.IsAllowOnly())
				{
					RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' needs either m_aBlock or"
						+ " m_aAllowOnly", sideKit.NameAsPlayed(), exclusion.m_sWhen), said);
					continue;
				}
				ComplainIfNeverMoreThan(setup, sideKit, exclusion, said);
				foreach (string aimed : exclusion.Named())
				{
					ComplainIfUndoesItself(setup, sideKit, exclusion, aimed, said);
					ComplainIfAimedTooLate(setup, sideKit, weaponOwned, exclusion.m_sWhen, aimed, said);
				}
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 exclusion(s) cannot fire as written",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfAimedTooLate(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit,
		notnull array<string> weaponOwned, string when, string aimed, notnull array<string> said)
	{
		if (IsWeaponGroupTarget(setup, sideKit, aimed)
			&& (IsWeaponOwnedTarget(setup, weaponOwned, when)
			|| IsGearSetOwnedTarget(setup, sideKit, when)))
			RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' reaches '%3': a"
				+ " weapon can only be ruled out by a KIT-LEVEL choice; its trigger is a group"
				+ " a weapon or gear set brings, which exists only after the weapons are chosen",
				sideKit.NameAsPlayed(), when, aimed), said);
		if (IsGearSetChoiceTarget(setup, sideKit, aimed))
			RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' reaches '%3': a gear"
				+ " set and its variant are answered before exclusions run, so the ruled-out one's"
				+ " items are still issued - take it out with an override's m_aContents instead",
				sideKit.NameAsPlayed(), when, aimed), said);
	}

	//------------------------------------------------------------------------------------------------
	//! Does a path name a gear set pick or a variant pick? RK29_GearSetOffer.PullGearSetOwnedGroups
	//! answers both before the late EnforceExclusions, and picks the set's groups and the variant's
	//! changes from those answers. The set's own groups are ordinary targets.
	protected static bool IsGearSetChoiceTarget(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, string path)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
		if (RK29_GearSetGroup.Cast(RK29_LintKit.FindAuthoredGroup(setup, sideKit, groupId)))
			return true;

		return RK29_LintKit.IsGearSetVariantGroup(setup, sideKit, groupId);
	}

	//------------------------------------------------------------------------------------------------
	//! Does a path name a group only a gear set brings - one of its groups or its variant pick? Both
	//! join the offer after the weapon-blocking exclusions have run.
	protected static bool IsGearSetOwnedTarget(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, string path)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
		array<RK29_EntryGearSet> sets = {};
		RK29_LintKit.CollectKitGearSets(setup, sideKit, sets);
		array<string> ids = {};
		foreach (RK29_EntryGearSet gearSet : sets)
			RK29_KitResolve.GearSetGroupIdsOf(gearSet, ids);
		return ids.Contains(groupId);
	}

	//------------------------------------------------------------------------------------------------
	//! The block zeroes what fired it, so the exclusion flips off again on the next resolve.
	protected static void ComplainIfUndoesItself(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull RK29_Exclusion exclusion, string aimed,
		notnull array<string> said)
	{
		string whenWeapon, whenGroup, whenEntry, aimedWeapon, aimedGroup, aimedEntry;
		RK29_OfferPath.SplitTarget(exclusion.m_sWhen, whenWeapon, whenGroup, whenEntry);
		RK29_OfferPath.SplitTarget(aimed, aimedWeapon, aimedGroup, aimedEntry);
		if (whenGroup != aimedGroup || !RK29_LintContext.SameGunAxis(setup, whenWeapon, aimedWeapon))
			return;

		bool hitsItself = (whenEntry == "" || aimedEntry == "" || whenEntry == aimedEntry)
			&& (aimedEntry != RK29_KitResolve.NONE_ENTRY || whenEntry == RK29_KitResolve.NONE_ENTRY);
		if (hitsItself || exclusion.IsAllowOnly())
			RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' names '%3', in the very list that"
				+ " triggers it, so it can undo itself", sideKit.NameAsPlayed(), exclusion.m_sWhen, aimed),
				said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNeverMoreThan(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull RK29_Exclusion exclusion, notnull array<string> said)
	{
		if (exclusion.m_iMoreThan <= 0)
			return;

		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(exclusion.m_sWhen, weaponId, groupId, entryId);
		RK29_ChoiceGroup def = RK29_LintKit.FindAuthoredGroup(setup, sideKit, groupId);
		RK29_ItemGroup item = RK29_ItemGroup.Cast(def);
		if (RK29_SlotGuns.Cast(def) || RK29_SlotClothes.Cast(def) || RK29_AttachmentGroup.Cast(def)
			|| (item && item.m_eKind == RK29_EChoiceKind.EXCLUSIVE))
			RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' waits for more than %3 of a list"
				+ " that holds one pick, so it never happens", sideKit.NameAsPlayed(), exclusion.m_sWhen,
				exclusion.m_iMoreThan), said);
	}

	//------------------------------------------------------------------------------------------------
	//! Whether an exclusion target names one of the kit's weapon slots.
	protected static bool IsWeaponGroupTarget(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, string path)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
		return RK29_SlotGuns.Cast(RK29_LintKit.FindAuthoredGroup(setup, sideKit, groupId)) != null;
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
	protected static void CollectWeaponOwnedIds(notnull RK29_KitSetup setup,
		notnull array<string> outIds)
	{
		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp || !comp.m_aSlotGuns)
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

		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			array<RK29_OverrideSubstitute> subs = {};
			RK29_KitOverrides.CollectSubstitutions(sideKit, sideKit.Composition(),
				setup, subs);
			foreach (RK29_OverrideSubstitute sub : subs)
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
	protected static void ComplainIfAdjustTargetsNone(notnull RK29_SideKit sideKit, string path,
		notnull array<string> said)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
		if (entryId != RK29_KitResolve.NONE_ENTRY)
			return;

		RK29_LintReport.Complain(string.Format("kit '%1' adjusts '%2', but None has no"
			+ " numbers to change - to start on it or take it out of '%3', use m_aDefaultList or"
			+ " m_aRemove in m_aContents", sideKit.m_sKitName, path, groupId), said);
	}

	//------------------------------------------------------------------------------------------------
	//! Adjusts aimed at a list without amounts, and added groups that are in no catalog. The resolver
	//! skips both silently.
	static void VerifyOverrideTargets(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp)
				continue;
			array<RK29_Override> overrides = {};
			RK29_KitOverrides.CollectOverrides(sideKit, comp, setup, overrides);
			foreach (RK29_Override p : overrides)
			{
				if (p.m_aAdjust)
				{
					foreach (RK29_OverrideAdjust adj : p.m_aAdjust)
					{
						if (!adj)
							continue;
						string adjWeapon, adjGroup, adjEntry;
						RK29_OfferPath.SplitTarget(adj.m_sTarget, adjWeapon, adjGroup, adjEntry);
						if (RK29_AttachmentGroup.Cast(setup.FindChoiceGroup(adjGroup))
							|| RK29_LintKit.IsGearSetVariantGroup(setup, sideKit, adjGroup))
							RK29_LintReport.Complain(string.Format("kit '%1' adjusts '%2', but that list has no amounts to"
								+ " change - its start and what it holds are changed in m_aContents",
								sideKit.m_sKitName, adj.m_sTarget), said);
						else if (!RK29_LintContext.IsAmmoList(setup, adjGroup))
							ComplainIfAdjustTargetsNone(sideKit, adj.m_sTarget, said);
					}
				}
				if (p.m_aAddGroups)
				{
					foreach (string addId : p.m_aAddGroups)
					{
						if (addId == "" || setup.FindChoiceGroup(addId))
							continue;
						RK29_LintReport.Complain(string.Format("kit '%1' override '%2' adds group"
							+ " '%3', which is in no catalog", sideKit.m_sKitName, p.m_sId, addId), said);
					}
				}
			}
		}
		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 override target(s) that change nothing",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! An adjustment or exclusion may miss on one kit and reach something on the next - a role's
	//! serve every side - so it is an error only where it reaches nothing on any kit that has it.
	static void VerifyTargetsReached(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> hits = {};
		array<string> misses = {};
		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp)
				continue;

			array<ref RK29_ResolvedGroup> own = {};
			RK29_LintKit.CollectOwnGroups(setup, sideKit, comp, own);
			array<RK29_OverrideSubstitute> subs = {};
			RK29_KitOverrides.CollectSubstitutions(sideKit, comp, setup, subs);

			array<RK29_Override> overrides = {};
			RK29_KitOverrides.CollectOverrides(sideKit, comp, setup, overrides);
			foreach (RK29_Override step : overrides)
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
							+ " m_aContents, or for ammunition a magazine group without it", said);
					RK29_LintReport.TallyChange(what + why, RK29_LintKit.KitReaches(setup, sideKit, own, subs, adj.m_sTarget),
						hits, misses);
				}
			}

			if (!comp.m_aExclusions)
				continue;
			foreach (RK29_Exclusion exclusion : comp.m_aExclusions)
			{
				if (!exclusion)
					continue;
				string rule = string.Format("exclusion on '%1' names '", exclusion.m_sWhen);
				RK29_LintReport.TallyChange(rule + exclusion.m_sWhen + "'" + RK29_LintContext.WhyMissed(setup, exclusion.m_sWhen),
					RK29_LintKit.KitReaches(setup, sideKit, own, subs, exclusion.m_sWhen), hits, misses);

				foreach (string aimed : exclusion.Named())
				{
					RK29_LintReport.TallyChange(rule + aimed + "'" + RK29_LintContext.WhyMissed(setup, aimed),
						RK29_LintKit.KitReaches(setup, sideKit, own, subs, aimed), hits, misses);
				}
				ComplainIfNothingLeft(sideKit, exclusion, own, said);
			}
		}

		foreach (string miss : misses)
		{
			if (!hits.Contains(miss))
				RK29_LintReport.Complain(miss, said);
		}
		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 change(s) or rule(s) that do nothing",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfNothingLeft(notnull RK29_SideKit sideKit,
		notnull RK29_Exclusion exclusion, notnull array<ref RK29_ResolvedGroup> own,
		notnull array<string> said)
	{
		array<RK29_ResolvedGroup> targets = {};
		RK29_ExclusionBlocks.CollectExclusionTargets(exclusion, own, targets);
		foreach (RK29_ResolvedGroup g : targets)
		{
			if (g.m_bShed || (g.m_eKind != RK29_EChoiceKind.EXCLUSIVE && !g.IsWeaponGroup()))
				continue;

			bool answered = g.m_bAllowEmpty && !RK29_ExclusionBlocks.IsRuledOut(exclusion, own, g, null);
			foreach (RK29_ResolvedEntry e : g.m_aEntries)
			{
				if (e && !RK29_ExclusionBlocks.IsRuledOut(exclusion, own, g, e))
					answered = true;
			}
			if (!answered)
				RK29_LintReport.Complain(string.Format("kit '%1' exclusion on '%2' leaves nothing to pick in '%3'",
					sideKit.NameAsPlayed(), exclusion.m_sWhen, g.m_sId), said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A substitution that names nothing is the dangerous config error here, and silent by
	//! construction: a step meant to restrict a kit that reaches no group simply does not run,
	//! and the kit looks exactly like the stock one. So every substitution is measured at boot against
	//! the group references its kit can ever make - the lists it names and its slots, plus the
	//! attachment lists of the slot offering each resolvable weapon, which is exactly what BuildOffer
	//! substitutes at. ERROR: no target, a target naming an entry, or m_sReplaceWith naming a group no catalog holds.
	//! WARNING: a target reaching nothing; two substitutions reaching one reference (the later
	//! wins) from one file, where a later file in the inheritance chain refining an earlier one's
	//! is meant; a side's substitution that one of the kit's own outranks. An empty
	//! m_sReplaceWith is the removal form.
	static void VerifySubstitutions(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> warned = {};

		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (!sideKit)
				continue;
			RK29_KitComposition comp = sideKit.Composition();
			if (!comp)
				continue;

			// the order the resolver reads them in, and therefore what "later wins" is measured
			// against - mirrors RK29_KitOverrides.CollectSubstitutions, which is authored order
			array<RK29_Override> overrides = {};
			RK29_KitOverrides.CollectSteps(comp.m_aOverrides, setup, overrides);
			bool substitutes = false;
			foreach (RK29_Override step : overrides)
			{
				if (step.m_aSubstitute && !step.m_aSubstitute.IsEmpty())
					substitutes = true;
			}
			if (!substitutes)
				continue;

			array<string> refs = {};
			RK29_LintKit.CollectGroupRefs(setup, sideKit, comp, refs);
			array<int> depths = {};
			StepDepths(setup, sideKit.m_sComposition, overrides, depths);
			if (sideKit.m_Specialty)
			{
				array<RK29_Override> fromSpecialty = {};
				RK29_KitOverrides.CollectSteps(sideKit.m_Specialty.m_aOverrides, setup, fromSpecialty);
				// a specialty's step is meant to win over every earlier one, as a deeper file's is
				for (int k = overrides.Count() - fromSpecialty.Count(); k < overrides.Count(); k++)
					depths[k] = -k;
			}
			map<string, RK29_Override> sideClaims = new map<string, RK29_Override>();
			CollectSideClaims(setup, sideKit, comp, overrides.Count(), refs, sideClaims);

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
					ComplainIfSubstitutionMisses(setup, place, sub, refs, reached, warned, said);
					foreach (string offered : reached)
					{
						WarnIfSideOutranked(place, sideClaims, offered, step, warned);
						int earlier;
						bool taken = claimed.Find(offered, earlier);
						if (taken && depths[i] >= depths[earlier])
							WarnSubstitutedTwice(place, offered, sub, warned);
						claimed.Set(offered, i);
					}
				}
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 override substitution(s) cannot run as"
				+ " authored. A substitution names a whole GROUP - \"group\" or \"weapon:group\""
				+ " - and replaces it with another catalog group, or with nothing at all",
				said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	static void VerifySideSubstitutions(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		array<string> warned = {};
		array<string> sides = {};
		foreach (RK29_SideKit first : setup.m_aKits)
		{
			if (!first || !first.m_aSideOverrides || sides.Contains(first.m_sSideFactionKey))
				continue;
			sides.Insert(first.m_sSideFactionKey);

			array<string> refs = {};
			foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
			{
				if (!sideKit || sideKit.m_sSideFactionKey != first.m_sSideFactionKey)
					continue;
				RK29_KitComposition comp = sideKit.Composition();
				if (comp)
					RK29_LintKit.CollectGroupRefs(setup, sideKit, comp, refs);
			}

			array<RK29_Override> overrides = {};
			RK29_KitOverrides.CollectSteps(first.m_aSideOverrides, setup, overrides);
			string place = "side '" + first.m_sSideFactionKey + "'";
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
					ComplainIfSubstitutionMisses(setup, place, sub, refs, reached, warned, said);
					foreach (string offered : reached)
					{
						if (claimed.Contains(offered))
							WarnSubstitutedTwice(place, offered, sub, warned);
						else
							claimed.Insert(offered);
					}
				}
			}
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 side substitution(s) cannot run as"
				+ " authored", said.Count()), LogLevel.ERROR);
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
			RK29_KitOverrides.CollectSteps(ancestor.m_aOverrides, setup, inherited);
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
	protected static void CollectSideClaims(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		notnull RK29_KitComposition comp, int ownSteps, notnull array<string> refs,
		notnull map<string, RK29_Override> outClaims)
	{
		array<RK29_Override> all = {};
		RK29_KitOverrides.CollectOverrides(sideKit, comp, setup, all);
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
				SubstitutionReaches(setup, sub, refs, reached);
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
		notnull RK29_Override kitStep, notnull array<string> warned)
	{
		RK29_Override sideStep = sideClaims.Get(offered);
		if (!sideStep)
			return;

		RK29_LintReport.Warn(string.Format("%1 substitutes '%2' in its side's override '%3' and again in its own"
			+ " override '%4' - the side's is read first and always loses, so it never runs on this"
			+ " kit; drop one of the two, or leave '%3' off this kit with m_aSideOptOuts",
			place, offered, sideStep.m_sId, kitStep.m_sId), warned);
	}

	//------------------------------------------------------------------------------------------------
	protected static void WarnSubstitutedTwice(string place, string offered,
		notnull RK29_OverrideSubstitute later, notnull array<string> warned)
	{
		RK29_LintReport.Warn(string.Format("%1 substitutes '%2' twice -"
			+ " '%3' is the later step and wins",
			place, offered, later.m_sTarget), warned);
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
	//! What can never run goes to `said`, warnings to `warned`, which is not counted: one that
	//! reaches nothing is authored wrongly but is not malformed.
	protected static void ComplainIfSubstitutionMisses(notnull RK29_KitSetup setup, string place,
		notnull RK29_OverrideSubstitute sub,
		notnull array<string> refs, notnull array<string> outReached,
		notnull array<string> warned, notnull array<string> said)
	{
		if (sub.m_sTarget == "")
		{
			RK29_LintReport.Complain(string.Format("%1 states a substitution with no"
				+ " target - it addresses nothing", place), said);
			return;
		}

		// Empty is the removal form, and is how "this weapon takes irons" is authored
		if (sub.m_sReplaceWith != "" && !setup.FindChoiceGroup(sub.m_sReplaceWith))
			RK29_LintReport.Complain(string.Format("%1 substitutes '%2' with '%3',"
				+ " which is not in any catalog",
				place, sub.m_sTarget, sub.m_sReplaceWith), said);

		string subWeapon, subGroup, subEntry;
		RK29_OfferPath.SplitTarget(sub.m_sTarget, subWeapon, subGroup, subEntry);
		if (subEntry != "")
		{
			RK29_LintReport.Complain(string.Format("%1 substitutes '%2', which names"
				+ " an ENTRY - a substitution swaps whole groups, so this substitution will never run",
				place, sub.m_sTarget), said);
			return;
		}

		if (subWeapon != "" && !RK29_LintContext.NamesAGun(setup, subWeapon))
		{
			RK29_LintReport.Complain(string.Format("%1 substitutes '%2', but '%3' is not a gun's name: %4", place,
				sub.m_sTarget, subWeapon, RK29_LintContext.WhyUnknown(setup, subWeapon, RK29_LintAttachments.FIT_GUNS)), said);
			return;
		}

		int before = outReached.Count();
		SubstitutionReaches(setup, sub, refs, outReached);
		if (outReached.Count() == before)
			RK29_LintReport.Warn(string.Format("%1 substitutes '%2', which"
				+ " matches no group offered there - the step does NOTHING, and a step meant to"
				+ " restrict a kit that does nothing hands the player more than the author"
				+ " intended", place, sub.m_sTarget), warned);
	}
}
