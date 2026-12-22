//------------------------------------------------------------------------------------------------
//! Questions any prefab can answer: whether it loads, and whether two names mean the same one.
//!
//! This and the *Facts classes remember answers for a session and are cleared at world start, since
//! authors edit prefabs between sessions. What they hand back is the live entry: read it, never edit it.
//------------------------------------------------------------------------------------------------
class RK29_Prefabs
{
	//! Prefab component-tree walks stop here - a guard against a cyclic hierarchy, not a tuning knob.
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
	//! Whether the prefab loads at all, so "declares no mounts" can be told apart from "could not be
	//! read". Every reader of prefabs answers an unreadable prefab with its own empty case, so a
	//! caller that must not treat unreadable as an answer asks this first.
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
	//! "Enabled" as authored, TRUE when unstated - Get leaves the local alone then.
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
