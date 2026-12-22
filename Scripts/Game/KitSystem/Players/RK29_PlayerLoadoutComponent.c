//------------------------------------------------------------------------------------------------
//! Lets the kit system put a living player on another loadout row.
//------------------------------------------------------------------------------------------------
modded class SCR_PlayerLoadoutComponent
{
	//------------------------------------------------------------------------------------------------
	//! Server only. Skips CanAssignLoadout_S, which may refuse a living player.
	bool RK29_AssignLoadout_S(notnull SCR_BasePlayerLoadout loadout)
	{
		if (!Replication.IsServer())
			return false;

		SCR_LoadoutManager lm = GetGame().GetLoadoutManager();
		if (!lm)
			return false;
		int loadoutIndex = lm.GetLoadoutIndex(loadout);
		if (loadoutIndex < 0)
		{
			Print(string.Format("[RK29] loadout '%1' not registered - not assigned",
				loadout.GetLoadoutName()), LogLevel.WARNING);
			return false;
		}

		AssignLoadout_S(loadoutIndex);

		// m_Loadout is not replicated: the owner learns it only from this response, and without it the deploy
		// menu reads a stale one. Not while a request is in flight: vanilla locks with this same component,
		// so a response would release that lock and answer a request the owner never made.
		SCR_SpawnLockComponent lock = GetLock();
		if (!lock || (!lock.IsLocked(true) && !lock.IsLocked(false)))
			SendRequestLoadoutResponse_S(loadoutIndex, true);

		return true;
	}
}
