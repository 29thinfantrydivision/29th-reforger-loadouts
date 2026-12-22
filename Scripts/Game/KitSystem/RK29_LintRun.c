//------------------------------------------------------------------------------------------------
//! What the config checker looks at, collected once: every list written down and every kit as it is played.
//------------------------------------------------------------------------------------------------
class RK29_LintList
{
	RK29_ChoiceGroup m_Group;
	bool m_bInCatalog;

	//! "catalog", or the gear set that writes it.
	string m_sWhere;
}

//------------------------------------------------------------------------------------------------
class RK29_LintRun
{
	RK29_KitSetup m_Setup;
	ref array<ref RK29_LintList> m_aLists = {};
	ref array<ref RK29_LintKit> m_aKits = {};

	//------------------------------------------------------------------------------------------------
	static RK29_LintRun Of(notnull RK29_KitSetup setup)
	{
		RK29_LintRun run = new RK29_LintRun();
		run.m_Setup = setup;
		run.CollectLists();
		foreach (RK29_SideKit sideKit : setup.KitsAsPlayed())
		{
			if (sideKit.Composition())
				run.m_aKits.Insert(RK29_LintKit.Of(sideKit, setup));
		}
		return run;
	}

	//------------------------------------------------------------------------------------------------
	//! The catalog's first. A *Ref in a gear set holds no rows, and what it names is in the catalog.
	protected void CollectLists()
	{
		foreach (RK29_ChoiceGroup g : m_Setup.m_ChoiceGroups.m_aAll)
			AddList(g, true, "catalog");

		foreach (RK29_ChoiceGroup g : m_Setup.m_ChoiceGroups.m_aAll)
		{
			if (!RK29_GearSetGroup.Cast(g) || !g.m_aEntries)
				continue;
			foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
			{
				RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
				if (!gearSet || !gearSet.m_aGroups)
					continue;
				foreach (RK29_ItemGroup setGroup : gearSet.m_aGroups)
				{
					if (setGroup && setGroup.RefId() == "")
						AddList(setGroup, false, "gear set '" + gearSet.m_sId + "'");
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void AddList(RK29_ChoiceGroup g, bool inCatalog, string where)
	{
		if (!g)
			return;

		RK29_LintList list = new RK29_LintList();
		list.m_Group = g;
		list.m_bInCatalog = inCatalog;
		list.m_sWhere = where;
		m_aLists.Insert(list);
	}
}
