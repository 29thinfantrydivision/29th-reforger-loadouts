//------------------------------------------------------------------------------------------------
enum RK29_EGunCategory
{
	NONE = 0,
	RIFLES = 1 << 0,
	CARBINES = 1 << 1,
	SMGS = 1 << 2,
	SHOTGUNS = 1 << 3,
	MACHINE_GUNS = 1 << 4,
	GRENADE_LAUNCHERS = 1 << 5,
	LAUNCHERS = 1 << 6,
	SIDEARMS = 1 << 7,
	BADGE = 1 << 8,
	DONOR = 1 << 9
}

//------------------------------------------------------------------------------------------------
class RK29_GunFilterFile : JsonApiStruct
{
	bool m_bHideBadgeGuns;
	bool m_bHideDonorGuns;

	//------------------------------------------------------------------------------------------------
	void RK29_GunFilterFile()
	{
		RegV("m_bHideBadgeGuns");
		RegV("m_bHideDonorGuns");
	}
}

//------------------------------------------------------------------------------------------------
class RK29_GunFilter
{
	protected static const string FILTER_FILE = "$profile:RK29_GunFilter.json";
	protected static const int LONG_LIST = 10;

	protected int m_iHidden;
	protected int m_iRememberedHidden;

	//------------------------------------------------------------------------------------------------
	void Load()
	{
		RK29_GunFilterFile file = new RK29_GunFilterFile();
		m_iRememberedHidden = RK29_EGunCategory.NONE;
		if (RK29_ProfileFile.Read(file, FILTER_FILE))
		{
			if (file.m_bHideBadgeGuns)
				m_iRememberedHidden |= RK29_EGunCategory.BADGE;
			if (file.m_bHideDonorGuns)
				m_iRememberedHidden |= RK29_EGunCategory.DONOR;
		}

		Reset();
	}

	//------------------------------------------------------------------------------------------------
	void Reset()
	{
		m_iHidden = m_iRememberedHidden;
	}

	//------------------------------------------------------------------------------------------------
	bool IsShown(int categories)
	{
		return (m_iHidden & categories) == 0;
	}

	//------------------------------------------------------------------------------------------------
	void Toggle(int categories)
	{
		if (IsShown(categories))
			m_iHidden |= categories;
		else
			m_iHidden &= ~categories;

		if (categories == RK29_EGunCategory.BADGE || categories == RK29_EGunCategory.DONOR)
			Remember(categories);
	}

	//------------------------------------------------------------------------------------------------
	void Keep(notnull array<RK29_ResolvedEntry> rows)
	{
		array<RK29_ResolvedEntry> kept = {};
		foreach (RK29_ResolvedEntry e : rows)
		{
			if (IsShown(CategoryOf(e)))
				kept.Insert(e);
		}

		rows.Copy(kept);
	}

	//------------------------------------------------------------------------------------------------
	protected void Remember(RK29_EGunCategory category)
	{
		if (IsShown(category))
			m_iRememberedHidden &= ~category;
		else
			m_iRememberedHidden |= category;

		RK29_GunFilterFile file = new RK29_GunFilterFile();
		file.m_bHideBadgeGuns = (m_iRememberedHidden & RK29_EGunCategory.BADGE) != 0;
		file.m_bHideDonorGuns = (m_iRememberedHidden & RK29_EGunCategory.DONOR) != 0;
		if (!RK29_ProfileFile.Write(file, FILTER_FILE))
			Print("[RK29] " + FILTER_FILE + " could not be written - the Badge and Donor filters are not remembered",
				LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsNeeded(notnull array<RK29_ResolvedEntry> rows)
	{
		return rows.Count() >= LONG_LIST
			|| CountOf(rows, RK29_EGunCategory.BADGE) > 0
			|| CountOf(rows, RK29_EGunCategory.DONOR) > 0;
	}

	//------------------------------------------------------------------------------------------------
	static int CountOf(notnull array<RK29_ResolvedEntry> rows, RK29_EGunCategory category)
	{
		int count;
		foreach (RK29_ResolvedEntry e : rows)
		{
			if (CategoryOf(e) == category)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	static void CategoriesIn(notnull array<RK29_ResolvedEntry> rows,
		notnull array<RK29_EGunCategory> outCategories)
	{
		array<int> all = {};
		SCR_Enum.GetEnumValues(RK29_EGunCategory, all);
		foreach (int category : all)
		{
			if (category != RK29_EGunCategory.NONE && CountOf(rows, category) > 0)
				outCategories.Insert(category);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_EGunCategory CategoryOf(notnull RK29_ResolvedEntry e)
	{
		if (e.IsDonorOnly())
			return RK29_EGunCategory.DONOR;
		if (e.Badge() != RK29_EBadge.NONE)
			return RK29_EGunCategory.BADGE;

		RK29_WeaponDef gun = RK29_WeaponDef.Cast(e.m_Gear);
		if (!gun)
			return RK29_EGunCategory.NONE;

		switch (gun.m_eType)
		{
			case RK29_EGunType.ASSAULT_RIFLE:
			case RK29_EGunType.BATTLE_RIFLE:
			case RK29_EGunType.BOLT_ACTION_RIFLE:
			case RK29_EGunType.AUTOMATIC_RIFLE:
				return RK29_EGunCategory.RIFLES;

			case RK29_EGunType.CARBINE:
				return RK29_EGunCategory.CARBINES;

			case RK29_EGunType.SMG:
				return RK29_EGunCategory.SMGS;

			case RK29_EGunType.DOUBLE_BARREL_SHOTGUN:
			case RK29_EGunType.SEMI_AUTO_SHOTGUN:
			case RK29_EGunType.PUMP_SHOTGUN:
				return RK29_EGunCategory.SHOTGUNS;

			case RK29_EGunType.LIGHT_MACHINE_GUN:
			case RK29_EGunType.GENERAL_PURPOSE_MACHINE_GUN:
				return RK29_EGunCategory.MACHINE_GUNS;

			case RK29_EGunType.STANDALONE_GRENADE_LAUNCHER:
				return RK29_EGunCategory.GRENADE_LAUNCHERS;

			case RK29_EGunType.DISPOSABLE_LAUNCHER:
			case RK29_EGunType.REUSABLE_LAUNCHER:
				return RK29_EGunCategory.LAUNCHERS;

			case RK29_EGunType.SIDEARM:
				return RK29_EGunCategory.SIDEARMS;
		}

		return RK29_EGunCategory.NONE;
	}

	//------------------------------------------------------------------------------------------------
	static string NameOf(RK29_EGunCategory category)
	{
		switch (category)
		{
			case RK29_EGunCategory.RIFLES:				return "Rifles";
			case RK29_EGunCategory.CARBINES:			return "Carbines";
			case RK29_EGunCategory.SMGS:				return "SMGs";
			case RK29_EGunCategory.SHOTGUNS:			return "Shotguns";
			case RK29_EGunCategory.MACHINE_GUNS:		return "Machine guns";
			case RK29_EGunCategory.GRENADE_LAUNCHERS:	return "Grenade launchers";
			case RK29_EGunCategory.LAUNCHERS:			return "Launchers";
			case RK29_EGunCategory.SIDEARMS:			return "Sidearms";
			case RK29_EGunCategory.BADGE:				return "Badge";
			case RK29_EGunCategory.DONOR:				return "Donor";
		}

		return "";
	}
}
