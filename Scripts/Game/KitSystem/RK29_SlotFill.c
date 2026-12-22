//------------------------------------------------------------------------------------------------
class RK29_SlotFill
{
	//------------------------------------------------------------------------------------------------
	static bool Holds(notnull RK29_ChoiceGroup made, string id)
	{
		foreach (RK29_ChoiceEntryBase e : made.m_aEntries)
		{
			if (RK29_KitResolve.EntryIdOf(e) == id)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static void AddNone(notnull RK29_ChoiceGroup made)
	{
		if (Holds(made, RK29_KitResolve.NONE_ENTRY))
			return;

		RK29_EntryNone none = new RK29_EntryNone();
		none.m_bEnabled = true;
		made.m_aEntries.Insert(none);
	}

	//------------------------------------------------------------------------------------------------
	static array<string> Joined(array<string> first, array<string> second)
	{
		array<string> all = {};
		if (first)
			all.InsertAll(first);
		if (second)
			all.InsertAll(second);
		return all;
	}

	//------------------------------------------------------------------------------------------------
	static void StartOn(notnull RK29_ChoiceGroup made, array<string> ids)
	{
		if (!ids)
			return;

		foreach (string id : ids)
		{
			if (Holds(made, id))
				made.m_aDefaultList.Insert(id);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void StartOnFirst(notnull RK29_ChoiceGroup made)
	{
		foreach (RK29_ChoiceEntryBase e : made.m_aEntries)
		{
			if (!e.m_bDonorOnly)
				made.m_aDefaultList.Insert(RK29_KitResolve.EntryIdOf(e));
		}
	}
}
