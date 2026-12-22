//------------------------------------------------------------------------------------------------
//! Whether a prefab loads, and whether two names mean the same one. This and the *Facts classes keep their
//! answers until the next world start, since prefabs can be edited between sessions. What they return is the
//! cached entry itself: read it, never edit it.
//------------------------------------------------------------------------------------------------
class RK29_Prefabs
{
	//! Stops a walk of a cyclic component tree; not a tuning knob.
	static const int PREFAB_WALK_DEPTH = 10;
	protected static ref map<ResourceName, bool> s_mReadableCache = new map<ResourceName, bool>();

	//------------------------------------------------------------------------------------------------
	static bool SamePrefab(ResourceName a, ResourceName b)
	{
		return PrefabKey(a) == PrefabKey(b);
	}

	//------------------------------------------------------------------------------------------------
	static string PrefabKey(ResourceName prefab)
	{
		string guid = RK29_QuickBar.GuidOf(prefab);
		if (guid == "")
			return prefab;
		return guid;
	}

	//------------------------------------------------------------------------------------------------
	//! Every reader of prefabs gives an unreadable one its empty answer. Ask this first where "declares
	//! nothing" and "could not be read" must be told apart.
	static bool PrefabReadable(ResourceName prefab)
	{
		bool readable;
		if (s_mReadableCache.Find(prefab, readable))
			return readable;

		readable = false;
		if (prefab != ResourceName.Empty)
		{
			Resource res = Resource.Load(prefab);
			if (res.IsValid())
				readable = res.GetResource().ToEntitySource() != null;
		}

		s_mReadableCache.Set(prefab, readable);
		return readable;
	}

	//------------------------------------------------------------------------------------------------
	//! True when unstated: Get leaves the value alone then.
	static bool SourceEnabled(notnull BaseContainer c)
	{
		bool enabled = true;
		c.Get("Enabled", enabled);
		return enabled;
	}

	//------------------------------------------------------------------------------------------------
	static void ClearCaches()
	{
		s_mReadableCache.Clear();
	}
}
