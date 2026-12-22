//------------------------------------------------------------------------------------------------
//! The "Current Kit" deploy row: spawns the side's plain body and puts the player's chosen kit on it, or the
//! side's default kit. The body comes clothed because on a dedicated server the kit lands about a second
//! after it.
//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true), BaseContainerCustomTitleField("m_sLoadoutName")]
class RK29_CurrentKitLoadout : SCR_FactionPlayerLoadout
{
	//------------------------------------------------------------------------------------------------
	//! Asked with our own faction key, so the other side's row cannot answer with a kit it cannot spawn.
	override bool IsLoadoutAvailable(int playerId)
	{
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		return mgr && mgr.Players().KitFor(playerId, GetFactionKey());
	}

	//------------------------------------------------------------------------------------------------
	override bool IsLoadoutAvailableClient()
	{
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr)
			return false;

		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return false;

		return mgr.Players().KitFor(pc.GetPlayerId(), GetFactionKey()) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! The deploy mannequin uses this body too. m_sLoadoutResource must stay as authored: squads match their
	//! loadouts on it (SCR_GroupRolePresetConfig.IsLoadoutInGroup), and a changed one hides the row once the
	//! player is in a squad.
	override ResourceName GetLoadoutResource()
	{
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (mgr)
		{
			ResourceName body = mgr.Setup().SideBody(GetFactionKey());
			if (body != ResourceName.Empty)
				return body;
		}
		return super.GetLoadoutResource();
	}

	//------------------------------------------------------------------------------------------------
	override void OnLoadoutSpawned(GenericEntity pOwner, int playerId)
	{
		super.OnLoadoutSpawned(pOwner, playerId);

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (mgr)
			mgr.Dresser().DressOnSpawn_S(playerId, pOwner, GetFactionKey());
	}
}
