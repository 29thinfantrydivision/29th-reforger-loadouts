//------------------------------------------------------------------------------------------------
//! What a magazine prefab says about itself: its well and how many rounds it holds.
//------------------------------------------------------------------------------------------------
class RK29_MagazineFacts
{
	protected static ref map<ResourceName, bool> s_mMagazineCache = new map<ResourceName, bool>();
	protected static ref map<ResourceName, int> s_mMagCapacityCache = new map<ResourceName, int>();
	protected static ref map<ResourceName, string> s_mMagWellCache = new map<ResourceName, string>();

	//------------------------------------------------------------------------------------------------
	//! The well the item goes into, read off its magazine component. Not RK29_GunFacts.WellsOf: a spare M72
	//! is itself a weapon, and that would answer with its own muzzle's well.
	protected static string MagazineWellOf(ResourceName round)
	{
		string well;
		if (s_mMagWellCache.Find(round, well))
			return well;

		well = "";
		Resource res = Resource.Load(round);
		if (res.IsValid())
		{
			IEntitySource src = res.GetResource().ToEntitySource();
			if (src)
			{
				for (int i = 0, n = src.GetComponentCount(); i < n; i++)
					CollectMagazineWell(src.GetComponent(i), well, 0);
			}
		}
		s_mMagWellCache.Set(round, well);
		return well;
	}

	//------------------------------------------------------------------------------------------------
	//! inout, because the value is read on entry: a well already found stops the recursion.
	protected static void CollectMagazineWell(BaseContainer c, inout string inoutWell, int depth)
	{
		if (!c || depth > 4 || inoutWell != "")
			return;

		if (IsMagazineClass(c.GetClassName()))
		{
			BaseContainer well = c.GetObject("MagazineWell");
			if (well)
			{
				inoutWell = well.GetClassName();
				return;
			}
		}

		BaseContainerList children = c.GetObjectArray("components");
		if (!children)
			return;
		for (int i = 0, n = children.Count(); i < n; i++)
			CollectMagazineWell(children.Get(i), inoutWell, depth + 1);
	}

	//------------------------------------------------------------------------------------------------
	//! Which chamber of the weapon takes the round, found by its well. An M72 has no magazine component, so
	//! it chambers nowhere.
	static RK29_ELoadedSeat DeriveLoadedSeat(ResourceName weapon, ResourceName round)
	{
		if (weapon == ResourceName.Empty || round == ResourceName.Empty)
			return RK29_ELoadedSeat.NONE;

		string well = MagazineWellOf(round);
		if (well == "")
			return RK29_ELoadedSeat.NONE;

		if (RK29_GunFacts.WellsOf(weapon).Contains(well))
			return RK29_ELoadedSeat.OWN_MUZZLE;
		if (RK29_GunFacts.SeatedWellsOf(weapon).Contains(well))
			return RK29_ELoadedSeat.UNDERBARREL;

		return RK29_ELoadedSeat.NONE;
	}

	//------------------------------------------------------------------------------------------------
	static bool Accepts(ResourceName weapon, ResourceName round)
	{
		return DeriveLoadedSeat(weapon, round) != RK29_ELoadedSeat.NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! Asked of its components, never of its folder: the SMAW's rounds are under Weapons/Magazines and the
	//! RPG's under Weapons/Ammo. False for a prefab that cannot be read, so ask PrefabReadable first.
	static bool IsMagazine(ResourceName prefab)
	{
		if (prefab == ResourceName.Empty)
			return false;

		bool magazine;
		if (s_mMagazineCache.Find(prefab, magazine))
			return magazine;

		magazine = false;
		Resource res = Resource.Load(prefab);
		if (res.IsValid())
		{
			IEntitySource src = res.GetResource().ToEntitySource();
			if (src)
			{
				for (int i = 0, n = src.GetComponentCount(); i < n; i++)
				{
					IEntityComponentSource comp = src.GetComponent(i);
					if (!comp || !IsMagazineClass(comp.GetClassName()))
						continue;

					magazine = true;
					break;
				}
			}
		}

		s_mMagazineCache.Set(prefab, magazine);
		return magazine;
	}

	//------------------------------------------------------------------------------------------------
	//! 0 when it cannot be read.
	static int MagazineCapacityOf(ResourceName magazine)
	{
		if (magazine == ResourceName.Empty)
			return 0;

		int capacity;
		if (s_mMagCapacityCache.Find(magazine, capacity))
			return capacity;

		capacity = 0;
		Resource res = Resource.Load(magazine);
		if (res.IsValid())
		{
			IEntitySource src = res.GetResource().ToEntitySource();
			if (src)
			{
				for (int i = 0, n = src.GetComponentCount(); i < n; i++)
				{
					IEntityComponentSource comp = src.GetComponent(i);
					if (comp && IsMagazineClass(comp.GetClassName()) && comp.Get("MaxAmmo", capacity))
						break;
				}
			}
		}

		s_mMagCapacityCache.Set(magazine, capacity);
		return capacity;
	}

	//------------------------------------------------------------------------------------------------
	//! Never test for a magazine by exact class name: vanilla has MagazineComponent and
	//! SCR_MagazineComponent, and Chungus shells are BCC_ShotgunMagazineComponent.
	static bool IsMagazineClass(string className)
	{
		if (className == "MagazineComponent")
			return true;

		typename type = className.ToType();
		if (!type)
			return false;

		return type.IsInherited(BaseMagazineComponent);
	}

	//------------------------------------------------------------------------------------------------
	static void ClearCaches()
	{
		s_mMagazineCache.Clear();
		s_mMagCapacityCache.Clear();
		s_mMagWellCache.Clear();
	}
}
