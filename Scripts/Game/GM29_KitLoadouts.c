//------------------------------------------------------------------------------------------------
//! Puts the 29th deploy rows of GM29_Kits.conf into the scenario's loadout list, removes the faction rows
//! that are not ours, and starts the kit system.
//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class GM29_KitLoadoutHolder
{
	[Attribute(desc: "29th kits to inject. Each entry faction-tagged US or USSR.")]
	ref array<ref SCR_BasePlayerLoadout> m_aLoadouts;
}

//------------------------------------------------------------------------------------------------
modded class SCR_LoadoutManager
{
	[Attribute("{DE20AF7D7BBE0D78}Configs/Loadouts/GM29_Kits.conf", desc: "29th kit holder config")]
	protected ResourceName m_sGM29KitHolder;

	//! Names of the rows in GM29_Kits.conf. Rows are matched on name, never on resource: GetLoadoutResource()
	//! has returned different values for the same object within one init, even a vanilla GUID for a 29th row.
	protected ref array<string> m_aGM29OwnedNames;

	//------------------------------------------------------------------------------------------------
	void SCR_LoadoutManager(IEntitySource src, IEntity parent)
	{
		SetEventMask(EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);
		InjectGM29Kits();
	}

	//------------------------------------------------------------------------------------------------
	protected void InjectGM29Kits()
	{
		GM29_KitLoadoutHolder holder = LoadGM29Holder();
		if (!holder)
			return;

		if (!m_aPlayerLoadouts)
			m_aPlayerLoadouts = {};

		BuildOwnedNameCache(holder);

		int registered = 0;
		foreach (SCR_BasePlayerLoadout kit : holder.m_aLoadouts)
		{
			if (!kit)
				continue;

			registered = registered + 1;
			string kitName = kit.GetLoadoutName();
			if (kitName == string.Empty || !RK29_FindLoadoutByName(kitName))
				m_aPlayerLoadouts.Insert(kit);
		}

		VerifyInjection(holder, registered);

		PruneForeignKits();

		// last: the kit system reads the finished list
		RK29_KitManager.Boot(m_aPlayerLoadouts);
	}

	//------------------------------------------------------------------------------------------------
	//! Null when there is none. Not vanilla's GetLoadoutByName(), which uses the list and its entries
	//! unchecked: this list does hold nulls.
	SCR_BasePlayerLoadout RK29_FindLoadoutByName(string loadoutName)
	{
		if (!m_aPlayerLoadouts)
			return null;

		foreach (SCR_BasePlayerLoadout entry : m_aPlayerLoadouts)
		{
			if (entry && entry.GetLoadoutName() == loadoutName)
				return entry;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	SCR_BasePlayerLoadout RK29_FindCurrentKitRow(string factionKey)
	{
		if (!m_aPlayerLoadouts)
			return null;

		foreach (SCR_BasePlayerLoadout entry : m_aPlayerLoadouts)
		{
			RK29_CurrentKitLoadout row = RK29_CurrentKitLoadout.Cast(entry);
			if (row && row.GetFactionKey() == factionKey)
				return row;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected GM29_KitLoadoutHolder LoadGM29Holder()
	{
		Managed root = RK29_ConfigLoader.LoadRoot(m_sGM29KitHolder);
		if (!root)
		{
			Print("[GM29Kits] kit holder not found - check m_sGM29KitHolder GUID", LogLevel.WARNING);
			return null;
		}

		GM29_KitLoadoutHolder holder = GM29_KitLoadoutHolder.Cast(root);
		if (!holder || !holder.m_aLoadouts)
		{
			Print("[GM29Kits] kit holder empty or wrong root class", LogLevel.WARNING);
			return null;
		}

		return holder;
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildOwnedNameCache(notnull GM29_KitLoadoutHolder holder)
	{
		m_aGM29OwnedNames = {};

		foreach (SCR_BasePlayerLoadout kit : holder.m_aLoadouts)
		{
			if (!kit)
				continue;

			string kitName = kit.GetLoadoutName();
			if (kitName != string.Empty)
				m_aGM29OwnedNames.Insert(kitName);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGM29Loadout(SCR_BasePlayerLoadout candidate)
	{
		if (!candidate || !m_aGM29OwnedNames)
			return false;

		string candidateName = candidate.GetLoadoutName();

		foreach (string ownedName : m_aGM29OwnedNames)
		{
			if (ownedName == candidateName)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Removes the faction rows that are not ours, the "#AR-Loadout_Editor_NewArsenalLoadout_Name" ones
	//! included; saved arsenal loadouts stay. Removes nothing when it recognizes fewer of our rows than
	//! expected: the matching is then broken and would delete them.
	protected void PruneForeignKits()
	{
		if (!m_aGM29OwnedNames || m_aGM29OwnedNames.IsEmpty())
		{
			Print("[GM29Kits] PRUNE ABORTED - ownership cache is empty", LogLevel.ERROR);
			return;
		}

		// only collects: nothing may be removed before the count below has passed
		array<int> foreignIndices = {};
		int ownedCount = 0;

		foreach (int i, SCR_BasePlayerLoadout entry : m_aPlayerLoadouts)
		{
			if (!entry)
				continue;

			if (IsGM29Loadout(entry))
			{
				ownedCount = ownedCount + 1;
				continue;
			}

			if (!SCR_FactionPlayerLoadout.Cast(entry))
				continue;

			if (SCR_PlayerArsenalLoadout.Cast(entry))
				continue;

			foreignIndices.Insert(i);
		}

		int ownedExpected = m_aGM29OwnedNames.Count();
		if (ownedCount < ownedExpected)
		{
			Print(string.Format("[GM29Kits] PRUNE ABORTED - recognised only %1 of %2 29th kits."
				+ " Pruning now would delete 29th content.",
				ownedCount, ownedExpected), LogLevel.ERROR);
			return;
		}

		for (int i = foreignIndices.Count() - 1; i >= 0; i--)
			m_aPlayerLoadouts.RemoveOrdered(foreignIndices[i]);
	}

	//------------------------------------------------------------------------------------------------
	protected void VerifyInjection(notnull GM29_KitLoadoutHolder holder, int registered)
	{
		int authored = holder.m_aLoadouts.Count();
		if (registered >= authored)
			return;

		Print(string.Format("[GM29Kits] verify FAILED - %1 of %2 kit(s) missing; a null entry in"
			+ " GM29_Kits.conf is the only way this happens",
			authored - registered, authored), LogLevel.ERROR);
	}
}
