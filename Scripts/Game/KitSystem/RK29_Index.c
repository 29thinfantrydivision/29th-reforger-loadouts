//------------------------------------------------------------------------------------------------
//! Things found by id, in the order their files list them. A repeated id stays in the list, for the
//! checker to report, and the first one is the one found. Nothing is found under an empty id.
//------------------------------------------------------------------------------------------------
class RK29_Index<Class T>
{
	ref array<ref T> m_aAll = {};
	protected ref map<string, T> m_mById = new map<string, T>();

	//------------------------------------------------------------------------------------------------
	void Add(T item)
	{
		if (!item)
			return;

		m_aAll.Insert(item);
		string id = item.Id();
		if (id != "" && !m_mById.Contains(id))
			m_mById.Set(id, item);
	}

	//------------------------------------------------------------------------------------------------
	void AddAll(array<ref T> items)
	{
		if (!items)
			return;

		foreach (T item : items)
			Add(item);
	}

	//------------------------------------------------------------------------------------------------
	T Find(string id)
	{
		return m_mById.Get(id);
	}
}
