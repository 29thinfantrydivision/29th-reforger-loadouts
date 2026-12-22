//------------------------------------------------------------------------------------------------
//! Which kits this session has. Built once at boot, the same on every machine, because the counts and
//! the body stamp travel as the kit index.
//------------------------------------------------------------------------------------------------
class RK29_KitRegistry
{
	protected RK29_KitSetup m_Setup;

	//! By kit index: the loadout manager's rows, null where one is no kit of ours, then the roster kits
	//! that have no deploy row.
	protected ref array<ref RK29_Kit> m_aKits = {};
	protected ref map<string, RK29_Kit> m_mByName = new map<string, RK29_Kit>();

	//------------------------------------------------------------------------------------------------
	void Build(notnull RK29_KitSetup setup, notnull array<ref SCR_BasePlayerLoadout> loadouts)
	{
		m_Setup = setup;

		foreach (SCR_BasePlayerLoadout loadout : loadouts)
		{
			RK29_Kit deployed = KitOfRow(loadout);
			Add(deployed);
		}

		foreach (RK29_SideKit sideKit : setup.m_Kits.m_aAll)
		{
			if (sideKit.m_sKitName == "" || Find(sideKit.m_sKitName))
				continue;

			ResourceName body = sideKit.m_Side.m_sBodyPrefab;
			if (body == ResourceName.Empty)
			{
				Print(string.Format("[RK29] config ERROR - kit '%1' has no loadout entry and"
					+ " no body prefab (set m_sBodyPrefab on its side config)",
					sideKit.m_sKitName), LogLevel.ERROR);
				continue;
			}

			RK29_Kit rostered = Make(sideKit.m_sKitName, sideKit.FactionKey(), body);
			if (rostered)
				Add(rostered);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected RK29_Kit KitOfRow(SCR_BasePlayerLoadout loadout)
	{
		SCR_FactionPlayerLoadout row = SCR_FactionPlayerLoadout.Cast(loadout);
		if (!row || !row.GetLoadoutName().StartsWith("29th"))
			return null;
		return Make(row.GetLoadoutName(), row.GetFactionKey(), row.GetLoadoutResource());
	}

	//------------------------------------------------------------------------------------------------
	protected void Add(RK29_Kit kit)
	{
		if (kit)
		{
			kit.m_iIndex = m_aKits.Count();
			if (!m_mByName.Contains(kit.m_sName))
				m_mByName.Set(kit.m_sName, kit);
		}
		m_aKits.Insert(kit);
	}

	//------------------------------------------------------------------------------------------------
	//! Null when the body does not load. A kit with no composition is an identity alone: nothing
	//! dresses from it.
	protected RK29_Kit Make(string name, string factionKey, ResourceName body)
	{
		RK29_KitStruct composed = RK29_KitCapture.Capture(name, factionKey, body);
		if (!composed)
			return null;

		RK29_Kit kit = new RK29_Kit();
		kit.m_sName = name;
		kit.m_sFactionKey = factionKey;
		kit.m_SideKit = m_Setup.m_Kits.Find(name);
		kit.m_Base = composed;
		kit.m_Standard = composed;

		if (!kit.m_SideKit || kit.m_SideKit.m_sComposition == ResourceName.Empty)
			return kit;
		if (!RK29_KitCompose.Compose(kit.m_SideKit, composed))
			return kit;

		if (Replication.IsServer())
			RK29_LintClothes.VerifyWornStarts(kit.m_SideKit, m_Setup);

		RK29_ResolvedKit standard = kit.Resolve(m_Setup, null);
		kit.m_Standard = standard.m_Kit;
		return kit;
	}

	//------------------------------------------------------------------------------------------------
	RK29_Kit Find(string kitName)
	{
		return m_mByName.Get(kitName);
	}

	//------------------------------------------------------------------------------------------------
	int Count()
	{
		return m_aKits.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Null out of range, and for a row that is no kit of ours.
	RK29_Kit At(int index)
	{
		if (index < 0 || index >= m_aKits.Count())
			return null;
		return m_aKits[index];
	}

	//------------------------------------------------------------------------------------------------
	//! A side's kits in roster order, then its deploy rows no roster holds.
	array<RK29_Kit> OfSide(string factionKey)
	{
		array<RK29_Kit> kits = {};
		foreach (RK29_SideKit sideKit : m_Setup.m_Kits.m_aAll)
		{
			RK29_Kit rostered = Find(sideKit.m_sKitName);
			if (rostered && rostered.m_sFactionKey == factionKey && !kits.Contains(rostered))
				kits.Insert(rostered);
		}
		foreach (RK29_Kit deployed : m_aKits)
		{
			if (deployed && deployed.m_sFactionKey == factionKey && !kits.Contains(deployed))
				kits.Insert(deployed);
		}
		return kits;
	}

	//------------------------------------------------------------------------------------------------
	//! The kit a side starts on: the one its default role names, else its first. Null for a side with
	//! no kits.
	RK29_Kit DefaultFor(string factionKey)
	{
		string named = m_Setup.DefaultKitName(factionKey);
		RK29_Kit first;
		foreach (RK29_Kit kit : m_aKits)
		{
			if (!kit || !kit.IsOffered() || kit.m_sFactionKey != factionKey)
				continue;
			if (kit.m_sName == named)
				return kit;
			if (!first)
				first = kit;
		}
		return first;
	}

	//------------------------------------------------------------------------------------------------
	//! Give a body its kit's identity from the index it carries.
	void Stamp(notnull SCR_EditableEntityComponent editable, int kitIndex)
	{
		RK29_Kit kit = At(kitIndex);
		if (!kit)
			return;

		// an unstamped body answers with the prefab's own info, so the first stamp always lands
		if (RK29_KitUIInfo.Cast(editable.GetInfo()) != kit.Info())
			editable.SetInfoInstance(kit.Info());
	}

	//------------------------------------------------------------------------------------------------
	void ForgetMagnified()
	{
		foreach (RK29_Kit kit : m_aKits)
		{
			if (kit)
				kit.m_iMagnified = -1;
		}
	}
}
