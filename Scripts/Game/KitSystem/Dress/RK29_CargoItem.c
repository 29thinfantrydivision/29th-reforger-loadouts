//------------------------------------------------------------------------------------------------
//! One copy of one item the kit carries.
//------------------------------------------------------------------------------------------------
class RK29_CargoItem
{
	ResourceName m_sPrefab;
	RK29_KitItemBatch m_Batch;
	ref array<RK29_CargoPlace> m_aFits = {};    // where an empty body would take it
	RK29_CargoPlace m_Home;                     // null while it is not on the body
	IEntity m_Entity;
	int m_iPlacedAs = -1;                       // the how-manieth item to go in
	bool m_bInWeaponSlot;

	//------------------------------------------------------------------------------------------------
	void RK29_CargoItem(ResourceName prefab, notnull RK29_KitItemBatch batch)
	{
		m_sPrefab = prefab;
		m_Batch = batch;
	}

	//------------------------------------------------------------------------------------------------
	//! Barely anywhere to go, so others keep out of its way and it out of nobody's.
	bool IsScarce()
	{
		return m_aFits.Count() <= 2;
	}

	//------------------------------------------------------------------------------------------------
	bool MayUse(notnull RK29_CargoPlace place)
	{
		return !m_Batch.m_bCargoOnly || !place.IsMount();
	}

	//------------------------------------------------------------------------------------------------
	bool GoesBefore(notnull RK29_CargoItem other)
	{
		if (m_aFits.Count() != other.m_aFits.Count())
			return m_aFits.Count() < other.m_aFits.Count();
		return RK29_StorageFit.ItemMaxDimension(m_sPrefab) > RK29_StorageFit.ItemMaxDimension(other.m_sPrefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Which of two weapons a free weapon slot helps more: the bigger, then the one with no place yet.
	bool HoldsBetterThan(notnull RK29_CargoItem other)
	{
		float volume = RK29_StorageFit.ItemVolume(m_sPrefab);
		float otherVolume = RK29_StorageFit.ItemVolume(other.m_sPrefab);
		if (volume != otherVolume)
			return volume > otherVolume;
		return !m_Home && other.m_Home != null;
	}
}
