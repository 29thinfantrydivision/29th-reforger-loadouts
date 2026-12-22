//------------------------------------------------------------------------------------------------
//! What a garment prefab says about itself: the seats it has, the areas it covers and bars, and its size.
//------------------------------------------------------------------------------------------------
class RK29_GarmentFacts
{
	protected static ref map<ResourceName, float> s_mStorageCache = new map<ResourceName, float>();
	protected static ref map<ResourceName, ref array<string>> s_mClothSlotCache = new map<ResourceName, ref array<string>>();
	protected static ref map<ResourceName, ref array<ResourceName>> s_mClothPartCache = new map<ResourceName, ref array<ResourceName>>();
	protected static ref map<ResourceName, string> s_mWornAreaCache = new map<ResourceName, string>();
	protected static ref map<ResourceName, ref array<string>> s_mBarredAreaCache = new map<ResourceName, ref array<string>>();

	//------------------------------------------------------------------------------------------------
	//! Does this garment prefab offer that cloth slot to an attachment? Static, like every read
	//! here: the slot list is authored, and RHS's runtime slot blocking touches velcro slots only.
	static bool GarmentOffersSlot(ResourceName garment, string slotName)
	{
		return EnabledClothSlotsOf(garment).Contains(slotName);
	}

	//------------------------------------------------------------------------------------------------
	//! The cloth slots a garment prefab offers: every LoadoutSlotInfo under its cloth component that
	//! is not disabled, provided the cloth-node storage an attachment is inserted into exists and
	//! is on. Both halves matter - RHS's override of the vanilla PASGT declares the NVG slot and the
	//! storage, each Enabled 0. An unstated flag is enabled: vanilla goggles slots state nothing.
	//! Merged read, no ancestry walk. Empty for an unreadable prefab.
	static array<string> EnabledClothSlotsOf(ResourceName garment)
	{
		array<string> slots;
		if (s_mClothSlotCache.Find(garment, slots))
			return slots;

		slots = {};
		array<ResourceName> parts = {};
		if (garment != ResourceName.Empty)
		{
			Resource res = Resource.Load(garment);
			if (res.IsValid())
				CollectEnabledClothSlots(res.GetResource().ToEntitySource(), slots, parts);
		}

		s_mClothSlotCache.Set(garment, slots);
		s_mClothPartCache.Set(garment, parts);
		return slots;
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName GarmentSlotPart(ResourceName garment, string slotName)
	{
		int at = EnabledClothSlotsOf(garment).Find(slotName);
		if (at < 0)
			return ResourceName.Empty;
		return s_mClothPartCache.Get(garment)[at];
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectEnabledClothSlots(IEntitySource src, notnull array<string> outSlots,
		notnull array<ResourceName> outParts)
	{
		if (!src)
			return;

		// the typename overload: RHS's helmet storage is a subclass of the engine's
		IEntityComponentSource nodes = SCR_BaseContainerTools.FindComponentSource(src, ClothNodeStorageComponent);
		if (!nodes || !RK29_Prefabs.SourceEnabled(nodes))
			return;

		IEntityComponentSource cloth = SCR_BaseContainerTools.FindComponentSource(src, BaseLoadoutClothComponent);
		if (!cloth)
			return;

		BaseContainerList list = cloth.GetObjectArray("Slots");
		if (!list)
			return;

		for (int i = 0, n = list.Count(); i < n; i++)
		{
			BaseContainer slot = list.Get(i);
			if (!slot || !RK29_Prefabs.SourceEnabled(slot))
				continue;
			string name = slot.GetName();
			if (name == "" || outSlots.Contains(name))
				continue;

			ResourceName part;
			slot.Get("Prefab", part);
			outSlots.Insert(name);
			outParts.Insert(part);
		}
	}

	//------------------------------------------------------------------------------------------------
	static string WornAreaOf(ResourceName garment)
	{
		string area;
		if (!s_mWornAreaCache.Find(garment, area))
		{
			ReadGarmentAreas(garment);
			area = s_mWornAreaCache.Get(garment);
		}
		return area;
	}

	//------------------------------------------------------------------------------------------------
	static array<string> BarredAreasOf(ResourceName garment)
	{
		array<string> barred;
		if (!s_mBarredAreaCache.Find(garment, barred))
		{
			ReadGarmentAreas(garment);
			barred = s_mBarredAreaCache.Get(garment);
		}
		return barred;
	}

	//------------------------------------------------------------------------------------------------
	static bool AreaBarred(notnull array<string> barred, string area)
	{
		if (area == "")
			return false;
		typename worn = area.ToType();
		foreach (string name : barred)
		{
			typename bar = name.ToType();
			if (name == area || (worn && bar && worn.IsInherited(bar)))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static bool WornClash(ResourceName a, ResourceName b)
	{
		return AreaBarred(BarredAreasOf(a), WornAreaOf(b)) || AreaBarred(BarredAreasOf(b), WornAreaOf(a));
	}

	//------------------------------------------------------------------------------------------------
	protected static void ReadGarmentAreas(ResourceName garment)
	{
		string area;
		array<string> barred = {};

		Resource res;
		IEntityComponentSource cloth;
		if (garment != ResourceName.Empty)
			res = Resource.Load(garment);
		if (res && res.IsValid() && res.GetResource().ToEntitySource())
			cloth = SCR_BaseContainerTools.FindComponentSource(res.GetResource().ToEntitySource(),
				BaseLoadoutClothComponent);

		if (cloth)
		{
			BaseContainer areaType = cloth.GetObject("AreaType");
			if (areaType)
				area = areaType.GetClassName();

			BaseContainerList list = cloth.GetObjectArray("BlockedSlots");
			if (list)
			{
				for (int i = 0, n = list.Count(); i < n; i++)
				{
					BaseContainer bar = list.Get(i);
					if (!bar)
						continue;
					string name = bar.GetClassName();
					if (name != "" && !barred.Contains(name))
						barred.Insert(name);
				}
			}
		}

		s_mWornAreaCache.Set(garment, area);
		s_mBarredAreaCache.Set(garment, barred);
	}

	//------------------------------------------------------------------------------------------------
	//! What the item's own storage holds in cm3, off its prefab; 0 for one without any. Right for
	//! packs, which have one storage and state its size. NOT for vests: theirs is in the pouches on
	//! them, and some of those state no size.
	static float StorageSizeOf(ResourceName prefab)
	{
		if (prefab == ResourceName.Empty)
			return 0;

		float size;
		if (s_mStorageCache.Find(prefab, size))
			return size;

		size = 0;
		Resource res = Resource.Load(prefab);
		if (!res.IsValid())
			return 0;

		IEntitySource src = res.GetResource().ToEntitySource();
		if (src)
		{
			IEntityComponentSource storage = SCR_BaseContainerTools.FindComponentSource(src,
				SCR_UniversalInventoryStorageComponent);
			if (storage && RK29_Prefabs.SourceEnabled(storage))
				storage.Get("MaxCumulativeVolume", size);
		}

		s_mStorageCache.Set(prefab, size);
		return size;
	}

	//------------------------------------------------------------------------------------------------
	static void ClearCaches()
	{
		s_mStorageCache.Clear();
		s_mClothSlotCache.Clear();
		s_mClothPartCache.Clear();
		s_mWornAreaCache.Clear();
		s_mBarredAreaCache.Clear();
	}
}
