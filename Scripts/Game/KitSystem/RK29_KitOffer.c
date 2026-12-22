//------------------------------------------------------------------------------------------------
//! What one kit offers for one list of picks.
//------------------------------------------------------------------------------------------------
class RK29_KitOffer
{
	//------------------------------------------------------------------------------------------------
	static RK29_ResolvedGroup FindGroup(notnull array<ref RK29_ResolvedGroup> groups, string id)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (g && g.m_sId == id)
				return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	static void CollectIds(notnull array<ref RK29_ResolvedGroup> groups, int from,
		notnull array<string> outIds)
	{
		for (int i = from; i < groups.Count(); i++)
		{
			RK29_ResolvedGroup g = groups[i];
			if (g && g.m_sId != "" && !outIds.Contains(g.m_sId))
				outIds.Insert(g.m_sId);
		}
	}

	//------------------------------------------------------------------------------------------------
	static string LoadOf(RK29_KitComposition comp)
	{
		if (!comp || comp.m_sAmmoLoad == "")
			return RK29_AmmoCell.NORMAL;
		return comp.m_sAmmoLoad;
	}

	//------------------------------------------------------------------------------------------------
	//! The first group of this kit's offer whose picks fall short of its floor, by id, or "" when
	//! every pool is satisfied. The server's own reading of what the picker refuses to send: the
	//! offer is rebuilt here from the kit and the wire, so a hand-made request is measured against
	//! the same numbers the menu measured.
	static string FirstUnderMinGroup(RK29_SideKit sideKit, RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks)
	{
		if (!sideKit || !setup)
			return "";

		array<ref RK29_ResolvedGroup> offer = {};
		RK29_OfferBuilder.BuildOffer(sideKit, setup, picks, offer);
		foreach (RK29_ResolvedGroup g : offer)
		{
			if (g && g.UnderMin(RK29_GroupAnswer.SpendOf(g, picks)))
				return g.m_sId;
		}
		return "";
	}
}
