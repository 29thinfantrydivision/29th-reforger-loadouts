//------------------------------------------------------------------------------------------------
//! Rules out rows by a kit's exclusions.
//------------------------------------------------------------------------------------------------
class RK29_ExclusionBlocks
{
	//------------------------------------------------------------------------------------------------
	//! The kit's own rulings. Two calls: `weaponTargets` true runs before the weapon pull and rules
	//! on the WEAPON groups an exclusion names (kit-level, so present), false runs late, after the
	//! attachment legality pass, and rules on the other groups it names - a thing that pass blocked
	//! must not then satisfy an exclusion here. PickedCount answering zero for a blocked entry makes that true everywhere at once, and
	//! is why two exclusions pointing at each other terminate. Array order is priority.
	static void EnforceExclusions(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, RK29_KitComposition comp, bool weaponTargets)
	{
		if (!comp || !comp.m_aExclusions)
			return;

		foreach (RK29_Exclusion exclusion : comp.m_aExclusions)
		{
			if (!exclusion || exclusion.m_sWhen == "")
				continue;

			string whenWeapon, whenGroup, whenEntry;
			RK29_OfferPath.SplitTarget(exclusion.m_sWhen, whenWeapon, whenGroup, whenEntry);
			RK29_ResolvedGroup source = RK29_OfferPath.FindGroupOwnedBy(groups, whenWeapon, whenGroup);
			if (!source)
				continue;

			// one a weapon brings is not in the offer before the pull and waits for the late call
			array<RK29_ResolvedGroup> targets = {};
			CollectExclusionTargets(exclusion, groups, targets);
			if (targets.IsEmpty())
				continue;

			// marked whether it fires or not: the warning is about what this choice would do
			MarkExcludes(exclusion, source);
			if (CountHeld(exclusion, source, picks) <= exclusion.m_iMoreThan)
				continue;

			foreach (RK29_ResolvedGroup target : targets)
			{
				if (target.IsWeaponGroup() != weaponTargets)
					continue;

				if (IsRuledOut(exclusion, groups, target, null))
					target.m_bNoneBlocked = true;
				foreach (RK29_ResolvedEntry victim : target.m_aEntries)
				{
					if (victim && IsRuledOut(exclusion, groups, target, victim))
						BlockByExclusion(victim, exclusion, source, picks);
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The groups of this offer the exclusion names, each once.
	static void CollectExclusionTargets(notnull RK29_Exclusion exclusion,
		notnull array<ref RK29_ResolvedGroup> groups, notnull array<RK29_ResolvedGroup> outTargets)
	{
		foreach (string path : exclusion.Named())
		{
			string weaponId, groupId, entryId;
			RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
			RK29_ResolvedGroup target = RK29_OfferPath.FindGroupOwnedBy(groups, weaponId, groupId);
			if (target && !outTargets.Contains(target))
				outTargets.Insert(target);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Whether the exclusion takes this entry of one of its targets away, a null entry asking for
	//! None. A bare "<group>" never names None: blocked, the group can still be left empty, and
	//! kept, it has to be answered. Public so that the menu's note cannot disagree with the block.
	static bool IsRuledOut(notnull RK29_Exclusion exclusion,
		notnull array<ref RK29_ResolvedGroup> groups, notnull RK29_ResolvedGroup target,
		RK29_ResolvedEntry entry)
	{
		bool named = false;
		foreach (string path : exclusion.Named())
		{
			string weaponId, groupId, entryId;
			RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
			if (RK29_OfferPath.FindGroupOwnedBy(groups, weaponId, groupId) != target)
				continue;
			if (!entry)
				named = named || entryId == RK29_KitResolve.NONE_ENTRY;
			else if (entryId != RK29_KitResolve.NONE_ENTRY && RK29_OfferPath.TargetReaches(target, entry, groupId, entryId))
				named = true;
		}
		return named != exclusion.IsAllowOnly();
	}

	//------------------------------------------------------------------------------------------------
	//! How much of what the exclusion watches the kit holds right now.
	protected static int CountHeld(notnull RK29_Exclusion exclusion,
		notnull RK29_ResolvedGroup source, array<ref RK29_ChoicePick> picks)
	{
		string whenWeapon, whenGroup, whenEntry;
		RK29_OfferPath.SplitTarget(exclusion.m_sWhen, whenWeapon, whenGroup, whenEntry);

		if (whenEntry == RK29_KitResolve.NONE_ENTRY)
		{
			// "the group is answering None". Asked of the same function the apply reads, so a
			// rule and the kit can never disagree about what was answered. A withheld None
			// makes the answer real, so this correctly stops firing.
			if (!RK29_GroupAnswer.ExclusiveAnswer(source, picks) && source.NoneAllowed())
				return 1;
			return 0;
		}

		if (RK29_KitResolve.HoldsOneAnswer(source))
		{
			RK29_ResolvedEntry chosen = RK29_GroupAnswer.HeldAnswer(source, picks);
			if (chosen && !chosen.m_bBlocked && RK29_OfferPath.TargetReaches(source, chosen, whenGroup, whenEntry))
				return 1;
			return 0;
		}

		int have = 0;
		foreach (RK29_ResolvedEntry candidate : source.m_aEntries)
		{
			if (candidate && RK29_OfferPath.TargetReaches(source, candidate, whenGroup, whenEntry))
				have += RK29_GroupAnswer.PickedCount(source, candidate, picks);
		}
		return have;
	}

	//------------------------------------------------------------------------------------------------
	protected static void MarkExcludes(notnull RK29_Exclusion exclusion,
		notnull RK29_ResolvedGroup source)
	{
		string whenWeapon, whenGroup, whenEntry;
		RK29_OfferPath.SplitTarget(exclusion.m_sWhen, whenWeapon, whenGroup, whenEntry);
		if (whenEntry == RK29_KitResolve.NONE_ENTRY)
		{
			if (!source.m_aNoneExcludes)
				source.m_aNoneExcludes = {};
			if (!source.m_aNoneExcludes.Contains(exclusion))
				source.m_aNoneExcludes.Insert(exclusion);
			return;
		}

		foreach (RK29_ResolvedEntry trigger : source.m_aEntries)
		{
			if (trigger && RK29_OfferPath.TargetReaches(source, trigger, whenGroup, whenEntry))
				trigger.AddExclusion(exclusion);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void BlockByExclusion(notnull RK29_ResolvedEntry victim,
		notnull RK29_Exclusion exclusion, notnull RK29_ResolvedGroup source,
		array<ref RK29_ChoicePick> picks)
	{
		if (victim.m_bBlocked)
			return;

		string whenWeapon, whenGroup, whenEntry;
		RK29_OfferPath.SplitTarget(exclusion.m_sWhen, whenWeapon, whenGroup, whenEntry);
		if (whenEntry == "" && RK29_KitResolve.HoldsOneAnswer(source))
		{
			RK29_ResolvedEntry chosen = RK29_GroupAnswer.HeldAnswer(source, picks);
			if (chosen)
				whenEntry = chosen.m_sId;
		}
		victim.m_bBlocked = true;
		victim.m_bBlockedMissing = false;
		victim.m_sBlockedGroup = source.m_sId;
		victim.m_sBlockedEntry = whenEntry;
		victim.m_bByRule = true;
		victim.m_iBlockedMoreThan = exclusion.m_iMoreThan;
	}
}
