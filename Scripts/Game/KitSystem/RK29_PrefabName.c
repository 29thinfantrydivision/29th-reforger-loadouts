//------------------------------------------------------------------------------------------------
//! What an entity on a body was spawned from.
//------------------------------------------------------------------------------------------------
class RK29_PrefabName
{
	//------------------------------------------------------------------------------------------------
	//! An entity's prefab, empty for anything that cannot answer - which can never match a config
	//! ResourceName, so no call site needs a null check of its own.
	static ResourceName Of(IEntity entity)
	{
		if (!entity)
			return ResourceName.Empty;
		EntityPrefabData epd = entity.GetPrefabData();
		if (!epd)
			return ResourceName.Empty;

		return epd.GetPrefabName();
	}

	//------------------------------------------------------------------------------------------------
	//! An entity's prefab file name, "?" for anything that cannot answer - a log line, never a key.
	static string FileOf(IEntity entity)
	{
		ResourceName prefab = Of(entity);
		if (prefab == ResourceName.Empty)
			return "?";

		return FilePath.StripPath("" + prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! The prefab file name of whatever wears this storage - a container key and a log line, so an
	//! owner that cannot answer contributes nothing rather than a placeholder.
	static string OwnerFileOf(BaseInventoryStorageComponent storage)
	{
		ResourceName prefab = Of(storage.GetOwner());
		if (prefab == ResourceName.Empty)
			return string.Empty;

		return FilePath.StripPath("" + prefab);
	}
}
