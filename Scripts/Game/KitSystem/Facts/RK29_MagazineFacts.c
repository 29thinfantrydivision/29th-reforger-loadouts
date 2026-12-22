//------------------------------------------------------------------------------------------------
//! What a magazine prefab says about itself: its well and how many rounds it holds.
//------------------------------------------------------------------------------------------------
class RK29_MagazineFacts
{
	protected static ref map<ResourceName, bool> s_mMagazineCache = new map<ResourceName, bool>();
	protected static ref map<ResourceName, int> s_mMagCapacityCache = new map<ResourceName, int>();
	protected static ref map<ResourceName, string> s_mMagWellCache = new map<ResourceName, string>();

	//------------------------------------------------------------------------------------------------
	//! The well an item presents, not the wells a weapon accepts. Do not reuse WellsOf: both are
	//! authored as a MagazineWell object, so a spare Launcher_M72A3 - itself a weapon - would hand
	//! back its own muzzle's well and read as a rocket that chambers somewhere. The discriminator is
	//! the owning component: an item presents its well from a magazine component (IsMagazineClass).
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
	//! inout, not out: the value is read on entry - a well already found stops the recursion.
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
	//! Where a round chambers, asked of the metal instead of authored: 5.56 matches the rifle's own
	//! muzzle, 40mm matches the UGL seated in its M203 slot, and the M72's "rocket" is a whole
	//! launcher with no magazine component, so it presents no well and chambers nowhere.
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
	//! Is this prefab a magazine - asked of its components, never of the folder it was filed in:
	//! the SMAW's rounds sit under Weapons/Magazines and the RPG's under Weapons/Ammo, so a path
	//! test packed two launchers' rockets by opposite rules (RK29_CargoPlanner.StacksTogether).
	//!
	//! One flat pass over the merged component list, never an ancestry walk. Matched on the base
	//! class so a modded subclass of BaseMagazineComponent counts, spelling first because a class
	//! the type system does not know resolves to no typename.
	//!
	//! FALSE for a prefab that cannot be read, which is why the caller asks PrefabReadable first.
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
	//! MaxAmmo off a magazine prefab's own source, cached; 0 when it cannot be read.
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
	//! Prefab-source scanning reports the class a component was authored as, so the test has to be
	//! the type system's rather than a name list. DO NOT test a magazine by exact class name
	//! anywhere: Chungus shells are BCC_ShotgunMagazineComponent and 1.9 moves vanilla
	//! magazines to SCR_MagazineComponent.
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
