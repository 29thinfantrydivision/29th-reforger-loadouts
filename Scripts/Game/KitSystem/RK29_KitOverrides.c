//------------------------------------------------------------------------------------------------
//! Collects the overrides that apply to a kit, from its side and from its own file.
//------------------------------------------------------------------------------------------------
class RK29_KitOverrides
{
	//============================================================================================
	// Substitution
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	//! A kit's doctrine in the one order every verb reads it: its side's steps, then its own. The
	//! side only fills in what the kit leaves unsaid, so it is read first and the later step wins.
	static void CollectOverrides(notnull RK29_SideKit sideKit, RK29_KitComposition comp,
		RK29_KitSetup setup, notnull array<RK29_Override> outOverrides)
	{
		if (!comp)
			return;

		CollectSideOverrides(sideKit, comp, setup, outOverrides);
		CollectSteps(comp.m_aOverrides, setup, outOverrides);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectSideOverrides(notnull RK29_SideKit sideKit,
		notnull RK29_KitComposition comp, RK29_KitSetup setup,
		notnull array<RK29_Override> outOverrides)
	{
		array<RK29_Override> side = {};
		CollectSteps(sideKit.m_aSideOverrides, setup, side);
		foreach (RK29_Override step : side)
		{
			if (!OptsOutOfSide(comp, step.m_sId))
				outOverrides.Insert(step);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool OptsOutOfSide(notnull RK29_KitComposition comp, string sideId)
	{
		return comp.m_aSideOptOuts && comp.m_aSideOptOuts.Contains(sideId);
	}

	//------------------------------------------------------------------------------------------------
	//! The one reader of an authored override list, in authored order - an inline step and a
	//! reference are ordered against each other by where they sit, not by their kind.
	//! Borrowed pointers: the catalog, the kit and the composition all outlive the resolve.
	static void CollectSteps(array<ref RK29_OverrideStep> steps, RK29_KitSetup setup,
		notnull array<RK29_Override> outOverrides)
	{
		if (!steps)
			return;

		foreach (RK29_OverrideStep step : steps)
		{
			if (!step)
				continue;

			RK29_Override inlineStep = RK29_Override.Cast(step);
			if (inlineStep)
			{
				outOverrides.Insert(inlineStep);
				continue;
			}

			RK29_OverrideRef byName = RK29_OverrideRef.Cast(step);
			if (!byName || byName.m_sOverride == "" || !setup)
				continue;

			RK29_Override shared = setup.FindOverride(byName.m_sOverride);
			if (shared)
				outOverrides.Insert(shared);
			else
				RK29_KitResolve.ComplainOnce(string.Format("[RK29] a kit or side names override '%1', which is in no"
					+ " override catalog", byName.m_sOverride), LogLevel.ERROR);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Every substitution this kit's overrides state, flattened in CollectOverrides' order.
	//! Borrowed pointers: read, never written, and outliving the resolve.
	static void CollectSubstitutions(notnull RK29_SideKit sideKit,
		RK29_KitComposition comp, RK29_KitSetup setup,
		notnull array<RK29_OverrideSubstitute> outSubs)
	{
		if (!comp)
			return;

		array<RK29_Override> overrides = {};
		CollectOverrides(sideKit, comp, setup, overrides);
		CollectFrom(overrides, outSubs);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectFrom(array<RK29_Override> steps,
		notnull array<RK29_OverrideSubstitute> outSubs)
	{
		if (!steps)
			return;

		foreach (RK29_Override step : steps)
		{
			if (!step || !step.m_aSubstitute)
				continue;
			foreach (RK29_OverrideSubstitute sub : step.m_aSubstitute)
			{
				// an empty target would match the ammo group of any weapon whose group id is empty
				if (sub && sub.m_sTarget != "")
					outSubs.Insert(sub);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! True and the id to offer, or FALSE when a substitution removes the reference outright.
	//!
	//! Later wins, as for every other verb: the last step whose target covers this reference decides.
	//! A second substitution over the same reference, and an entry axis (ignored - a substitution
	//! swaps whole groups), are both named at boot by RK29_LintOverrides.VerifySubstitutions, never here.
	static bool SubstitutedGroupId(notnull array<RK29_OverrideSubstitute> subs,
		RK29_GunNames owner, string groupId, out string outGroupId)
	{
		outGroupId = groupId;
		bool offered = true;

		foreach (RK29_OverrideSubstitute sub : subs)
		{
			string subWeapon, subGroup, subEntry;
			RK29_OfferPath.SplitTarget(sub.m_sTarget, subWeapon, subGroup, subEntry);
			if (subEntry != "")
				continue;
			if (subGroup != groupId)
				continue;
			if (!RK29_OfferPath.TargetsWeapon(subWeapon, owner))
				continue;

			outGroupId = sub.m_sReplaceWith;
			offered = sub.m_sReplaceWith != "";
		}

		return offered;
	}
}
