//------------------------------------------------------------------------------------------------
//! "Current Kit" deploy-menu entry - respawns the player's stashed picker selection, or the
//! side's default kit for a player who has not picked one yet. Always offered rather than gated
//! on having used the picker, since it is how almost everybody spawns. The body it spawns is the
//! side's BaseLoadout and the kit is applied over it in OnLoadoutSpawned, the same hook vanilla's
//! arsenal uses. Dressed rather than bare on purpose: on a dedicated server the apply lands about
//! a second after the body. It brings no weapon, so the owner-side draw at possession is still
//! what puts a rifle in the player's hands.
//------------------------------------------------------------------------------------------------
[BaseContainerProps(configRoot: true), BaseContainerCustomTitleField("m_sLoadoutName")]
class RK29_CurrentKitLoadout : SCR_FactionPlayerLoadout
{
	//------------------------------------------------------------------------------------------------
	//! Available whenever this side has any kit to give. Asked with our own faction key, which keeps
	//! the other side's row from answering with a kit it cannot spawn.
	override bool IsLoadoutAvailable(int playerId)
	{
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		return mgr && mgr.Players().KitFor(playerId, GetFactionKey());
	}

	//------------------------------------------------------------------------------------------------
	//! Client mirror of the gate above, resolved the same way so the row the player sees and the
	//! row the server honours cannot disagree.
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
	//! The side's base body, for the spawn and for the deploy mannequin; both strip first. The
	//! authored m_sLoadoutResource is not a fallback for this - it is the row's group membership key:
	//! IsLoadoutInGroup tests m_aLoadoutResources.Contains(GetDefaultLoadoutResource()), the raw
	//! field. Change it and the Current Kit row vanishes from the respawn menu once the player is in
	//! a squad.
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
	//! Dress the body the instant it exists, before the player is shown it. Same hook
	//! SCR_PlayerArsenalLoadout applies its saved loadout in.
	override void OnLoadoutSpawned(GenericEntity pOwner, int playerId)
	{
		super.OnLoadoutSpawned(pOwner, playerId);

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (mgr)
			mgr.Dresser().DressOnSpawn_S(playerId, pOwner, GetFactionKey());
	}
}
