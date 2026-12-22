//------------------------------------------------------------------------------------------------
//! How many magnified sights a kit is carrying, for the briefing count.
//------------------------------------------------------------------------------------------------
class RK29_MagnifiedTally
{
	//------------------------------------------------------------------------------------------------
	//! Counted per weapon slot, not per group: several groups can offer glass for one seat, and one
	//! rail must not count twice.
	//!
	//! DO NOT make it read anything but the offer: RK29_KitCounts remembers the answer until the tags
	//! change, and nothing else makes it forget.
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

			// the apply's read: a pick naming a blocked glass seats the default, not that glass
			RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, offer.m_aPicks);
			if (!chosen)
				continue;

			if (g.IsMagnified(chosen))
				magnifiedSlots.Insert(slot);
		}

		return magnifiedSlots.Count();
	}
}
