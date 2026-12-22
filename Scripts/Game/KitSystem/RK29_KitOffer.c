//------------------------------------------------------------------------------------------------
//! What one kit is offered for one list of picks, built by RK29_OfferBuilder.Build.
//------------------------------------------------------------------------------------------------
class RK29_KitOffer
{
	ref RK29_OfferContext m_Context;    // of the kit as played: a specialty's, where the kit has them
	ref array<ref RK29_ResolvedGroup> m_aGroups = {};
	ref array<ref RK29_ChoicePick> m_aPicks = {};

	//------------------------------------------------------------------------------------------------
	void RK29_KitOffer(notnull RK29_OfferContext ctx, array<ref RK29_ChoicePick> picks)
	{
		m_Context = ctx;
		if (picks)
			RK29_ChoicePicks.Copy(picks, m_aPicks);
	}

	//------------------------------------------------------------------------------------------------
	//! The first group whose picks fall short of its floor, by id, or "" when every pool is
	//! satisfied. The server's own reading of what the picker refuses to send: the offer is rebuilt
	//! from the kit and the wire, so a hand-made request is measured against the numbers the menu had.
	string FirstUnderMinGroup()
	{
		foreach (RK29_ResolvedGroup g : m_aGroups)
		{
			if (g && g.UnderMin(RK29_GroupAnswer.SpendOf(g, m_aPicks)))
				return g.m_sId;
		}
		return "";
	}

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
}
