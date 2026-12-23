//------------------------------------------------------------------------------------------------
//! In-game names of items and weapons, read off their prefabs, translated and cached.
//------------------------------------------------------------------------------------------------
class RK29_ItemNames
{
	protected static ref map<ResourceName, string> s_mCache = new map<ResourceName, string>();

	//------------------------------------------------------------------------------------------------
	static void ClearCache()
	{
		s_mCache.Clear();
	}

	//------------------------------------------------------------------------------------------------
	static string Get(ResourceName prefab)
	{
		if (prefab == ResourceName.Empty)
			return "";

		string cached;
		if (s_mCache.Find(prefab, cached))
			return cached;

		string name = ReadName(prefab);
		if (name == "")
			name = Fallback(prefab);

		s_mCache.Set(prefab, name);
		return name;
	}

	//------------------------------------------------------------------------------------------------
	//! A thin variant (Rifle_SVD_PSO) declares no name of its own, so its ancestors are asked too.
	protected static string ReadName(ResourceName prefab)
	{
		Resource res = Resource.Load(prefab);
		if (!res.IsValid())
			return "";
		IEntitySource src = res.GetResource().ToEntitySource();

		while (src)
		{
			string name = ReadNameFrom(src);
			if (name != "")
				return name;
			src = src.GetAncestor();
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Items have the name on InventoryItemComponent, weapons on their attachment storage, so any component
	//! with item Attributes counts. Not one that is switched off: RHS leaves such a one on vanilla's PASGT, and
	//! every helmet built on that would be called one.
	protected static string ReadNameFrom(IEntitySource src)
	{
		for (int i = 0, n = src.GetComponentCount(); i < n; i++)
		{
			IEntityComponentSource comp = src.GetComponent(i);
			if (!comp || !RK29_Prefabs.SourceEnabled(comp))
				continue;

			BaseContainer attributes = comp.GetObject("Attributes");
			if (!attributes)
				continue;
			BaseContainer uiInfo = attributes.GetObject("ItemDisplayName");
			if (!uiInfo)
				uiInfo = attributes.GetObject("UIInfo");
			if (!uiInfo)
				continue;

			string name;
			uiInfo.Get("Name", name);
			if (name == "")
				continue;
			if (name.StartsWith("#"))
				name = WidgetManager.Translate(name);
			return name;
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	protected static string Fallback(ResourceName prefab)
	{
		string raw = FilePath.StripPath(prefab);
		if (raw == "")
			raw = "" + prefab;
		int dot = raw.LastIndexOf(".");
		if (dot > 0)
			raw = raw.Substring(0, dot);
		raw.Replace("_", " ");
		return raw;
	}
}
