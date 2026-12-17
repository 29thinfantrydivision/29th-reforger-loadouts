//------------------------------------------------------------------------------------------------
class RK29_HolidayGarment
{
	int m_iFromMonthDay;
	int m_iToMonthDay;
	string m_sSlot;
	ResourceName m_sPrefab;

	//------------------------------------------------------------------------------------------------
	void RK29_HolidayGarment(int fromMonthDay, int toMonthDay, string slotName, ResourceName prefab)
	{
		m_iFromMonthDay = fromMonthDay;
		m_iToMonthDay = toMonthDay;
		m_sSlot = slotName;
		m_sPrefab = prefab;
	}
}

//------------------------------------------------------------------------------------------------
class RK29_HolidayGear
{
	protected static ref array<ref RK29_HolidayGarment> s_aGarments;

	//------------------------------------------------------------------------------------------------
	protected static array<ref RK29_HolidayGarment> Garments()
	{
		if (s_aGarments)
			return s_aGarments;

		s_aGarments = {};
		s_aGarments.Insert(new RK29_HolidayGarment(1211, 108, "Back",
			"{AB29C0FFEE29E1A0}Prefabs/Items/Equipment/Accessories/29th_XmasLights_Static.et"));
		return s_aGarments;
	}

	//------------------------------------------------------------------------------------------------
	static RK29_KitStruct WithHolidayGear(notnull RK29_KitStruct kit)
	{
		if (!kit.m_bHolidayGear)
			return kit;

		RK29_KitStruct dressed = kit;
		int today = TodayUtc();
		foreach (RK29_HolidayGarment garment : Garments())
		{
			if (!InWindow(today, garment.m_iFromMonthDay, garment.m_iToMonthDay))
				continue;
			if (!RK29_KitCompose.PrefabReadable(garment.m_sPrefab))
				continue;
			if (RK29_KitCompose.ClashesWithWorn(kit.m_mClothing, garment.m_sSlot, garment.m_sPrefab))
				continue;

			if (dressed == kit)
				dressed = kit.DeepCopy();
			dressed.m_mClothing.Set(garment.m_sSlot, garment.m_sPrefab);
		}
		return dressed;
	}

	//------------------------------------------------------------------------------------------------
	protected static int TodayUtc()
	{
		int year, month, day;
		System.GetYearMonthDayUTC(year, month, day);
		return month * 100 + day;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool InWindow(int today, int fromMonthDay, int toMonthDay)
	{
		if (fromMonthDay <= toMonthDay)
			return today >= fromMonthDay && today <= toMonthDay;
		return today >= fromMonthDay || today <= toMonthDay;
	}
}