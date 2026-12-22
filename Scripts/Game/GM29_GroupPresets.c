//------------------------------------------------------------------------------------------------
//! Puts the 29th squads of Configs/Groups/GM29_Groups.conf into every faction. Role presets rather than
//! m_aPredefinedGroups, because they also limit the loadouts of a squad. Their lists hold every side's
//! bodies: vanilla checks the side as well (SCR_LoadoutManager.GetPlayerLoadoutsByGroup).
//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true)]
class GM29_GroupPresetHolder
{
	[Attribute(desc: "29th predefined squads to inject into every faction (HQ, Crew, Squad).")]
	ref array<ref SCR_GroupRolePresetConfig> m_aGroupPresets;
}

//------------------------------------------------------------------------------------------------
modded class SCR_Faction
{
	// Must match the GUID in GM29_Groups.conf.meta.
	[Attribute("{4F499D4957373C95}Configs/Groups/GM29_Groups.conf", desc: "29th predefined squad holder config")]
	protected ResourceName m_sGM29GroupHolder;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity owner)
	{
		super.Init(owner);

		// in the World Editor this would change the faction being edited. Unconfirmed fix: reasoned from
		// vanilla's own guard in Init, never seen fail or succeed
		if (SCR_Global.IsEditMode())
			return;

		InjectGM29Groups();
	}

	//------------------------------------------------------------------------------------------------
	protected void InjectGM29Groups()
	{
		// vanilla reads this array without a null check, so it must exist even when the config does not load
		if (!m_aGroupRolePresetConfigs)
			m_aGroupRolePresetConfigs = {};

		Managed root = RK29_ConfigLoader.LoadRoot(m_sGM29GroupHolder);
		if (!root)
		{
			Print("[GM29Groups] group holder not found - check m_sGM29GroupHolder GUID", LogLevel.WARNING);
			return;
		}

		GM29_GroupPresetHolder holder = GM29_GroupPresetHolder.Cast(root);
		if (!holder || !holder.m_aGroupPresets)
		{
			Print("[GM29Groups] group holder empty or wrong root class", LogLevel.WARNING);
			return;
		}

		foreach (SCR_GroupRolePresetConfig preset : holder.m_aGroupPresets)
		{
			if (!preset)
				continue;

			// Replace by role, never append: vanilla takes the first preset with the role, and campaign
			// factions already have ASSAULT, MECHANIZED, COMMANDER and RESERVES, so an appended one would
			// never be used.
			int existingIdx = FindGroupPresetIndexByRole(preset.GetGroupRole());
			if (existingIdx < 0)
			{
				m_aGroupRolePresetConfigs.Insert(preset);
				continue;
			}

			m_aGroupRolePresetConfigs.Set(existingIdx, preset);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int FindGroupPresetIndexByRole(SCR_EGroupRole role)
	{
		for (int i = 0, count = m_aGroupRolePresetConfigs.Count(); i < count; i++)
		{
			SCR_GroupRolePresetConfig existing = m_aGroupRolePresetConfigs[i];
			if (existing && existing.GetGroupRole() == role)
				return i;
		}
		return -1;
	}
}
