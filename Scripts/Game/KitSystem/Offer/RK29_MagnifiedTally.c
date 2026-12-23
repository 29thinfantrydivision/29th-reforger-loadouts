//------------------------------------------------------------------------------------------------
//! How many magnified sights a kit is carrying, for the briefing count.
//------------------------------------------------------------------------------------------------
class RK29_MagnifiedTally
{
	//------------------------------------------------------------------------------------------------
	//! Counted per weapon slot: several groups can offer sights for one rail. Read nothing but the offer
	//! here: RK29_KitCounts keeps the answer until the tags change.
	static int MagnifiedCount(notnull RK29_KitOffer offer)
	{
		array<int> magnifiedSlots = {};
		foreach (RK29_ResolvedGroup g : offer.m_aGroups)
		{
			if (!g || !g.m_bIsOpticsPoint)
				continue;

			int slot;
			if (!offer.Claims().SlotFor(g, slot))
				continue;
			if (magnifiedSlots.Contains(slot))
				continue;

			// the apply's read: a pick naming a blocked sight seats the default
			RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, offer.m_aPicks);
			if (!chosen)
				continue;

			if (g.IsMagnified(chosen))
				magnifiedSlots.Insert(slot);
		}

		return magnifiedSlots.Count();
	}
}
