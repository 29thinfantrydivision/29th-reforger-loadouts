//------------------------------------------------------------------------------------------------
//! A kit settled for one list of picks: what is worn and carried, and what to do to each gun once it
//! is on the body. RK29_KitIssue makes it, RK29_KitApply puts it on.
//------------------------------------------------------------------------------------------------
class RK29_ResolvedKit
{
	ref RK29_KitStruct m_Kit;
	ref array<ref RK29_AttachmentOrder> m_aOrders = {};

	//! Weapon slot -> what that gun starts loaded with. A list, since a launcher under the barrel is
	//! a second chamber on the same gun.
	ref map<int, ref array<ref RK29_LoadedPick>> m_mLoaded = new map<int, ref array<ref RK29_LoadedPick>>();

	//------------------------------------------------------------------------------------------------
	void Load(int slot, notnull RK29_LoadedPick pick)
	{
		array<ref RK29_LoadedPick> forSlot = m_mLoaded.Get(slot);
		if (!forSlot)
		{
			forSlot = {};
			m_mLoaded.Set(slot, forSlot);
		}
		forSlot.Insert(pick);
	}

	//------------------------------------------------------------------------------------------------
	//! One loader order per chamber: a second pool feeding it would load it twice, the last Seat winning.
	bool HasLoaderOrder(int slot, bool underbarrel)
	{
		array<ref RK29_LoadedPick> forSlot = m_mLoaded.Get(slot);
		if (!forSlot)
			return false;
		foreach (RK29_LoadedPick pick : forSlot)
		{
			if (pick && pick.m_Loader && pick.m_bUnderbarrel == underbarrel)
				return true;
		}
		return false;
	}
}
