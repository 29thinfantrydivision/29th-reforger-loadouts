//------------------------------------------------------------------------------------------------
//! Lifts vanilla's limits on creating squads (SetNewGroupsAllowed still applies), gives squads the game makes
//! the 29th size, and tunes radios after a live re-kit. If a game update changes an overridden signature, the
//! override silently becomes a new method and vanilla's behavior is back.
//------------------------------------------------------------------------------------------------
modded class SCR_GroupsManagerComponent
{
	//------------------------------------------------------------------------------------------------
	override bool HasPlayerRequiredRank(SCR_GroupRolePresetConfig preset, int playerId, bool ignoreGroupRequiredRank)
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanCreateGroupWithLocalPlayerRank(SCR_EGroupRole groupRole, notnull Faction faction)
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! True drops the rule that the previous squad of this type must be over half full.
	override bool AreAllGroupsMajorityFull(SCR_EGroupRole groupRole, notnull Faction faction)
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Squads the game makes itself (no free squad, a kick) never get a preset applied and would keep the 6
	//! slots of PlayableGroup.et, so they get the default role and its preset's size here. A player's squad
	//! applies its whole preset right after this (RpcAsk_CreateGroupWithData).
	override SCR_AIGroup CreateNewPlayableGroup(Faction faction, SCR_EGroupRole groupRole = SCR_EGroupRole.NONE)
	{
		SCR_Faction scrFaction = SCR_Faction.Cast(faction);
		if (scrFaction && groupRole == SCR_EGroupRole.NONE)
			groupRole = scrFaction.GetDefaultGroupRoleForNewGroup();

		SCR_AIGroup group = super.CreateNewPlayableGroup(faction, groupRole);
		if (!group || !scrFaction)
			return group;

		array<SCR_GroupRolePresetConfig> presets = {};
		scrFaction.GetGroupRolePresetConfigs(presets);
		foreach (SCR_GroupRolePresetConfig preset : presets)
		{
			if (preset && preset.GetGroupRole() == groupRole)
			{
				group.SetMaxGroupMembers(preset.GetGroupSize());
				break;
			}
		}

		return group;
	}

	//------------------------------------------------------------------------------------------------
	//! Server only. Vanilla tunes a radio only at spawn and on joining a group, so a re-kit has to ask.
	//! SCR_VONAutoTune does not help: its entries hook names a method that does not exist. Only the first
	//! transceiver of the first RADIO gadget is tuned, so a manpack keeps its channels. A spawn needs
	//! nothing: the kit is on before vanilla tunes.
	void RK29_TuneToGroupFrequency_S(int playerId, IEntity body)
	{
		if (IsProxy() || !body)
			return;

		if (!m_bTunePlayersRadioToGroupFrequency && !m_bTuneAgentsRadioToGroupFrequency)
			return;

		TunePlayersFrequency(playerId, body);
	}
}
