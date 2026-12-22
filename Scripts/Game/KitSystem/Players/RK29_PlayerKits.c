//------------------------------------------------------------------------------------------------
//! Which kit each player has chosen. Requests arrive here, and nothing a client sends is trusted: the
//! picks are checked again on every resolve.
//------------------------------------------------------------------------------------------------
//! What a player has chosen: a kit and the picks laid over it. Never edited once made: a new request
//! makes a new one.
class RK29_PlayerSelection
{
	RK29_Kit m_Kit;
	string m_sIdentityUid;  // persistent player identity, for reconnect parking

	//! Empty = every group at its default.
	ref array<ref RK29_ChoicePick> m_aPicks = {};

	//! Magnified sights under these picks, -1 until counted; kept by RK29_KitCounts.
	int m_iMagnified = -1;
}

//------------------------------------------------------------------------------------------------
class RK29_PlayerKitState
{
	ref RK29_PlayerSelection m_Selection;

	//! World time of the last request, refused ones included. Starts low enough for the first to pass.
	float m_fLastRequestMs = -RK29_PlayerKits.REQUEST_MIN_INTERVAL_MS;

	//! Bumped on every spawn and every apply. A waiting apply carries the value it was made under and
	//! abandons itself once that is no longer current.
	int m_iApplyGen;
	ref RK29_PendingApply m_Pending;

	//! This body was dressed as it spawned, so the spawn event must not treat it as a stock one.
	bool m_bDressedAtSpawn;

	//------------------------------------------------------------------------------------------------
	//! Player ids are reused, so nothing here may reach the next player on this one. The generation
	//! moves on rather than back, or a newcomer could count up to an apply still waiting.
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
	//! Fewest milliseconds between two accepted requests from one player: cheap to send, not to
	//! serve.
	static const int REQUEST_MIN_INTERVAL_MS = 500;

	protected static const int REJOIN_DELAY_MS = 2000;

	protected RK29_KitManager m_Manager;
	protected ref map<int, ref RK29_PlayerKitState> m_mStates = new map<int, ref RK29_PlayerKitState>();

	//! Selections of players who left, by identity uid, for a rejoin onto the same body. Never
	//! pruned: bounded by the players one session has seen.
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
	//! The kit Current Kit would spawn for this player on this side: the one they chose, if it is this
	//! side's, else the side's default. A client only ever gets the default. Null when the side has no
	//! kits.
	RK29_Kit KitFor(int playerId, string factionKey)
	{
		RK29_PlayerSelection sel = SelectionOf(playerId);
		if (sel && sel.m_Kit.m_sFactionKey == factionKey)
			return sel.m_Kit;
		return m_Manager.Kits().DefaultFor(factionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! The kit a player's loadout row stands for, with Current Kit read as the kit they chose. Null
	//! when that kit belongs to the side they left.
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
	//! The one server entry for a kit request.
	void Request_S(int playerId, string kitName, string choices)
	{
		if (!Replication.IsServer())
			return;

		// a refusal holds the window too, or a rejected request can be retried unthrottled
		RK29_PlayerKitState state = StateOf(playerId);
		float nowMs = GetGame().GetWorld().GetWorldTime();
		float sinceLastMs = nowMs - state.m_fLastRequestMs;
		state.m_fLastRequestMs = nowMs;

		RK29_Kit kit = RequestedKit_S(playerId, kitName, sinceLastMs);
		if (!kit)
			return;

		RK29_PlayerSelection sel = NewSelection_S(playerId, kit);
		RK29_ChoicePicks.ParsePicks(choices, sel.m_aPicks);

		// the picker refuses to send a kit that leaves a pool under its floor, so a wire that says
		// otherwise is not one this server issues. Dropped rather than clamped: the player's own menu
		// has already told them which group is short, and quietly issuing something else would put
		// gear on the body that nobody chose
		RK29_KitOffer offer = kit.Offer(m_Manager.Setup(), sel.m_aPicks);
		string shortGroup = offer.FirstUnderMinGroup();
		if (shortGroup != "")
		{
			Print(string.Format("[RK29] kit request refused - '%1' picks leave group '%2' under its"
				+ " minimum (player %3)", kitName, shortGroup, playerId), LogLevel.WARNING);
			return;
		}

		// a living body commits when its re-dress runs, so an apply cancelled over busy hands, a
		// death or a respawn during the wait leaves the old kit as the stash too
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
	//! The kit to serve, or null with the reason logged. The round phase, a vehicle seat and the
	//! sights are no reason to refuse: a sight is a pick, and the offer already settled what the gun
	//! can mount.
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
	//! A client's remembered kit, sent once its side is known. Served as a request only where this
	//! server holds nothing for the player on that side: a reconnect's parked kit and one asked for
	//! this session both outrank a profile file, and only the server can tell a fresh join from a
	//! rejoin.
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
	//! Make `sel` this player's kit: what a spawn dresses from, and what every screen reads.
	void Commit_S(int playerId, notnull RK29_PlayerSelection sel)
	{
		StateOf(playerId).m_Selection = sel;
		AssignRow_S(playerId, sel.m_Kit);
		Notify_S(playerId, sel);
		m_Manager.Counts().Queue_S();
	}

	//------------------------------------------------------------------------------------------------
	//! The selection a spawn may dress from. One from the side the player left is dropped, and a
	//! player with none is started on the side's default as a real selection, so the counts, the picker
	//! and the respawn row agree. Null when the side has no kits.
	RK29_PlayerSelection SelectionForSpawn_S(int playerId, string factionKey)
	{
		RK29_PlayerKitState state = StateOf(playerId);
		RK29_PlayerSelection sel = state.m_Selection;

		// leave a good one alone rather than lose it to a caller that could not name a side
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
	//! Tell the client what the server settled on. Every selection change comes through here, or the
	//! client's preview works it out for itself and shows something else.
	protected static void Notify_S(int playerId, notnull RK29_PlayerSelection sel)
	{
		SCR_PlayerController pc = RK29_KitManager.PlayerControllerOf(playerId);
		if (pc)
			pc.RK29_NotifyKitSaved_S(sel.m_Kit.m_sName, RK29_ChoicePicks.EncodePicks(sel.m_aPicks));
	}

	//------------------------------------------------------------------------------------------------
	//! Record the player under their side's Current Kit row, which is what makes the kit survive a
	//! respawn. Without one the kit's own row keeps it until they die - loud, because the symptom
	//! shows up a death later.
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
	//! Give a returning player, on whatever id they now have, the kit they left with. Their loadout
	//! row died with the old controller and is put back a little later.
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
	//! `uid` is who this was scheduled for: by now the id may be somebody else's.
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
	//! Parked ones too: a player can rejoin after the tags changed.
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
