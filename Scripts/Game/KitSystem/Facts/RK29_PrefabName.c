//------------------------------------------------------------------------------------------------
//! What an entity on a body was spawned from.
//------------------------------------------------------------------------------------------------
class RK29_PrefabName
{
	//------------------------------------------------------------------------------------------------
	//! Empty for anything that cannot answer, so callers need no null check.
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
	//! For log lines only: "?" for anything that cannot answer.
	static string FileOf(IEntity entity)
	{
		ResourceName prefab = Of(entity);
		if (prefab == ResourceName.Empty)
			return "?";

		return FilePath.StripPath("" + prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Part of a container's key, so an owner that cannot answer gives "" and not "?".
	static string OwnerFileOf(BaseInventoryStorageComponent storage)
	{
		ResourceName prefab = Of(storage.GetOwner());
		if (prefab == ResourceName.Empty)
			return string.Empty;

		return FilePath.StripPath("" + prefab);
	}
}
