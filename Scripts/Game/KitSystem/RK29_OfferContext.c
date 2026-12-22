//------------------------------------------------------------------------------------------------
//! What decides which gear one kit is offered: its side, the tags switched off for it, and its
//! overrides in the order they run - the side's first, so the kit's own win. Borrowed pointers: the
//! catalogs and rosters outlive it.
//------------------------------------------------------------------------------------------------
class RK29_OfferContext
{
	RK29_KitSetup m_Setup;
	RK29_SideKit m_SideKit;
	ref RK29_KitComposition m_Kit;      // null for a roster row without a kit file
	string m_sFactionKey;
	ref RK29_TagsOff m_TagsOff = new RK29_TagsOff();
	ref array<RK29_Override> m_aOverrides = {};
	ref array<RK29_OverrideSubstitute> m_aSubstitutes = {};

	//------------------------------------------------------------------------------------------------
	//! With the tags as they are switched now.
	static RK29_OfferContext Of(notnull RK29_SideKit sideKit, notnull RK29_KitSetup setup)
	{
		RK29_OfferContext ctx = EveryTagOn(sideKit, setup);
		RK29_KitTags.CollectOff(setup, ctx.m_sFactionKey, RK29_KitTags.RoleOf(sideKit), ctx.m_TagsOff);
		return ctx;
	}

	//------------------------------------------------------------------------------------------------
	static RK29_OfferContext EveryTagOn(notnull RK29_SideKit sideKit, notnull RK29_KitSetup setup)
	{
		RK29_OfferContext ctx = new RK29_OfferContext();
		ctx.m_Setup = setup;
		ctx.m_SideKit = sideKit;
		ctx.m_Kit = sideKit.Composition();
		ctx.m_sFactionKey = sideKit.m_sSideFactionKey;
		if (ctx.m_Kit)
			ctx.CollectOverrides();
		return ctx;
	}

	//------------------------------------------------------------------------------------------------
	//! Which row of the ammunition amounts the kit reads.
	string Load()
	{
		if (!m_Kit || m_Kit.m_sAmmoLoad == "")
			return RK29_AmmoCell.NORMAL;
		return m_Kit.m_sAmmoLoad;
	}

	//------------------------------------------------------------------------------------------------
	//! A side step the kit opts out of by id is left out.
	protected void CollectOverrides()
	{
		array<RK29_Override> side = {};
		CollectSteps(m_SideKit.m_aSideOverrides, m_Setup, side);
		foreach (RK29_Override step : side)
		{
			if (!m_Kit.m_aSideOptOuts || !m_Kit.m_aSideOptOuts.Contains(step.m_sId))
				m_aOverrides.Insert(step);
		}
		CollectSteps(m_Kit.m_aOverrides, m_Setup, m_aOverrides);

		foreach (RK29_Override made : m_aOverrides)
		{
			if (!made.m_aSubstitute)
				continue;
			foreach (RK29_OverrideSubstitute sub : made.m_aSubstitute)
			{
				// an empty target would match the ammo group of any weapon whose group id is empty
				if (sub && sub.m_sTarget != "")
					m_aSubstitutes.Insert(sub);
			}
		}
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
				RK29_Log.Once(string.Format("[RK29] a kit or side names override '%1', which is in no"
					+ " override catalog", byName.m_sOverride), LogLevel.ERROR);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The list the kit draws from where it names `groupId`, on gun `owner` if a gun brings it. False
	//! when a substitution takes the list away. The last one to cover it decides; an entry path is
	//! ignored, since a substitution swaps whole lists.
	bool ListInstead(RK29_GunNames owner, string groupId, out string outGroupId)
	{
		outGroupId = groupId;
		bool offered = true;

		foreach (RK29_OverrideSubstitute sub : m_aSubstitutes)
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
