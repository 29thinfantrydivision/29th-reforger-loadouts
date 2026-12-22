//------------------------------------------------------------------------------------------------
//! One gun's load order while the menu shows or changes it: its runs, what the tube holds and what the kit
//! carries. Read afresh for each use; nothing changes until Write.
//------------------------------------------------------------------------------------------------
class RK29_LoadOrderEdit
{
	ref array<ref RK29_LoadRun> m_aRuns = {};
	int m_iCapacity;

	//! Off, the gun is loaded with one round throughout and there are no runs.
	bool m_bCustom;

	protected RK29_KitEdit m_Edit;
	protected RK29_ResolvedGroup m_Group;
	protected ref array<int> m_aCarried = {};

	//------------------------------------------------------------------------------------------------
	//! Null for a group that offers no load order.
	static RK29_LoadOrderEdit Of(notnull RK29_KitEdit edit, RK29_ResolvedGroup g)
	{
		RK29_KitSetup setup = RK29_KitManager.CurrentSetup();
		if (!g || !g.m_bOffersLoadOrder || !setup)
			return null;

		RK29_WeaponDef def = setup.m_Weapons.Find(g.m_sOwnerWeapon);
		if (!def)
			return null;

		int capacity = RK29_LoadOrder.CapacityOf(def.m_sPrefab);
		if (capacity <= 0)
			return null;

		RK29_LoadOrderEdit order = new RK29_LoadOrderEdit();
		order.m_Edit = edit;
		order.m_Group = g;
		order.m_iCapacity = capacity;
		order.m_bCustom = RK29_LoadOrder.ReadRuns(g, edit.Picks(), order.m_aRuns);

		int overspend;
		RK29_GroupAnswer.ResolveCounts(g, edit.Picks(), order.m_aCarried, overspend);
		return order;
	}

	//------------------------------------------------------------------------------------------------
	RK29_ResolvedGroup Group()
	{
		return m_Group;
	}

	//------------------------------------------------------------------------------------------------
	int MaxOf(int run)
	{
		return RK29_LoadOrder.RunMax(m_Group, m_aRuns, run, m_aCarried, m_iCapacity);
	}

	//------------------------------------------------------------------------------------------------
	int ShellChoices()
	{
		int choices = 0;
		foreach (RK29_ResolvedEntry e : m_Group.m_aEntries)
		{
			if (RK29_LoadOrder.IsRunShell(e))
				choices++;
		}
		return choices;
	}

	//------------------------------------------------------------------------------------------------
	//! A line for each shell the runs ask for and the kit does not carry.
	void Shortfalls(notnull array<string> outLines)
	{
		array<int> shortBy = {};
		int seated = RK29_LoadOrder.EntryIndexOf(m_Group, m_Edit.SeatedIdOf(m_Edit.LoadedSiblingOf(m_Group)));
		RK29_LoadOrder.Shortfalls(m_Group, m_aCarried, seated, m_aRuns, m_iCapacity, shortBy);

		foreach (int i, int missing : shortBy)
		{
			if (missing <= 0 || !m_Group.m_aEntries.IsIndexValid(i) || !m_Group.m_aEntries[i])
				continue;

			outLines.Insert(RK29_LoadOrder.ShortfallLine(m_Group.m_aEntries[i].Label(), missing));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! From one round throughout to a single run of the seated round, and back. False with no shell to start on.
	bool Switch()
	{
		m_aRuns.Clear();
		if (m_bCustom)
			return true;

		RK29_ResolvedEntry shell = StartShell();
		if (!shell)
			return false;

		RK29_LoadRun run = new RK29_LoadRun();
		run.m_sEntry = shell.m_sId;
		m_aRuns.Insert(run);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_ResolvedEntry StartShell()
	{
		RK29_ResolvedEntry seated = m_Group.FindEntry(m_Edit.SeatedIdOf(m_Edit.LoadedSiblingOf(m_Group)));
		if (RK29_LoadOrder.IsRunShell(seated))
			return seated;

		foreach (RK29_ResolvedEntry e : m_Group.m_aEntries)
		{
			if (RK29_LoadOrder.IsRunShell(e))
				return e;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	void Write()
	{
		RK29_LoadOrder.WriteRuns(m_Edit.Picks(), m_Group.m_sId, m_aRuns);
	}
}
