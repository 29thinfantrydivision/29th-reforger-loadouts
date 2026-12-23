//------------------------------------------------------------------------------------------------
//! Reads a kit's UIInfo off its body prefab, for a composition that sets none. An entity source is already
//! merged with what it inherits, so never walk the ancestry here.
//------------------------------------------------------------------------------------------------
class RK29_KitCapture
{
	//------------------------------------------------------------------------------------------------
	static RK29_KitStruct Capture(string kitName, string factionKey, ResourceName kitPrefab)
	{
		Resource res = Resource.Load(kitPrefab);
		if (!res.IsValid())
		{
			Print(string.Format("[RK29] capture FAILED - cannot load %1", kitPrefab),
				LogLevel.ERROR);
			return null;
		}

		IEntitySource src = res.GetResource().ToEntitySource();
		if (!src)
		{
			Print(string.Format("[RK29] capture FAILED - no entity source in %1", kitPrefab),
				LogLevel.ERROR);
			return null;
		}

		RK29_KitStruct kit = new RK29_KitStruct();
		kit.m_sKitName    = kitName;
		kit.m_sFactionKey = factionKey;

		int nComp = src.GetComponentCount();
		for (int i = 0; i < nComp; i++)
		{
			IEntityComponentSource comp = src.GetComponent(i);
			if (!comp || comp.GetClassName() != "SCR_EditableCharacterComponent")
				continue;

			// instance now: containers die with their resource
			BaseContainer infoSrc = comp.GetObject("m_UIInfo");
			if (infoSrc)
				kit.m_UIInfo = SCR_UIInfo.Cast(BaseContainerTools.CreateInstanceFromContainer(infoSrc));
			break;
		}

		return kit;
	}
}
