//------------------------------------------------------------------------------------------------
//! How many living players wear each kit, and how many magnified sights they carry, for the briefing. Server
//! only. Always counted from scratch.
//------------------------------------------------------------------------------------------------
class RK29_KitCounts
{
	//! The Round Timer keeps its phase in a field with no invoker, so a briefing's start has to be polled.
	protected static const int PHASE_WATCH_MS = 1000;

	//! In PHASE_WATCH_MS ticks. The briefing recounts on its own because some changes raise no event: a
	//! reconnect onto a held body, a click on a deploy row, a death while possessing an AI.
	protected static const int SWEEP_TICKS = 10;

	//! On, that recount also works out the remembered sight counts again and logs a mismatch, at about 2 ms for
	//! each living player. For testing a change to what an offer depends on.
	protected static const bool VERIFY_MAGNIFIED = false;

	protected RK29_KitManager m_Manager;
	protected bool m_bQueued;
	protected bool m_bWasBriefing;
	protected int m_iSweepTicks;

	//! Only the sweep asked for the next recount, so anything it corrects is a change with no event.
	protected bool m_bSweepAlone;

	//------------------------------------------------------------------------------------------------
	void RK29_KitCounts(notnull RK29_KitManager manager)
	{
		m_Manager = manager;
	}

	//------------------------------------------------------------------------------------------------
	void Start()
	{
		GetGame().GetCallqueue().CallLater(WatchPhase_S, PHASE_WATCH_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	void Stop()
	{
		GetGame().GetCallqueue().Remove(WatchPhase_S);
		GetGame().GetCallqueue().Remove(Recompute_S);
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchPhase_S()
	{
		if (!Replication.IsServer() || RK29_KitManager.GetInstance() != m_Manager)
			return;

		bool briefing = m_Manager.Phase().IsBriefing();
		if (briefing && !m_bWasBriefing)
		{
			m_iSweepTicks = 0;
			Queue_S();
		}
		else if (briefing)
		{
			m_iSweepTicks++;
			if (m_iSweepTicks >= SWEEP_TICKS)
			{
				m_iSweepTicks = 0;
				m_bSweepAlone = !m_bQueued;
				Queue_S();
			}
		}
		m_bWasBriefing = briefing;
	}

	//------------------------------------------------------------------------------------------------
	void Queue_S()
	{
		if (!Replication.IsServer() || m_bQueued)
			return;
		m_bQueued = true;
		GetGame().GetCallqueue().CallLater(Recompute_S, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void Recompute_S()
	{
		bool sweepAlone = m_bSweepAlone;
		m_bSweepAlone = false;
		m_bQueued = false;

		// only a briefing shows these, and it recounts when it begins
		if (!Replication.IsServer() || !m_Manager.Phase().IsBriefing())
			return;

		SCR_GameModeEditor gm = SCR_GameModeEditor.Cast(GetGame().GetGameMode());
		if (!gm)
			return;

		array<int> alive = {};
		array<int> magnified = {};
		for (int i = 0, n = m_Manager.Kits().Count(); i < n; i++)
		{
			alive.Insert(0);
			magnified.Insert(0);
		}

		bool verify = sweepAlone && VERIFY_MAGNIFIED;
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int playerId : players)
		{
			// their own body: while a Game Master possesses an AI, that is not the one they control
			if (!RK29_KitManager.Living(SCR_PossessingManagerComponent.GetPlayerMainEntity(playerId)))
				continue;

			RK29_Kit kit = m_Manager.Players().WornKit(playerId);
			if (!kit)
				continue;

			int index = kit.m_iIndex;
			alive[index] = alive[index] + 1;

			// do not fold the call into the add: Enforce replaces a held array read with the last value of an
			// int or enum foreach run under the call
			int counted = MagnifiedFor_S(playerId, kit, verify);
			magnified[index] = magnified[index] + counted;
		}

		if (gm.RK29_SetCounts_S(alive, magnified) && sweepAlone)
			Print("[RK29] count sweep corrected the kit tally - a change reached it with no event"
				+ " (reconnect onto a held body, a deploy-menu loadout request, or a death while possessing)",
				LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Sights, not players: one can carry two. Remembered per selection, or per kit for everybody on its
	//! defaults.
	protected int MagnifiedFor_S(int playerId, notnull RK29_Kit kit, bool verify)
	{
		// picks made for another kit say nothing about this one
		RK29_PlayerSelection picked = m_Manager.Players().SelectionOf(playerId);
		if (picked && (picked.m_Kit != kit || picked.m_aPicks.IsEmpty()))
			picked = null;

		int known = kit.m_iMagnified;
		array<ref RK29_ChoicePick> picks;
		if (picked)
		{
			known = picked.m_iMagnified;
			picks = picked.m_aPicks;
		}
		if (known >= 0 && !verify)
			return known;

		RK29_KitOffer offer = kit.Offer(m_Manager.Setup(), picks);
		if (!offer || offer.m_aGroups.IsEmpty())
			return 0;

		int fresh = RK29_MagnifiedTally.MagnifiedCount(offer);
		if (known >= 0 && known != fresh)
			Print(string.Format("[RK29] magnified count MISMATCH - %1 remembered, %2 worked out again."
				+ " Player %3 (%4), kit '%5', picks '%6'. The remembered one has been replaced.",
				known, fresh, playerId, GetGame().GetPlayerManager().GetPlayerName(playerId),
				kit.m_sName, RK29_ChoicePicks.EncodePicks(picks)), LogLevel.WARNING);

		if (picked)
			picked.m_iMagnified = fresh;
		else
			kit.m_iMagnified = fresh;
		return fresh;
	}

	//------------------------------------------------------------------------------------------------
	void Forget_S()
	{
		m_Manager.Kits().ForgetMagnified();
		m_Manager.Players().ForgetMagnified();
		Queue_S();
	}
}
