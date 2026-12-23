//------------------------------------------------------------------------------------------------
//! Which kit each player has chosen. Clients are not trusted: the picks are checked again on every resolve.
//------------------------------------------------------------------------------------------------
//! A kit and the picks laid over it. Never edited once made: a new request makes a new one.
class RK29_PlayerSelection
{
	RK29_Kit m_Kit;
	string m_sIdentityUid;  // persistent player identity, for reconnect parking

	//! Empty = every group at its default.
	ref array<ref RK29_ChoicePick> m_aPicks = {};

	//! Magnified sights under these picks, -1 until RK29_KitCounts has counted them.
	int m_iMagnified = -1;
}

//------------------------------------------------------------------------------------------------
class RK29_PlayerKitState
{
	ref RK29_PlayerSelection m_Selection;

	//! World time of the last request, refused ones included. Starts low enough for the first to pass.
	float m_fLastRequestMs = -RK29_PlayerKits.REQUEST_MIN_INTERVAL_MS;

	//! Goes up on every spawn and apply; a waiting apply made under an older value abandons itself.
	int m_iApplyGen;
	ref RK29_PendingApply m_Pending;

	//! Dressed as it spawned, so OnSpawned_S must not treat the body as a stock one.
	bool m_bDressedAtSpawn;

	//------------------------------------------------------------------------------------------------
	//! Player ids are reused: m_iApplyGen goes up, or a newcomer could reach the value of a waiting apply.
	void Leave()
	{
		m_Selection = null;
		m_fLastRequestMs = -RK29_PlayerKits.REQUEST_MIN_INTERVAL_MS;
		m_iApplyGen++;
		m_Pending = null;
		m_bDressedAtSpawn = false;
	}
}

//------------------------------------------------------------------------------------------------
class RK29_PlayerKits
{
	static const int REQUEST_MIN_INTERVAL_MS = 500;

	protected static const int REJOIN_DELAY_MS = 2000;

	protected RK29_KitManager m_Manager;
	protected ref map<int, ref RK29_PlayerKitState> m_mStates = new map<int, ref RK29_PlayerKitState>();

	//! By identity uid. Never pruned: bounded by the players one session has seen.
	protected ref map<string, ref RK29_PlayerSelection> m_mParked = new map<string, ref RK29_PlayerSelection>();

	//------------------------------------------------------------------------------------------------
	void RK29_PlayerKits(notnull RK29_KitManager manager)
	{
		m_Manager = manager;
	}

	//------------------------------------------------------------------------------------------------
	void Stop()
	{
		GetGame().GetCallqueue().Remove(RestoreRejoinIdentity);
	}

	//------------------------------------------------------------------------------------------------
	RK29_PlayerKitState StateOf(int playerId)
	{
		RK29_PlayerKitState state = m_mStates.Get(playerId);
		if (!state)
		{
			state = new RK29_PlayerKitState();
			m_mStates.Set(playerId, state);
		}
		return state;
	}

	//------------------------------------------------------------------------------------------------
	//! Null for a player who has chosen nothing, and always null on a client.
	RK29_PlayerSelection SelectionOf(int playerId)
	{
		RK29_PlayerKitState state = m_mStates.Get(playerId);
		if (!state)
			return null;
		return state.m_Selection;
	}

	//------------------------------------------------------------------------------------------------
	//! The chosen kit if it is this side's, else the side's default; null when the side has none. A client
	//! only ever gets the default.
	RK29_Kit KitFor(int playerId, string factionKey)
	{
		RK29_PlayerSelection sel = SelectionOf(playerId);
		if (sel && sel.m_Kit.m_sFactionKey == factionKey)
			return sel.m_Kit;
		return m_Manager.Kits().DefaultFor(factionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! For the Current Kit row, the chosen kit; null when that belongs to another side.
	RK29_Kit WornKit(int playerId)
	{
		SCR_BasePlayerLoadout loadout = LoadoutOf(playerId);
		if (!loadout)
			return null;

		RK29_CurrentKitLoadout current = RK29_CurrentKitLoadout.Cast(loadout);
		if (!current)
			return m_Manager.Kits().Find(loadout.GetLoadoutName());

		RK29_PlayerSelection sel = SelectionOf(playerId);
		if (!sel || sel.m_Kit.m_sFactionKey != current.GetFactionKey())
			return null;
		return sel.m_Kit;
	}

	//------------------------------------------------------------------------------------------------
	static SCR_BasePlayerLoadout LoadoutOf(int playerId)
	{
		SCR_LoadoutManager loadouts = GetGame().GetLoadoutManager();
		if (!loadouts)
			return null;
		return loadouts.GetPlayerLoadout(playerId);
	}

	//------------------------------------------------------------------------------------------------
	void Request_S(int playerId, string kitName, string choices)
	{
		if (!Replication.IsServer())
			return;

		// a refusal counts too, or a rejected request could be retried without limit
		RK29_PlayerKitState state = StateOf(playerId);
		float nowMs = GetGame().GetWorld().GetWorldTime();
		float sinceLastMs = nowMs - state.m_fLastRequestMs;
		state.m_fLastRequestMs = nowMs;

		RK29_Kit kit = RequestedKit_S(playerId, kitName, sinceLastMs);
		if (!kit)
			return;

		RK29_PlayerSelection sel = NewSelection_S(playerId, kit);
		RK29_ChoicePicks.ParsePicks(choices, sel.m_aPicks);

		// the menu never sends this. Refused rather than corrected, or the player would get gear nobody chose
		RK29_KitOffer offer = kit.Offer(m_Manager.Setup(), sel.m_aPicks);
		string shortGroup = offer.FirstUnderMinGroup();
		if (shortGroup != "")
		{
			Print(string.Format("[RK29] kit request refused - '%1' picks leave group '%2' under its"
				+ " minimum (player %3)", kitName, shortGroup, playerId), LogLevel.WARNING);
			return;
		}

		// a living body commits when its re-dress runs, so one cancelled or cut short keeps the old kit
		SCR_ChimeraCharacter character = RK29_KitManager.LivingCharacterOf(playerId);
		if (!character)
		{
			Commit_S(playerId, sel);
			return;
		}

		RK29_ResolvedKit resolved = RK29_KitIssue.Resolve(kit.m_Base, offer);
		m_Manager.Dresser().Queue_S(playerId, character, sel, resolved);
	}

	//------------------------------------------------------------------------------------------------
	//! The round phase, a vehicle seat and the sights are no reason to refuse: the offer has settled what a
	//! gun can mount.
	protected RK29_Kit RequestedKit_S(int playerId, string kitName, float sinceLastMs)
	{
		if (sinceLastMs < REQUEST_MIN_INTERVAL_MS)
		{
			RK29_Log.Trace(string.Format("[RK29] request throttled - player %1 asked again within"
				+ " %2 ms", playerId, REQUEST_MIN_INTERVAL_MS));
			return null;
		}

		RK29_Kit kit = m_Manager.Kits().Find(kitName);
		if (!kit)
		{
			Print(string.Format("[RK29] request rejected - unknown kit '%1' (player %2)",
				kitName, playerId), LogLevel.WARNING);
			return null;
		}

		Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);
		if (!faction || faction.GetFactionKey() != kit.m_sFactionKey)
		{
			Print(string.Format("[RK29] request rejected - kit faction mismatch"
				+ " (player %1)", playerId), LogLevel.WARNING);
			return null;
		}

		if (!kit.IsOffered())
		{
			Print(string.Format("[RK29] request rejected - kit not on this side's list"
				+ " (player %1)", playerId), LogLevel.WARNING);
			return null;
		}

		return kit;
	}

	//------------------------------------------------------------------------------------------------
	//! A client's remembered kit. A kit parked at a disconnect or asked for this session outranks it.
	void Seed_S(int playerId, string kitName, string choices)
	{
		if (!Replication.IsServer())
			return;

		RK29_PlayerSelection held = SelectionOf(playerId);
		Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);
		if (held && faction && held.m_Kit.m_sFactionKey == faction.GetFactionKey())
		{
			RK29_Log.Trace(string.Format("[RK29] kit seed ignored - player %1 already has"
				+ " '%2' on this side", playerId, held.m_Kit.m_sName));
			return;
		}

		Request_S(playerId, kitName, choices);
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_PlayerSelection NewSelection_S(int playerId, notnull RK29_Kit kit)
	{
		RK29_PlayerSelection sel = new RK29_PlayerSelection();
		sel.m_Kit = kit;
		sel.m_sIdentityUid = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);
		return sel;
	}

	//------------------------------------------------------------------------------------------------
	void Commit_S(int playerId, notnull RK29_PlayerSelection sel)
	{
		StateOf(playerId).m_Selection = sel;
		AssignRow_S(playerId, sel.m_Kit);
		Notify_S(playerId, sel);
		m_Manager.Counts().Queue_S();
	}

	//------------------------------------------------------------------------------------------------
	//! Drops a kit of another side and stores the default for a player with none, so the counts, the menu and
	//! the deploy row agree. Null when the side has no kits.
	RK29_PlayerSelection SelectionForSpawn_S(int playerId, string factionKey)
	{
		RK29_PlayerKitState state = StateOf(playerId);
		RK29_PlayerSelection sel = state.m_Selection;

		// a caller that could not name a side must not cost the player a good kit
		if (factionKey == "" || (sel && sel.m_Kit.m_sFactionKey == factionKey))
			return sel;

		if (sel)
			RK29_Log.Trace(string.Format("[RK29] player %1 stash '%2' does not belong to side '%3'"
				+ " - re-seeding", playerId, sel.m_Kit.m_sName, factionKey));

		state.m_Selection = null;
		RK29_Kit kit = m_Manager.Kits().DefaultFor(factionKey);
		if (!kit)
			return null;

		sel = NewSelection_S(playerId, kit);
		state.m_Selection = sel;
		Notify_S(playerId, sel);

		RK29_Log.Trace(string.Format("[RK29] player %1 had no kit - started on '%2'",
			playerId, kit.m_sName));
		return sel;
	}

	//------------------------------------------------------------------------------------------------
	//! Every change of selection must come through here, or the client's preview shows something else.
	protected static void Notify_S(int playerId, notnull RK29_PlayerSelection sel)
	{
		SCR_PlayerController pc = RK29_KitManager.PlayerControllerOf(playerId);
		if (pc)
			pc.RK29_NotifyKitSaved_S(sel.m_Kit.m_sName, RK29_ChoicePicks.EncodePicks(sel.m_aPicks));
	}

	//------------------------------------------------------------------------------------------------
	//! The Current Kit row is what keeps the kit after a respawn; the kit's own row lasts only until they
	//! die.
	protected static void AssignRow_S(int playerId, notnull RK29_Kit kit)
	{
		SCR_LoadoutManager loadouts = GetGame().GetLoadoutManager();
		if (!loadouts)
			return;

		SCR_BasePlayerLoadout row = loadouts.RK29_FindCurrentKitRow(kit.m_sFactionKey);
		if (!row)
		{
			Print(string.Format("[RK29] config WARNING - faction '%1' has no Current Kit loadout;"
				+ " customization will not survive respawn", kit.m_sFactionKey), LogLevel.WARNING);
			row = loadouts.RK29_FindLoadoutByName(kit.m_sName);
		}

		SCR_PlayerController pc = RK29_KitManager.PlayerControllerOf(playerId);
		if (!pc || !row)
			return;

		SCR_PlayerLoadoutComponent assigned = SCR_PlayerLoadoutComponent.Cast(pc.FindComponent(SCR_PlayerLoadoutComponent));
		if (assigned && assigned.GetAssignedLoadout() != row)
			assigned.RK29_AssignLoadout_S(row);
	}

	//------------------------------------------------------------------------------------------------
	void Leave_S(int playerId)
	{
		RK29_PlayerKitState state = StateOf(playerId);
		RK29_PlayerSelection sel = state.m_Selection;
		state.Leave();
		if (sel && sel.m_sIdentityUid != "")
			m_mParked.Set(sel.m_sIdentityUid, sel);
	}

	//------------------------------------------------------------------------------------------------
	//! Their loadout row went with the old controller, so it is put back a little later.
	void Rejoin_S(int playerId)
	{
		string uid = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);
		if (uid == "")
			return;

		RK29_PlayerSelection sel = m_mParked.Get(uid);
		if (!sel)
			return;

		StateOf(playerId).m_Selection = sel;
		m_mParked.Remove(uid);
		Notify_S(playerId, sel);

		GetGame().GetCallqueue().CallLater(RestoreRejoinIdentity, REJOIN_DELAY_MS, false, playerId, uid);
	}

	//------------------------------------------------------------------------------------------------
	//! uid is who this was scheduled for: the id may be somebody else's by now.
	protected void RestoreRejoinIdentity(int playerId, string uid)
	{
		if (SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId) != uid)
			return;

		RK29_PlayerSelection sel = SelectionOf(playerId);
		if (!sel || !RK29_KitManager.LivingCharacterOf(playerId))
			return;

		AssignRow_S(playerId, sel.m_Kit);
		m_Manager.Counts().Queue_S();
	}

	//------------------------------------------------------------------------------------------------
	//! Parked ones too: their player can come back after the tags changed.
	void ForgetMagnified()
	{
		foreach (RK29_PlayerKitState state : m_mStates)
		{
			if (state.m_Selection)
				state.m_Selection.m_iMagnified = -1;
		}
		foreach (RK29_PlayerSelection parked : m_mParked)
			parked.m_iMagnified = -1;
	}
}
