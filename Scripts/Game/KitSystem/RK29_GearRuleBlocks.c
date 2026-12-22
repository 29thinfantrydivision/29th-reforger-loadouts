//------------------------------------------------------------------------------------------------
//! Rules out garments by the gun a player holds.
//------------------------------------------------------------------------------------------------
class RK29_GearRuleBlocks
{
	//------------------------------------------------------------------------------------------------
	static void EnforceGearRules(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsClothingGroup())
				continue;

			foreach (RK29_ResolvedEntry e : g.m_aEntries)
			{
				array<RK29_IndexedFitRule> rules = {};
				CollectGearRules(setup, e, rules);
				if (!rules.IsEmpty())
					EnforceGearRulesOn(g, e, rules, groups, picks, setup);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static void CollectGearRules(notnull RK29_KitSetup setup, RK29_ResolvedEntry e,
		notnull array<RK29_IndexedFitRule> outRules)
	{
		if (!e)
			return;

		RK29_EntryGarment worn = RK29_EntryGarment.Cast(e.m_Def);
		if (!worn)
			return;

		RK29_GarmentDef def = setup.m_Garments.Find(worn.m_sGarment);
		if (def)
			setup.FitRules().CollectGarmentRules(def, outRules);
	}

	//------------------------------------------------------------------------------------------------
	protected static void EnforceGearRulesOn(notnull RK29_ResolvedGroup g,
		notnull RK29_ResolvedEntry e, notnull array<RK29_IndexedFitRule> rules,
		notnull array<ref RK29_ResolvedGroup> groups, array<ref RK29_ChoicePick> picks,
		notnull RK29_KitSetup setup)
	{
		RK29_ResolvedGroup source = FindGearRuleSource(groups, rules, setup);
		if (source)
			MarkGearRuled(source, rules, g.m_sId + "/" + e.m_sId, setup);

		foreach (RK29_ResolvedGroup guns : groups)
		{
			if (guns && guns.IsWeaponGroup()
				&& GearRulesAllow(rules, RK29_GroupAnswer.ExclusiveAnswer(guns, picks), setup))
				return;
		}

		RK29_ResolvedEntry held;
		if (source)
		{
			held = RK29_GroupAnswer.ExclusiveAnswer(source, picks);
			if (!held)
				return;
		}
		if (e.m_bBlocked)
			return;

		e.m_bBlocked = true;
		e.m_bBlockedMissing = false;
		e.m_bByRule = true;
		if (!held)
			return;

		e.m_sBlockedGroup = source.m_sId;
		e.m_sBlockedEntry = held.m_sId;
	}

	//------------------------------------------------------------------------------------------------
	static RK29_ResolvedGroup FindGearRuleSource(notnull array<ref RK29_ResolvedGroup> groups,
		notnull array<RK29_IndexedFitRule> rules, notnull RK29_KitSetup setup)
	{
		foreach (RK29_ResolvedGroup guns : groups)
		{
			if (!guns || !guns.IsWeaponGroup())
				continue;

			foreach (RK29_ResolvedEntry gun : guns.m_aEntries)
			{
				if (GearRulesAllow(rules, gun, setup))
					return guns;
			}
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	static bool GearRulesAllow(notnull array<RK29_IndexedFitRule> rules, RK29_ResolvedEntry gun,
		notnull RK29_KitSetup setup)
	{
		if (!gun)
			return false;

		RK29_EntryWeapon held = RK29_EntryWeapon.Cast(gun.m_Def);
		if (!held)
			return false;

		RK29_GunNames names = setup.GunNames(held.m_sWeapon);
		return names && RK29_FitRuleIndex.AllAllow(rules, names);
	}

	//------------------------------------------------------------------------------------------------
	protected static void MarkGearRuled(notnull RK29_ResolvedGroup source,
		notnull array<RK29_IndexedFitRule> rules, string what, notnull RK29_KitSetup setup)
	{
		foreach (RK29_ResolvedEntry gun : source.m_aEntries)
		{
			if (!gun || GearRulesAllow(rules, gun, setup))
				continue;

			RK29_Exclusion ruled = new RK29_Exclusion();
			ruled.m_aBlock = {what};
			gun.AddExclusion(ruled);
		}
	}
}
