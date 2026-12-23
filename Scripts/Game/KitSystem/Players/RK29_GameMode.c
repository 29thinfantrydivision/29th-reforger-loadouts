//------------------------------------------------------------------------------------------------
//! Kit counts and tag switches, replicated on the game mode, and the client's side-change and chat hooks. The
//! count arrays are indexed by RK29_Kit.m_iIndex.
//------------------------------------------------------------------------------------------------
void RK29_OnCountsChangedMethod();
typedef func RK29_OnCountsChangedMethod;
typedef ScriptInvokerBase<RK29_OnCountsChangedMethod> RK29_OnCountsChangedInvoker;

modded class SCR_GameModeEditor
{
	[RplProp(onRplName: "OnRK29CountsChanged")]
	protected ref array<int> m_aRK29AliveCounts = {};

	[RplProp(onRplName: "OnRK29CountsChanged")]
	protected ref array<int> m_aRK29MagnifiedCounts = {};

	protected ref RK29_OnCountsChangedInvoker m_RK29_OnCountsChanged;

	//! The text form of RK29_TagRules, "" when nothing is switched.
	[RplProp(onRplName: "OnRK29TagsChanged")]
	protected string m_sRK29TagWire;

	protected ref RK29_TagRules m_RK29_TagRules;
	protected string m_sRK29TagWireRead;

	[RplProp(onRplName: "OnRK29TagsShowAllChanged")]
	protected bool m_bRK29TagsShowAll;

	//------------------------------------------------------------------------------------------------
	RK29_OnCountsChangedInvoker RK29_GetOnCountsChanged()
	{
		if (!m_RK29_OnCountsChanged)
			m_RK29_OnCountsChanged = new RK29_OnCountsChangedInvoker();
		return m_RK29_OnCountsChanged;
	}

	//------------------------------------------------------------------------------------------------
	//! Server only. True when a count changed. Fills the arrays in place before BumpMe, as vanilla does
	//! (SCR_CampaignSuppliesComponent); do not assign new ones.
	bool RK29_SetCounts_S(notnull array<int> alive, notnull array<int> magnified)
	{
		if (RK29_ArraysEqual(m_aRK29AliveCounts, alive) && RK29_ArraysEqual(m_aRK29MagnifiedCounts, magnified))
			return false;

		m_aRK29AliveCounts.Copy(alive);
		m_aRK29MagnifiedCounts.Copy(magnified);
		Replication.BumpMe();

		// the server gets no callback for its own write
		OnRK29CountsChanged();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	int RK29_GetAliveCount(int kitIndex)
	{
		if (!m_aRK29AliveCounts || kitIndex < 0 || kitIndex >= m_aRK29AliveCounts.Count())
			return 0;
		return m_aRK29AliveCounts[kitIndex];
	}

	//------------------------------------------------------------------------------------------------
	int RK29_GetMagnifiedCount(int kitIndex)
	{
		if (!m_aRK29MagnifiedCounts || kitIndex < 0 || kitIndex >= m_aRK29MagnifiedCounts.Count())
			return 0;
		return m_aRK29MagnifiedCounts[kitIndex];
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRK29CountsChanged()
	{
		if (m_RK29_OnCountsChanged)
			m_RK29_OnCountsChanged.Invoke();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool RK29_ArraysEqual(array<int> a, array<int> b)
	{
		if (!a || !b || a.Count() != b.Count())
			return false;
		for (int i = 0, n = a.Count(); i < n; i++)
		{
			if (a[i] != b[i])
				return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	string RK29_GetTagWire()
	{
		return m_sRK29TagWire;
	}

	//------------------------------------------------------------------------------------------------
	//! Parsed on the first ask after the text changes, so a late joiner's snapshot works in whatever order it
	//! lands. Never edit the result: RK29_KitTags builds a new one.
	RK29_TagRules RK29_GetTagRules()
	{
		if (!m_RK29_TagRules || m_sRK29TagWireRead != m_sRK29TagWire)
		{
			m_RK29_TagRules = new RK29_TagRules();
			m_RK29_TagRules.FromWire(m_sRK29TagWire);
			m_sRK29TagWireRead = m_sRK29TagWire;
		}
		return m_RK29_TagRules;
	}

	//------------------------------------------------------------------------------------------------
	void RK29_SetTagWire_S(string wire)
	{
		if (wire == m_sRK29TagWire)
			return;

		m_sRK29TagWire = wire;
		Replication.BumpMe();

		OnRK29TagsChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRK29TagsChanged()
	{
		RK29_KitTags.OnChanged();
	}

	//------------------------------------------------------------------------------------------------
	bool RK29_GetTagsShowAll()
	{
		return m_bRK29TagsShowAll;
	}

	//------------------------------------------------------------------------------------------------
	void RK29_SetTagsShowAll_S(bool showAll)
	{
		if (showAll == m_bRK29TagsShowAll)
			return;

		m_bRK29TagsShowAll = showAll;
		Replication.BumpMe();
		OnRK29TagsShowAllChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRK29TagsShowAllChanged()
	{
		GM29_ModSettingsRegistry.RequestRefresh(RK29_TagSettingsPage.PAGE_ID);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: offers the remembered kit once the local player has a side. The invoker does not fire again
	//! for a side assigned before this runs, hence the direct call, as in
	//! SCR_GameModeCampaign.OnPlayerRegistered.
	override void OnPlayerRegistered(int playerId)
	{
		super.OnPlayerRegistered(playerId);

		SCR_PlayerController local = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!local || playerId != local.GetPlayerId())
			return;

		SCR_PlayerFactionAffiliationComponent affiliation = SCR_PlayerFactionAffiliationComponent.Cast(
			local.FindComponent(SCR_PlayerFactionAffiliationComponent));
		if (!affiliation || !affiliation.GetOnPlayerFactionChangedInvoker())
			return;

		// registration can run more than once for one controller
		affiliation.GetOnPlayerFactionChangedInvoker().Remove(RK29_OnLocalFactionAssigned);
		affiliation.GetOnPlayerFactionChangedInvoker().Insert(RK29_OnLocalFactionAssigned);

		Faction already = affiliation.GetAffiliatedFaction();
		if (already)
			RK29_OnLocalFactionAssigned(affiliation, null, already);
	}

	//------------------------------------------------------------------------------------------------
	//! Offers the server the saved kit this client last wore as the side's default kit, on every side change.
	//! The default and not the kit last played: a session starts on the roster's kit, and only its picks are
	//! remembered. The server ignores it when it already holds a kit for the player.
	protected void RK29_OnLocalFactionAssigned(SCR_PlayerFactionAffiliationComponent component,
		Faction previous, Faction current)
	{
		if (!current)
			return;

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr || !mgr.Setup())
			return;

		string kitName = mgr.Setup().DefaultKitName(current.GetFactionKey());
		if (kitName == "")
			return;

		RK29_KitLastUsedStore store = RK29_KitLastUsedStore.GetInstance();
		if (!store)
			return;

		RK29_ELastUsedStatus status;
		string presetName;
		string wire = store.WireFor(kitName, status, presetName);
		if (wire == "")
		{
			RK29_HintUnseededKit(status, presetName);
			return;
		}

		SCR_PlayerController local = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (local)
			local.RK29_SeedKit(kitName, wire);

		if (status == RK29_ELastUsedStatus.RETAGGED)
			SCR_HintManagerComponent.ShowCustomHint(string.Format("The gear allowed here has changed since"
				+ " you saved '%1', so some of it is different. Open the loadout menu to see what.",
				presetName), "SAVED KIT CHANGED", 12);
	}

	//------------------------------------------------------------------------------------------------
	//! MISSING is not said: the player deleted or renamed that kit themselves.
	protected void RK29_HintUnseededKit(RK29_ELastUsedStatus status, string presetName)
	{
		string why;
		switch (status)
		{
			case RK29_ELastUsedStatus.OUTDATED:
				why = "has changed since you saved it";
				break;
			case RK29_ELastUsedStatus.UNREADABLE:
				why = "was saved in a format this version cannot read";
				break;
			case RK29_ELastUsedStatus.SHORT_POOL:
				why = "leaves a supply pool under its minimum";
				break;
			default:
				return;
		}

		SCR_HintManagerComponent.ShowCustomHint(string.Format("Your saved kit '%1' %2, so you start"
			+ " with the standard kit. Open the loadout menu to load it, then save it again.",
			presetName, why), "SAVED KIT NOT USED", 12);
	}

	//------------------------------------------------------------------------------------------------
	override void OnGameStart()
	{
		super.OnGameStart();

		GM29_ModSettingsRegistry.Register(new RK29_TagSettingsPage());
		RK29_WatchFactionsPlayable(true);

		SCR_ChatPanelManager chatMgr = SCR_ChatPanelManager.GetInstance();
		if (!chatMgr)
			return;

		ChatCommandInvoker inv = chatMgr.GetCommandInvoker("kitmenu");
		if (inv)
			inv.Insert(RK29_OnChatKitMenu);

		ChatCommandInvoker tagInv = chatMgr.GetCommandInvoker("kittag");
		if (tagInv)
			tagInv.Insert(RK29_OnChatKitTag);
	}

	//------------------------------------------------------------------------------------------------
	//! SCR_ChatPanelManager outlives this world, so a command left inserted would keep this game mode alive.
	override void OnGameEnd()
	{
		super.OnGameEnd();
		RK29_WatchFactionsPlayable(false);

		SCR_PlayerController local = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (local)
		{
			SCR_PlayerFactionAffiliationComponent affiliation = SCR_PlayerFactionAffiliationComponent.Cast(
				local.FindComponent(SCR_PlayerFactionAffiliationComponent));
			if (affiliation && affiliation.GetOnPlayerFactionChangedInvoker())
				affiliation.GetOnPlayerFactionChangedInvoker().Remove(RK29_OnLocalFactionAssigned);
		}

		SCR_ChatPanelManager chatMgr = SCR_ChatPanelManager.GetInstance();
		if (!chatMgr)
			return;

		ChatCommandInvoker inv = chatMgr.GetCommandInvoker("kitmenu");
		if (inv)
			inv.Remove(RK29_OnChatKitMenu);

		ChatCommandInvoker tagInv = chatMgr.GetCommandInvoker("kittag");
		if (tagInv)
			tagInv.Remove(RK29_OnChatKitTag);
	}

	//------------------------------------------------------------------------------------------------
	protected void RK29_WatchFactionsPlayable(bool watch)
	{
		FactionManager factionMgr = GetGame().GetFactionManager();
		if (!factionMgr)
			return;

		array<Faction> factions = {};
		factionMgr.GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			SCR_Faction scrFaction = SCR_Faction.Cast(faction);
			if (!scrFaction)
				continue;

			scrFaction.GetOnFactionPlayableChanged().Remove(RK29_OnFactionPlayableChanged);
			if (watch)
				scrFaction.GetOnFactionPlayableChanged().Insert(RK29_OnFactionPlayableChanged);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void RK29_OnFactionPlayableChanged(SCR_Faction faction, bool playable)
	{
		GM29_ModSettingsRegistry.RequestRefresh(RK29_TagSettingsPage.PAGE_ID);
	}

	//------------------------------------------------------------------------------------------------
	protected void RK29_OnChatKitMenu(SCR_ChatPanel panel, string data)
	{
		RK29_LoadoutMenu.Toggle();
	}

	//------------------------------------------------------------------------------------------------
	//! Reading is answered here; a switch goes to the server, which checks the player's rights.
	protected void RK29_OnChatKitTag(SCR_ChatPanel panel, string data)
	{
		string answer = RK29_KitTags.LocalAnswer(data);
		if (answer != "")
		{
			RK29_KitTags.ShowChatLine(answer);
			return;
		}

		SCR_PlayerController local = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (local)
			local.RK29_AskKitTag(data);
	}
}
