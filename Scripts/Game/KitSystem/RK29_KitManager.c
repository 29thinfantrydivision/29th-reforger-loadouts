//------------------------------------------------------------------------------------------------
//! The kit system on this machine: it boots the parts, hands them out, and passes the game mode's
//! events on. Runs on every machine; methods ending in _S are the server's.
//------------------------------------------------------------------------------------------------
class RK29_KitManager
{
	protected static ref RK29_KitManager s_Instance;

	protected ref RK29_KitSetup m_Setup;
	protected ref RK29_KitRegistry m_Kits = new RK29_KitRegistry();
	protected ref RK29_RoundTimerProbe m_Phase = new RK29_RoundTimerProbe();
	protected ref RK29_PlayerKits m_Players;
	protected ref RK29_PlayerDresser m_Dresser;
	protected ref RK29_KitCounts m_Counts;

	//------------------------------------------------------------------------------------------------
	void RK29_KitManager()
	{
		m_Players = new RK29_PlayerKits(this);
		m_Dresser = new RK29_PlayerDresser(this);
		m_Counts = new RK29_KitCounts(this);
	}

	//------------------------------------------------------------------------------------------------
	static RK29_KitManager GetInstance()
	{
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! The merged config the whole kit system reads; null before Init.
	RK29_KitSetup Setup()
	{
		return m_Setup;
	}

	//------------------------------------------------------------------------------------------------
	//! The setup for whoever may ask before Boot: null then.
	static RK29_KitSetup CurrentSetup()
	{
		if (!s_Instance)
			return null;
		return s_Instance.m_Setup;
	}

	//------------------------------------------------------------------------------------------------
	RK29_KitRegistry Kits()
	{
		return m_Kits;
	}

	//------------------------------------------------------------------------------------------------
	RK29_RoundTimerProbe Phase()
	{
		return m_Phase;
	}

	//------------------------------------------------------------------------------------------------
	RK29_PlayerKits Players()
	{
		return m_Players;
	}

	//------------------------------------------------------------------------------------------------
	RK29_PlayerDresser Dresser()
	{
		return m_Dresser;
	}

	//------------------------------------------------------------------------------------------------
	RK29_KitCounts Counts()
	{
		return m_Counts;
	}

	//------------------------------------------------------------------------------------------------
	//! Called from GM29_KitLoadouts after injection, on every machine. Statics and the game's call
	//! queue both outlive the world, so the old manager lets go first and what the client remembered of
	//! the last session is cleared here.
	static void Boot(notnull array<ref SCR_BasePlayerLoadout> loadouts)
	{
		if (s_Instance)
			s_Instance.Stop();

		RK29_LocalStash.Clear();
		RK29_QuickBarRestore.Clear();
		RK29_LoadoutMenu.ForgetSession();

		s_Instance = new RK29_KitManager();
		s_Instance.Init(loadouts);
	}

	//------------------------------------------------------------------------------------------------
	protected void Init(notnull array<ref SCR_BasePlayerLoadout> loadouts)
	{
		// first: a cache that outlived the world would hand out last session's files
		RK29_ConfigLoader.ClearCaches();
		RK29_Prefabs.ClearCaches();
		RK29_GunFacts.ClearCaches();
		RK29_MagazineFacts.ClearCaches();
		RK29_GarmentFacts.ClearCaches();
		RK29_ZoomRange.ClearCaches();
		RK29_KitApply.ClearCaches();
		RK29_Log.ForgetOnce();
		RK29_OfferCache.ForgetOffers();
		RK29_ItemNames.ClearCache();

		m_Setup = RK29_ConfigLoader.Load();
		m_Phase.m_bNoTimerOpen = m_Setup.m_bNoTimerOpen;
		RK29_Log.s_bVerbose = m_Setup.m_bVerboseLogging;
		if (RK29_Log.s_bVerbose)
			Print("[RK29] verbose apply trace ENABLED - turn m_bVerboseLogging off before a live session", LogLevel.WARNING);

		// the config sweeps are for whoever can act on them - the host's log, Workbench included
		if (Replication.IsServer())
			RK29_KitLint.Run(m_Setup);

		m_Kits.Build(m_Setup, loadouts);

		if (Replication.IsServer())
		{
			SubscribeLifecycle_S();
			m_Counts.Start();
		}

		RK29_KitHud.Boot();
	}

	//------------------------------------------------------------------------------------------------
	protected void Stop()
	{
		m_Players.Stop();
		m_Dresser.Stop();
		m_Counts.Stop();

		SCR_FactionManager fm = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		if (fm && fm.GetOnPlayerFactionChanged_S())
			fm.GetOnPlayerFactionChanged_S().Remove(OnPlayerFactionChanged_S);

		SCR_BaseGameMode gm = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (!gm)
			return;

		if (gm.GetOnPlayerSpawned())
			gm.GetOnPlayerSpawned().Remove(OnPlayerSpawned_S);
		if (gm.GetOnPlayerKilled())
			gm.GetOnPlayerKilled().Remove(OnPlayerKilled_S);
		if (gm.GetOnPlayerDeleted())
			gm.GetOnPlayerDeleted().Remove(OnPlayerDeleted_S);
		if (gm.GetOnPlayerDisconnected())
			gm.GetOnPlayerDisconnected().Remove(OnPlayerDisconnected_S);
		if (gm.GetOnPlayerAuditSuccess())
			gm.GetOnPlayerAuditSuccess().Remove(OnPlayerAuditSuccess_S);
	}

	//------------------------------------------------------------------------------------------------
	//! The player lifecycle, off the game mode's own invokers. Subscribed rather than forwarded,
	//! so the shared game mode need not know which manager is live.
	protected void SubscribeLifecycle_S()
	{
		SCR_BaseGameMode gm = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (!gm)
		{
			Print("[RK29] no game mode at boot - lifecycle events will not reach the manager",
				LogLevel.ERROR);
			return;
		}

		if (gm.GetOnPlayerSpawned())
			gm.GetOnPlayerSpawned().Insert(OnPlayerSpawned_S);
		if (gm.GetOnPlayerKilled())
			gm.GetOnPlayerKilled().Insert(OnPlayerKilled_S);
		if (gm.GetOnPlayerDeleted())
			gm.GetOnPlayerDeleted().Insert(OnPlayerDeleted_S);
		if (gm.GetOnPlayerDisconnected())
			gm.GetOnPlayerDisconnected().Insert(OnPlayerDisconnected_S);
		if (gm.GetOnPlayerAuditSuccess())
			gm.GetOnPlayerAuditSuccess().Insert(OnPlayerAuditSuccess_S);

		// a side change is announced nowhere the game mode's invokers reach
		SCR_FactionManager fm = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		if (fm && fm.GetOnPlayerFactionChanged_S())
			fm.GetOnPlayerFactionChanged_S().Insert(OnPlayerFactionChanged_S);
	}

	//------------------------------------------------------------------------------------------------
	//! Null for a player mid-disconnect.
	static SCR_PlayerController PlayerControllerOf(int playerId)
	{
		return SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
	}

	//------------------------------------------------------------------------------------------------
	//! The body this player controls, or null when there is none or it is dead. An unconscious one is
	//! alive.
	static SCR_ChimeraCharacter LivingCharacterOf(int playerId)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(
			GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId));
		if (!character || !character.GetCharacterController() || character.GetCharacterController().IsDead())
			return null;
		return character;
	}

	//------------------------------------------------------------------------------------------------
	//! Every event below checks this is still the running manager: an invoker holds the object it was
	//! given, and Boot replaces the manager with each world.
	protected bool IsRunning_S()
	{
		return Replication.IsServer() && s_Instance == this;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPlayerSpawned_S(int playerId, IEntity entity)
	{
		if (!IsRunning_S())
			return;
		m_Dresser.OnSpawned_S(playerId, entity);
		m_Counts.Queue_S();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPlayerKilled_S(notnull SCR_InstigatorContextData instigatorContextData)
	{
		if (IsRunning_S())
			m_Counts.Queue_S();
	}

	//------------------------------------------------------------------------------------------------
	//! A controlled body taken away without a death.
	protected void OnPlayerDeleted_S(int playerId, IEntity player)
	{
		if (IsRunning_S())
			m_Counts.Queue_S();
	}

	//------------------------------------------------------------------------------------------------
	void OnPlayerFactionChanged_S(int playerId, SCR_PlayerFactionAffiliationComponent comp,
		Faction faction)
	{
		if (IsRunning_S())
			m_Counts.Queue_S();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPlayerDisconnected_S(int playerId, KickCauseCode cause, int timeout)
	{
		if (!IsRunning_S())
			return;
		m_Players.Leave_S(playerId);
		m_Counts.Queue_S();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPlayerAuditSuccess_S(int playerId)
	{
		if (IsRunning_S())
			m_Players.Rejoin_S(playerId);
	}
}
