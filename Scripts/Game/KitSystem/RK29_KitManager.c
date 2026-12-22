//------------------------------------------------------------------------------------------------
//! Kit system core. Runs on every machine; server-only parts no-op elsewhere.
//------------------------------------------------------------------------------------------------

//! What a player has chosen: the kit name plus the picks is the whole selection.
class RK29_PlayerSelection
{
	string m_sKitName;
	string m_sIdentityUid;  // persistent player identity, for reconnect parking

	//! Choice picks (weapon/ammo/attachment groups). Empty = every group at its default.
	ref array<ref RK29_ChoicePick> m_aPicks = {};
}

//------------------------------------------------------------------------------------------------
//! What a player's magnified count was last computed from, so a recount can tell in two map
//! reads that it cannot have moved. The selection is held by REFERENCE on purpose: the request
//! path always builds a fresh RK29_PlayerSelection and never edits a stored one, so a different
//! object is exactly "these picks changed" and there is no invalidation for any site to forget.
//! A null m_Selection is a legitimate stamp - that player is on the kit's authored defaults. The
//! one other thing a count reads is the kit tags, and a tag switch drops every memo (OnTagsChanged).
class RK29_MagnifiedMemo
{
	ref RK29_PlayerSelection m_Selection;
	string m_sKitName;
	int m_iCount;
}

//------------------------------------------------------------------------------------------------
//! A live re-kit, resolved and waiting for the body's hands to come free.
class RK29_PendingApply
{
	int m_iPlayerId;
	int m_iGen;             // apply generation this was queued under; stale = abandon
	ref RK29_PlayerSelection m_Selection; // committed only when the re-dress runs
	ref RK29_KitStruct m_Kit;     // unedited, for the line that names the kit in the log
	ref RK29_KitStruct m_Edited;  // what actually gets applied
	ref array<ref RK29_AttachmentOrder> m_aOrders; // every attachment decision, bound to its own weapon
	ref map<int, ref array<ref RK29_LoadedPick>> m_mLoadedMags; // weapon slot -> the rounds it starts loaded with
	int m_iStance;
	float m_fDynStance;
	int m_iHeldSlot;        // weapon slot that was drawn, resolved to an RplId after the apply
	bool m_bHeldThrowable;  // that slot was a grenade/throwable slot: index alone cannot say (3 is shared)
	float m_fDeadline;
}

//------------------------------------------------------------------------------------------------
//! The HUD, the picker, the mannequin and the deploy row read the config and the kits through
//! Setup/KitByName/KitCount/KitNameAt. Nothing outside writes them.
//------------------------------------------------------------------------------------------------
class RK29_KitManager
{
	//! The one server-side poll: the Round Timer keeps its phase in a replicated field with no
	//! invoker, and this mod reads that field by name so it needs no hard dependency. Nothing
	//! else fires when a briefing begins - no player spawns, dies or moves - so the kit counts
	//! the HUD shows would stay at whatever the last player event left them.
	protected static const int PHASE_WATCH_MS = 1000;

	//! Backstop behind the player events the tally is rebuilt from, in PHASE_WATCH_MS ticks. The
	//! truth Recompute_S reads can change with nothing to hear it: a reconnect onto a reserved
	//! body is not a spawn, a deploy-menu row click reassigns the loadout through no invoker this
	//! mod holds, and a GM possession swaps the controlled entity outright. Every one of those
	//! shows a wrong number on every screen until the next unrelated event, so the tally is
	//! re-derived from scratch on this cadence and a correction is logged.
	//! The sweep has two jobs now and only the second can be switched off: it re-derives the worn
	//! kit and the alive tally, which nothing caches, AND it re-derives the magnified count with
	//! the caches bypassed to prove them - VERIFY_MAGNIFIED_CACHE. So this does not get deleted
	//! even once the "count sweep corrected" line has gone quiet.
	protected static const int RECOMPUTE_SWEEP_TICKS = 10;

	//! Whether the sweep bypasses the two caches this tally added - the per-player memo and
	//! RK29_OfferCache.s_mStandardMagnified - and reports a disagreement, or just reads them like
	//! any other pass. It proves THOSE TWO and nothing else: the fresh build still reads the
	//! prefab and composition caches underneath, and a fault both paths share by construction (the
	//! faction key weapons resolve under, or which selection answers for the kit) is invisible to
	//! it. On, because a cache that lies shows a wrong number on every
	//! screen in the briefing and nothing else would ever catch it; the price is one offer build
	//! per living player per sweep, which after the memo is this tally's whole remaining cost.
	//! Turn it off once a long briefing has logged no mismatch and the sweep is wanted for its
	//! uncached half alone.
	protected static const bool VERIFY_MAGNIFIED_CACHE = true;

	//! Fewest milliseconds between two accepted requests from one player: cheap to send, not to
	//! serve.
	protected static const int REQUEST_MIN_INTERVAL_MS = 500;

	//! Ceiling on the hands-free wait, not the sequencer - the wait ends on the condition. Past it
	//! the apply is cancelled, never forced: a long reload outlasts it. The client has already
	//! waited the same length before asking, so this only trips on what the server learns late.
	protected static const float HANDS_SETTLE_TIMEOUT_MS = 3000;

	//! First slot index a kit never claims on Character_Base: ClaimSlot hands out 0-2 only; the
	//! grenade slot and the hand-weapon slot both sit at 3, the throwable slot at 4. Vanilla's
	//! restore draws only slotIdx < 3.
	protected static const int FIRST_THROWABLE_SLOT = 3;

	static const ResourceName SETUP_CONF = "{AB29C0FFEEB20030}Configs/KitSystem/RK29_KitSetup.conf";

	protected static ref RK29_KitManager s_Instance;

	protected ref RK29_KitSetup m_Setup;

	protected ref map<string, ref RK29_KitStruct> m_mKits = new map<string, ref RK29_KitStruct>();

	//! The composition without choice-group resolution. A weapon choice is always laid over this,
	//! never over an already-resolved kit, or re-picking stacks that weapon's blocks twice.
	protected ref map<string, ref RK29_KitStruct> m_mKitsBase = new map<string, ref RK29_KitStruct>();

	//! A single slot would let two misconfigured sides re-announce each other on every deploy.
	protected ref array<string> m_aDefaultlessFactionsNoted = {};

	//! Same index space as SCR_LoadoutManager's list for as far as that list runs, then extends past
	//! its end with the picker-only kits; the count arrays use it too.
	protected ref array<string> m_aIndexToKit = {};
	//! read once at boot: asked per kit in every offer build, which was a linear scan each time
	protected ref array<string> m_aCurrentKitNames = {};

	//! kit name -> its index in m_aIndexToKit, built once that array is final. The scan it
	//! replaces ran per living player on every recount, and again for every KitIndexOf caller.
	protected ref map<string, int> m_mKitIndex = new map<string, int>();

	//! The only owner of the role identities stamped onto bodies. SCR_EditableEntityComponent
	//! declares its holder as a plain `SCR_UIInfo` with no `ref`, so SetInfoInstance takes a weak
	//! reference: an instance handed straight over can be collected out from under the component.
	protected ref map<string, ref RK29_KitUIInfo> m_mKitInfos = new map<string, ref RK29_KitUIInfo>();

	protected ref RK29_RoundTimerProbe m_Probe = new RK29_RoundTimerProbe();

	// ---- server only ----

	protected ref map<int, ref RK29_PlayerSelection> m_mSelections = new map<int, ref RK29_PlayerSelection>();

	//! stashes of disconnected players, keyed by identity uid - survives rejoin-on-body. Never
	//! pruned, by design: it is bounded by the distinct identities one session has seen.
	protected ref map<string, ref RK29_PlayerSelection> m_mParkedSelections = new map<string, ref RK29_PlayerSelection>();

	//! Bumped on every spawn and every apply. A deferred mutation carries the value it was
	//! scheduled under and abandons itself if it is no longer current.
	protected ref map<int, int> m_mApplyGen_S = new map<int, int>();

	protected ref map<int, float> m_mLastRequestMs_S = new map<int, float>();

	//! Players whose body the loadout hook dressed, so the spawn handler can tell that body from a
	//! stock spawn it must leave alone. Presence only - the value is never read.
	protected ref map<int, int> m_mSpawnApplied_S = new map<int, int>();

	//! At most one per player: a newer request bumps the generation, so an older pending
	//! abandons.
	protected ref map<int, ref RK29_PendingApply> m_mPendingApply_S = new map<int, ref RK29_PendingApply>();

	//! playerId -> the magnified count and the kit and selection it was computed from; see
	//! RK29_MagnifiedMemo for why that stamp needs no invalidation. What proves it is the count
	//! sweep - VERIFY_MAGNIFIED_CACHE.
	protected ref map<int, ref RK29_MagnifiedMemo> m_mMagnified_S = new map<int, ref RK29_MagnifiedMemo>();

	//! One rebuild per frame however many events asked: each resolves every living player's
	//! offer.
	protected bool m_bRecomputeQueued_S;
	protected bool m_bWasBriefing_S;  // WatchPhase_S edge memory

	//! Sweep bookkeeping: the tick counter, and whether the rebuild about to run is the sweep's
	//! own. Only set when no event had already queued one, so a correction the log blames on the
	//! sweep really is one the events missed.
	protected int m_iSweepTicks_S;
	protected bool m_bSweepRecompute_S;

	//------------------------------------------------------------------------------------------------
	static RK29_KitManager GetInstance()
	{
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	//! The merged config every RK29_KitResolve static takes as its first argument; null before Init.
	RK29_KitSetup Setup()
	{
		return m_Setup;
	}

	//------------------------------------------------------------------------------------------------
	//! The kit composed under this name, at its choice-group defaults; null when unknown.
	RK29_KitStruct KitByName(string kitName)
	{
		return m_mKits.Get(kitName);
	}

	//------------------------------------------------------------------------------------------------
	//! Size of the kit index space: the loadout list, then the picker-only kits past its end.
	int KitCount()
	{
		return m_aIndexToKit.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! The kit name at this index of that space; "" out of range, and "" for an unfilled list slot.
	string KitNameAt(int kitIndex)
	{
		if (kitIndex < 0 || kitIndex >= m_aIndexToKit.Count())
			return "";
		return m_aIndexToKit[kitIndex];
	}

	//------------------------------------------------------------------------------------------------
	//! Called from GM29_KitLoadouts after injection, on every machine. Statics survive a scenario
	//! change; the callqueue does not.
	static void Boot(notnull array<ref SCR_BasePlayerLoadout> loadouts)
	{
		// The outgoing manager must let go first: the game's call queue outlives the world, so a
		// timer it left armed would keep a dead manager alive and ticking.
		if (s_Instance)
			s_Instance.Unsubscribe();

		// Stated, not inherited. Client-side session statics survive a world rebuild inside one
		// process, so the deploy row and menu would open on the previous session's kit.
		RK29_LocalStash.Clear();
		RK29_QuickBarRestore.Clear();
		RK29_LoadoutMenu.ForgetSession();

		s_Instance = new RK29_KitManager();
		s_Instance.Init(loadouts);
	}

	//------------------------------------------------------------------------------------------------
	protected void Unsubscribe()
	{
		// a repeating timer that survived a scenario change would double up per world
		ScriptCallQueue queue = GetGame().GetCallqueue();
		if (queue)
		{
			queue.Remove(WatchPhase_S);
			// the one-shots too: one outliving its world would read old state against a new body
			queue.Remove(ApplyWhenHandsFree_S);
			queue.Remove(Recompute_S);
			queue.Remove(RestoreRejoinIdentity);
		}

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
			gm.GetOnPlayerDisconnected().Remove(OnPlayerDisconnected_Event_S);
		if (gm.GetOnPlayerAuditSuccess())
			gm.GetOnPlayerAuditSuccess().Remove(OnPlayerAuditSuccess_S);
	}

	//------------------------------------------------------------------------------------------------
	protected void Init(notnull array<ref SCR_BasePlayerLoadout> loadouts)
	{
		// Before LoadSetup: a cache that outlived the world would compose last session's files,
		// and the boot lint LoadSetup runs would then report on them
		RK29_KitCompose.ClearCaches();
		RK29_KitApply.ClearCaches();
		RK29_OfferCache.ClearSessionState();
		RK29_ItemNames.ClearCache();

		LoadSetup();

		foreach (int i, SCR_BasePlayerLoadout loadout : loadouts)
		{
			m_aIndexToKit.Insert("");
			if (!loadout)
				continue;
			if (RK29_CurrentKitLoadout.Cast(loadout))
				m_aCurrentKitNames.Insert(loadout.GetLoadoutName());

			SCR_FactionPlayerLoadout fl = SCR_FactionPlayerLoadout.Cast(loadout);
			if (!fl)
				continue;

			string kitName = loadout.GetLoadoutName();
			if (!kitName.StartsWith("29th"))
				continue;

			RK29_KitStruct kit = BuildKit(kitName, fl.GetFactionKey(), loadout.GetLoadoutResource());
			if (!kit)
				continue;

			m_mKits.Set(kitName, kit);
			m_aIndexToKit[i] = kitName;
		}

		// Pass 2: kits with no loadout entry of their own. A deploy-menu row is how a kit gets
		// spawned, not what makes it exist; every reader resolves through m_aIndexToKit.
		foreach (RK29_SideKit pickerKit : m_Setup.m_aKits)
		{
			if (!pickerKit || pickerKit.m_sKitName == "" || m_mKits.Contains(pickerKit.m_sKitName))
				continue;

			ResourceName body = pickerKit.BodyPrefab();
			if (body == ResourceName.Empty)
			{
				Print(string.Format("[RK29] config ERROR - kit '%1' has no loadout entry and"
					+ " no body prefab (set m_sBodyPrefab on its side config)",
					pickerKit.m_sKitName), LogLevel.ERROR);
				continue;
			}

			RK29_KitStruct standalone = BuildKit(pickerKit.m_sKitName, pickerKit.m_sSideFactionKey, body);
			if (!standalone)
				continue;

			m_mKits.Set(pickerKit.m_sKitName, standalone);
			m_aIndexToKit.Insert(pickerKit.m_sKitName);
		}

		// after both passes, because this reads the finished array
		RebuildKitIndex();

		if (Replication.IsServer())
		{
			SubscribeLifecycle_S();
			GetGame().GetCallqueue().CallLater(WatchPhase_S, PHASE_WATCH_MS, true);
		}

		RK29_KitHud.Boot();
	}

	//------------------------------------------------------------------------------------------------
	//! One catalog .conf, instantiated, or null when the file is missing or unreadable.
	protected Managed LoadCatalog(ResourceName res)
	{
		Resource loaded = Resource.Load(res);
		if (!loaded.IsValid())
			return null;

		return BaseContainerTools.CreateInstanceFromContainer(loaded.GetResource().ToBaseContainer());
	}

	//------------------------------------------------------------------------------------------------
	//! Every catalog of one kind, loaded and type-checked, with one warning per file that did not
	//! answer - a missing file and a wrong root class both leave the merge nothing to read. The
	//! array owns what it holds (array<ref Managed>); a plain one would let a fresh catalog die
	//! first.
	//! outSources, when asked for, is filled in lockstep with the returned list - an unreadable
	//! source is in neither - so a caller can name the file a bad entry came from.
	protected array<ref Managed> LoadCatalogs(array<ResourceName> sources, typename catalogType,
		string label, array<ResourceName> outSources = null)
	{
		array<ref Managed> loaded = {};
		if (!sources)
			return loaded;

		foreach (ResourceName res : sources)
		{
			Managed cat = LoadCatalog(res);
			if (!cat || !cat.IsInherited(catalogType))
			{
				Print(string.Format("[RK29] %1 config missing/unreadable: %2",
					label, res), LogLevel.WARNING);
				continue;
			}

			loaded.Insert(cat);
			if (outSources)
				outSources.Insert(res);
		}

		return loaded;
	}

	//------------------------------------------------------------------------------------------------
	protected void LoadSetup()
	{
		Resource res = Resource.Load(SETUP_CONF);
		if (res.IsValid())
			m_Setup = RK29_KitSetup.Cast(BaseContainerTools.CreateInstanceFromContainer(res.GetResource().ToBaseContainer()));

		if (!m_Setup)
		{
			Print("[RK29] RK29_KitSetup.conf missing/unreadable - customization disabled, kits still counted", LogLevel.WARNING);
			m_Setup = new RK29_KitSetup();
		}

		// every list the merge Inserts into must exist first; an unauthored array arrives null
		if (!m_Setup.m_aKits)
			m_Setup.m_aKits = {};
		if (!m_Setup.m_aItemTypes)
			m_Setup.m_aItemTypes = {};
		if (!m_Setup.m_aAliases)
			m_Setup.m_aAliases = {};
		if (!m_Setup.m_aMagazineLists)
			m_Setup.m_aMagazineLists = {};
		if (!m_Setup.m_aMagazineGroups)
			m_Setup.m_aMagazineGroups = {};
		if (!m_Setup.m_aMagazines)
			m_Setup.m_aMagazines = {};
		if (!m_Setup.m_aAmmoRows)
			m_Setup.m_aAmmoRows = {};
		if (!m_Setup.m_aChoiceGroups)
			m_Setup.m_aChoiceGroups = {};
		if (!m_Setup.m_aAttachmentSetLists)
			m_Setup.m_aAttachmentSetLists = {};
		if (!m_Setup.m_aAttachmentSets)
			m_Setup.m_aAttachmentSets = {};
		if (!m_Setup.m_aAttachments)
			m_Setup.m_aAttachments = {};
		if (!m_Setup.m_aGarments)
			m_Setup.m_aGarments = {};
		if (!m_Setup.m_aWeaponVersions)
			m_Setup.m_aWeaponVersions = {};
		if (!m_Setup.m_aAttachmentVersions)
			m_Setup.m_aAttachmentVersions = {};
		if (!m_Setup.m_aGarmentVersions)
			m_Setup.m_aGarmentVersions = {};
		if (!m_Setup.m_aWeaponDefs)
			m_Setup.m_aWeaponDefs = {};
		if (!m_Setup.m_aOverrides)
			m_Setup.m_aOverrides = {};
		if (!m_Setup.m_aTagDefs)
			m_Setup.m_aTagDefs = {};
		if (!m_Setup.m_aGearLists)
			m_Setup.m_aGearLists = {};
		if (!m_Setup.m_aAttachmentRules)
			m_Setup.m_aAttachmentRules = {};
		if (!m_Setup.m_aGearRules)
			m_Setup.m_aGearRules = {};

		MergeCatalogs();

		RK29_Log.s_bVerbose = m_Setup.m_bVerboseLogging;
		if (RK29_Log.s_bVerbose)
			Print("[RK29] verbose apply trace ENABLED - turn m_bVerboseLogging off before a live session", LogLevel.WARNING);

		// the config sweeps are for whoever can act on them - the host's log, Workbench included
		if (Replication.IsServer())
			RK29_KitLint.Run(m_Setup);
	}

	//------------------------------------------------------------------------------------------------
	//! Ten loops rather than one because Enforce cannot say "that field, of that type"
	//! generically.
	protected void MergeCatalogs()
	{
		array<ref Managed> catalogs = LoadCatalogs(m_Setup.m_aSideConfigs, RK29_SideSetup, "side");
		array<ref Managed> sides = catalogs;
		foreach (Managed sideRaw : catalogs)
		{
			RK29_SideSetup side = RK29_SideSetup.Cast(sideRaw);
			if (!side.m_aKits)
				continue;
			foreach (RK29_SideKit c : side.m_aKits)
			{
				if (!c)
					continue;
				// the flattened list loses which file a kit came from, and the second pass
				// needs both
				c.m_sSideFactionKey = side.m_sFactionKey;
				c.m_sSideBodyPrefab = side.m_sBodyPrefab;
				c.m_sSideDefaultRole = side.m_sDefaultRole;
				c.m_aSideOverrides = side.m_aOverrides;
				c.m_aSideGuns = side.m_aGuns;
				c.m_aSideClothes = side.m_aClothes;
				c.m_aSideAttachments = side.m_aAttachments;
				c.m_aSideMagazines = side.m_aMagazines;
				c.m_aSideDefaultList = side.m_aDefaultList;
				m_Setup.m_aKits.Insert(c);
			}
		}

		catalogs = LoadCatalogs(m_Setup.m_aItemTypeConfigs, RK29_ItemTypeCatalog, "item type");
		foreach (Managed typeRaw : catalogs)
		{
			RK29_ItemTypeCatalog tcat = RK29_ItemTypeCatalog.Cast(typeRaw);
			if (!tcat.m_aItemTypes)
				continue;
			foreach (RK29_ItemType type : tcat.m_aItemTypes)
			{
				if (type)
					m_Setup.m_aItemTypes.Insert(type);
			}
		}

		catalogs = LoadCatalogs(m_Setup.m_aAliasConfigs, RK29_ItemAliasCatalog, "alias");
		foreach (Managed aliasRaw : catalogs)
		{
			RK29_ItemAliasCatalog cat = RK29_ItemAliasCatalog.Cast(aliasRaw);
			if (!cat.m_aAliases)
				continue;
			foreach (RK29_ItemAlias a : cat.m_aAliases)
			{
				if (a)
					m_Setup.m_aAliases.Insert(a);
			}
		}

		catalogs = LoadCatalogs(m_Setup.m_aMagazineConfigs, RK29_MagazineCatalog, "magazine");
		foreach (Managed magRaw : catalogs)
		{
			RK29_MagazineCatalog mcat = RK29_MagazineCatalog.Cast(magRaw);
			if (mcat.m_aSharedLists)
			{
				foreach (RK29_MagazineList magazineList : mcat.m_aSharedLists)
				{
					if (magazineList)
						m_Setup.m_aMagazineLists.Insert(magazineList);
				}
			}
			if (mcat.m_aMagazineGroups)
			{
				foreach (RK29_MagazineGroup magazineGroup : mcat.m_aMagazineGroups)
				{
					if (magazineGroup)
						m_Setup.m_aMagazineGroups.Insert(magazineGroup);
				}
			}
			if (!mcat.m_aMagazines)
				continue;
			foreach (RK29_Magazine magazine : mcat.m_aMagazines)
			{
				if (magazine)
					m_Setup.m_aMagazines.Insert(magazine);
			}
		}

		catalogs = LoadCatalogs(m_Setup.m_aAmmoLoadConfigs, RK29_AmmoLoadCatalog, "ammunition amount");
		foreach (Managed loadRaw : catalogs)
		{
			RK29_AmmoLoadCatalog lcat = RK29_AmmoLoadCatalog.Cast(loadRaw);
			if (!lcat.m_aAmmoRows)
				continue;
			foreach (RK29_AmmoRow row : lcat.m_aAmmoRows)
			{
				if (row)
					m_Setup.m_aAmmoRows.Insert(row);
			}
		}

		catalogs = LoadCatalogs(m_Setup.m_aWeaponConfigs, RK29_WeaponCatalog, "weapon");
		foreach (Managed weaponRaw : catalogs)
		{
			RK29_WeaponCatalog wcat = RK29_WeaponCatalog.Cast(weaponRaw);
			if (!wcat.m_aWeapons)
				continue;
			foreach (RK29_WeaponDef def : wcat.m_aWeapons)
			{
				if (def)
					m_Setup.m_aWeaponDefs.Insert(def);
			}
		}

		array<ResourceName> choiceSources = {};
		catalogs = LoadCatalogs(m_Setup.m_aChoiceConfigs, RK29_ChoiceGroupCatalog, "choice group",
			choiceSources);
		foreach (int ci, Managed choiceRaw : catalogs)
		{
			RK29_ChoiceGroupCatalog ccat = RK29_ChoiceGroupCatalog.Cast(choiceRaw);
			if (!ccat)
				continue;
			array<RK29_ChoiceGroup> groups = {};
			ccat.Collect(groups);
			foreach (RK29_ChoiceGroup g : groups)
			{
				// a *Ref is a gear set's way of naming a shared group. In a catalog it would insert an
				// empty shell under no id at all, which FindChoiceGroup would then hand out in
				// place of a real definition
				string refId = g.RefId();
				if (refId != "")
				{
					Print(string.Format("[RK29] config ERROR - choice catalog %1 states a"
						+ " reference to '%2'; a catalog holds DEFINITIONS only, so the entry is"
						+ " skipped. Write the id in the m_aItems of the kit that wants the list",
						choiceSources[ci], refId), LogLevel.ERROR);
					continue;
				}
				m_Setup.m_aChoiceGroups.Insert(g);
			}
		}

		catalogs = LoadCatalogs(m_Setup.m_aOverrideConfigs, RK29_OverrideCatalog, "override");
		foreach (Managed overrideRaw : catalogs)
		{
			RK29_OverrideCatalog pcat = RK29_OverrideCatalog.Cast(overrideRaw);
			if (!pcat.m_aOverrides)
				continue;
			foreach (RK29_Override p : pcat.m_aOverrides)
			{
				if (p)
					m_Setup.m_aOverrides.Insert(p);
			}
		}

		catalogs = LoadCatalogs(m_Setup.m_aAttachmentConfigs, RK29_AttachmentCatalog, "attachment");
		foreach (Managed attRaw : catalogs)
		{
			RK29_AttachmentCatalog acat = RK29_AttachmentCatalog.Cast(attRaw);
			if (acat.m_aSharedLists)
			{
				foreach (RK29_AttachmentSetList setList : acat.m_aSharedLists)
				{
					if (setList)
						m_Setup.m_aAttachmentSetLists.Insert(setList);
				}
			}
			if (acat.m_aAttachmentGroups)
			{
				foreach (RK29_AttachmentSet given : acat.m_aAttachmentGroups)
				{
					if (given)
						m_Setup.m_aAttachmentSets.Insert(given);
				}
			}
			if (!acat.m_aAttachments)
				continue;
			foreach (RK29_AttachmentDef adef : acat.m_aAttachments)
			{
				if (adef)
					m_Setup.m_aAttachments.Insert(adef);
			}
		}
		FillAttachmentLists(sides);
		FillGarmentLists(sides);

		catalogs = LoadCatalogs(m_Setup.m_aGarmentConfigs, RK29_GarmentCatalog, "garment");
		foreach (Managed garmentRaw : catalogs)
		{
			RK29_GarmentCatalog gcat = RK29_GarmentCatalog.Cast(garmentRaw);
			if (!gcat.m_aGarments)
				continue;
			foreach (RK29_GarmentDef gdef : gcat.m_aGarments)
			{
				if (gdef)
					m_Setup.m_aGarments.Insert(gdef);
			}
		}

		catalogs = LoadCatalogs(m_Setup.m_aTagConfigs, RK29_TagCatalog, "tag");
		foreach (Managed tagRaw : catalogs)
		{
			RK29_TagCatalog tagCat = RK29_TagCatalog.Cast(tagRaw);
			if (!tagCat.m_aTags)
				continue;
			foreach (RK29_TagDef tagDef : tagCat.m_aTags)
			{
				if (tagDef)
					tagDef.CollectInto(m_Setup.m_aTagDefs);
			}
		}

		catalogs = LoadCatalogs(m_Setup.m_aFitRuleConfigs, RK29_FitRuleCatalog, "fit rule");
		foreach (Managed fitRaw : catalogs)
		{
			RK29_FitRuleCatalog fitCat = RK29_FitRuleCatalog.Cast(fitRaw);
			if (fitCat.m_aLists)
			{
				foreach (RK29_GearList gearList : fitCat.m_aLists)
				{
					if (gearList)
						m_Setup.m_aGearLists.Insert(gearList);
				}
			}
			if (fitCat.m_aAttachmentRules)
			{
				foreach (RK29_AttachmentRule attachmentRule : fitCat.m_aAttachmentRules)
				{
					if (attachmentRule)
						m_Setup.m_aAttachmentRules.Insert(attachmentRule);
				}
			}
			if (fitCat.m_aGearRules)
			{
				foreach (RK29_GearRule gearRule : fitCat.m_aGearRules)
				{
					if (gearRule)
						m_Setup.m_aGearRules.Insert(gearRule);
				}
			}
		}

		MergeVersions(m_Setup.m_aWeaponVersionConfigs, m_Setup.m_aWeaponVersions, "weapon version");
		MergeVersions(m_Setup.m_aAttachmentVersionConfigs, m_Setup.m_aAttachmentVersions,
			"attachment version");
		MergeVersions(m_Setup.m_aGarmentVersionConfigs, m_Setup.m_aGarmentVersions, "garment version");
		RK29_Versions.Stamp(m_Setup);
		BuildSlots();
	}

	//------------------------------------------------------------------------------------------------
	//! One row an attachment for all the sides that have it, in the order the catalog has the groups.
	protected void FillAttachmentLists(notnull array<ref Managed> sides)
	{
		map<string, ref array<string>> sidesOfGroup = new map<string, ref array<string>>();
		foreach (Managed sideRaw : sides)
		{
			RK29_SideSetup side = RK29_SideSetup.Cast(sideRaw);
			if (!side || !side.m_aAttachments)
				continue;

			array<string> groups = {};
			foreach (string id : side.m_aAttachments)
				m_Setup.SpreadAttachments(id, groups);
			foreach (string groupId : groups)
			{
				array<string> having = sidesOfGroup.Get(groupId);
				if (!having)
				{
					having = {};
					sidesOfGroup.Set(groupId, having);
				}
				if (!having.Contains(side.m_sFactionKey))
					having.Insert(side.m_sFactionKey);
			}
		}

		foreach (RK29_AttachmentSet given : m_Setup.m_aAttachmentSets)
		{
			RK29_AttachmentGroup list = RK29_AttachmentGroup.Cast(m_Setup.FindChoiceGroup(given.m_sList));
			array<string> factionKeys = sidesOfGroup.Get(given.m_sId);
			if (list && factionKeys && given.m_aAttachments)
				list.AddForSides(factionKeys, given.m_aAttachments);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void FillGarmentLists(notnull array<ref Managed> sides)
	{
		foreach (RK29_ChoiceGroup g : m_Setup.m_aChoiceGroups)
		{
			RK29_GarmentAttachmentGroup list = RK29_GarmentAttachmentGroup.Cast(g);
			if (!list)
				continue;

			foreach (Managed sideRaw : sides)
			{
				RK29_SideSetup side = RK29_SideSetup.Cast(sideRaw);
				if (side && side.m_aClothes)
					list.AddFromSide(side.m_sFactionKey, side.m_aClothes);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildSlots()
	{
		foreach (RK29_SideKit sideKit : m_Setup.m_aKits)
		{
			sideKit.BuildSpecialties();
			foreach (RK29_SideKit played : sideKit.AsPlayed())
			{
				RK29_KitComposition comp = played.Composition();
				if (comp)
					comp.BuildSlots(played);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void MergeVersions(array<ResourceName> sources, notnull array<ref RK29_VersionFamily> into,
		string label)
	{
		array<ref Managed> catalogs = LoadCatalogs(sources, RK29_VersionCatalog, label);
		foreach (Managed versionRaw : catalogs)
		{
			RK29_VersionCatalog versionCat = RK29_VersionCatalog.Cast(versionRaw);
			if (!versionCat.m_aFamilies)
				continue;

			foreach (RK29_VersionFamily family : versionCat.m_aFamilies)
			{
				if (family)
					into.Insert(family);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! What the phase reads as with no Round Timer present - the config fallback both phase
	//! questions hand the probe. False without a setup, which is the closed reading.
	protected bool NoTimerOpen()
	{
		if (!m_Setup)
			return false;
		return m_Setup.m_bNoTimerOpen;
	}

	//------------------------------------------------------------------------------------------------
	bool IsPreround()
	{
		m_Probe.EnsureProbed();
		return m_Probe.IsPreround(NoTimerOpen());
	}

	//------------------------------------------------------------------------------------------------
	bool IsBriefing()
	{
		m_Probe.EnsureProbed();
		return m_Probe.IsBriefing(NoTimerOpen());
	}

	//------------------------------------------------------------------------------------------------
	//! Seconds left in the current Round Timer phase; -1 without the timer, so the HUD
	//! countdown hides instead of guessing in config-fallback mode.
	int GetPhaseRemainingSeconds()
	{
		m_Probe.EnsureProbed();
		return m_Probe.GetRemainingSeconds();
	}

	// ==================================================================== server chokepoint

	//------------------------------------------------------------------------------------------------
	//! Single server entry for every kit request. Client input is never trusted: the picks are
	//! re-validated against the live offer on every resolve.
	void HandleKitRequest_S(int playerId, string kitName, string choices)
	{
		if (!Replication.IsServer())
			return;

		float nowMs = GetGame().GetWorld().GetWorldTime();
		RK29_KitStruct kit;
		if (RefuseRequest_S(playerId, kitName, nowMs, kit))
		{
			// a refusal holds the window too, or a rejected request can be retried unthrottled
			m_mLastRequestMs_S.Set(playerId, nowMs);
			return;
		}

		RK29_SideKit sideKit = m_Setup.FindKit(kitName);

		IEntity body = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(body);
		bool alive = character && character.GetCharacterController() && !character.GetCharacterController().IsDead();

		// the accepted half of the same stamp; a refusal stamped its own above
		m_mLastRequestMs_S.Set(playerId, nowMs);

		RK29_PlayerSelection sel = new RK29_PlayerSelection();
		sel.m_sKitName = kitName;
		sel.m_sIdentityUid = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);
		RK29_ChoicePicks.ParsePicks(choices, sel.m_aPicks);

		// the picker refuses to send a kit that leaves a pool under its floor, so a wire that says
		// otherwise is not one this server issues. Dropped rather than clamped: the player's own menu
		// has already told them which group is short, and quietly issuing something else would put
		// gear on the body that nobody chose
		string shortGroup = RK29_KitResolve.FirstUnderMinGroup(sideKit, m_Setup, sel.m_aPicks);
		if (shortGroup != "")
		{
			Print(string.Format("[RK29] kit request refused - '%1' picks leave group '%2' under its"
				+ " minimum (player %3)", kitName, shortGroup, playerId), LogLevel.WARNING);
			return;
		}

		// resolve once: the same resolved kit dresses the body and feeds the client's preview
		RK29_KitStruct edited;
		map<int, ref array<ref RK29_LoadedPick>> loadedMags;
		array<ref RK29_AttachmentOrder> orders;
		ResolveSelection(kit, sideKit, sel, edited, loadedMags, orders);

		// a living body commits when its re-dress runs, so an apply cancelled over busy hands, a
		// death or a respawn during the wait leaves the old kit as the stash too
		if (alive)
			QueueLiveApply_S(playerId, character, kit, sel, edited, orders, loadedMags);
		else
			CommitSelection_S(playerId, kit, sel);
	}

	//------------------------------------------------------------------------------------------------
	//! Make `sel` this player's kit: the stash a spawn re-dresses from, and what every screen reads.
	protected void CommitSelection_S(int playerId, notnull RK29_KitStruct kit,
		notnull RK29_PlayerSelection sel)
	{
		m_mSelections.Set(playerId, sel);

		// deploy menu shows "Current Kit" selected; spawn re-dresses from the stash
		AssignIdentity_S(playerId, IdentityKitFor(kit.m_sFactionKey, sel.m_sKitName));

		// every "preview shows the wrong thing" bug came from the client re-deriving this
		NotifyKitSaved_S(playerId, sel);

		QueueRecompute_S();
	}

	//------------------------------------------------------------------------------------------------
	//! A client's remembered kit, offered once its side is known. Served only where this server
	//! holds NOTHING for the player, or holds a selection from the other side - anything else is a
	//! reconnect's parked stash or a kit they asked for this session, and both outrank a profile
	//! file. That test is the only thing that tells a fresh session from a rejoin: the client cannot,
	//! because RK29_LocalStash.Clear() wipes its copy on every world rebuild and leaving a server is
	//! one. Everything past the guard is an ordinary request, re-validated and throttled like any
	//! other - a seed names a kit the player could have asked for by hand.
	void HandleKitSeed_S(int playerId, string kitName, string choices)
	{
		if (!Replication.IsServer())
			return;

		RK29_PlayerSelection held = m_mSelections.Get(playerId);
		if (held)
		{
			RK29_KitStruct heldKit;
			if (m_mKits)
				heldKit = m_mKits.Get(held.m_sKitName);
			Faction faction = SCR_FactionManager.SGetPlayerFaction(playerId);

			// only a positively confirmed same-side selection wins; one naming a kit this build no
			// longer has is stale, and the seed is a better answer than a dangling name
			if (heldKit && faction && heldKit.m_sFactionKey == faction.GetFactionKey())
			{
				RK29_Log.Trace(string.Format("[RK29] kit seed ignored - player %1 already has"
					+ " '%2' on this side", playerId, held.m_sKitName));
				return;
			}
		}

		HandleKitRequest_S(playerId, kitName, choices);
	}

	//------------------------------------------------------------------------------------------------
	//! True when this request is not to be served, with the reason logged. Hands back the kit it
	//! resolved on the way through; `kit` is null whenever this returns true. Nothing is written
	//! here, the throttle included - the caller stamps that past every refusal. Neither the round
	//! phase nor a vehicle seat is a refusal, nor is the optic: a sight is an attachment entry,
	//! so the offer already answered whether the gun can mount it.
	protected bool RefuseRequest_S(int playerId, string kitName, float nowMs,
		out RK29_KitStruct kit)
	{
		kit = null;

		float lastMs;
		if (m_mLastRequestMs_S.Find(playerId, lastMs) && nowMs - lastMs < REQUEST_MIN_INTERVAL_MS)
		{
			RK29_Log.Trace(string.Format("[RK29] request throttled - player %1 asked again within"
				+ " %2 ms", playerId, REQUEST_MIN_INTERVAL_MS));
			return true;
		}

		kit = m_mKits.Get(kitName);
		if (!kit)
		{
			Print(string.Format("[RK29] request rejected - unknown kit '%1' (player %2)",
				kitName, playerId), LogLevel.WARNING);
			return true;
		}

		// the picker hides the Current Kit rows, but a crafted request must not get to stash one
		if (IsCurrentKitLoadoutName(kitName))
		{
			Print(string.Format("[RK29] request rejected - '%1' is not a requestable kit"
				+ " (player %2)", kitName, playerId), LogLevel.WARNING);
			kit = null;
			return true;
		}

		Faction playerFaction = SCR_FactionManager.SGetPlayerFaction(playerId);
		if (!playerFaction || playerFaction.GetFactionKey() != kit.m_sFactionKey)
		{
			Print(string.Format("[RK29] request rejected - kit faction mismatch"
				+ " (player %1)", playerId), LogLevel.WARNING);
			kit = null;
			return true;
		}

		array<string> offered = {};
		GetOfferedKits(kit.m_sFactionKey, offered);
		if (!offered.Contains(kitName))
		{
			Print(string.Format("[RK29] request rejected - kit not on this side's list"
				+ " (player %1)", playerId), LogLevel.WARNING);
			kit = null;
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Queue the re-dress of a living body and snapshot what the client needs to be put back as
	//! found.
	protected void QueueLiveApply_S(int playerId, notnull SCR_ChimeraCharacter character,
		notnull RK29_KitStruct kit, notnull RK29_PlayerSelection sel, RK29_KitStruct edited,
		array<ref RK29_AttachmentOrder> orders,
		map<int, ref array<ref RK29_LoadedPick>> loadedMags)
	{
		// remember drawn-weapon slot + stance so the client can restore both after
		int heldSlot = -1;
		bool heldThrowable = false;
		int stance = 0;
		float dynStance = 1.0;
		bool wasDown = false;
		CharacterControllerComponent charCtrl = character.GetCharacterController();
		if (charCtrl)
		{
			stance = charCtrl.GetStance();
			dynStance = charCtrl.GetDynamicStance();
			wasDown = charCtrl.GetLifeState() == ECharacterLifeState.INCAPACITATED;
			BaseWeaponManagerComponent wm = charCtrl.GetWeaponManagerComponent();
			if (wm && wm.GetCurrentWeapon())
			{
				WeaponSlotComponent heldWs = wm.GetCurrentSlot();
				if (heldWs)
				{
					heldSlot = heldWs.GetWeaponSlotIndex();
					heldThrowable = IsThrowableSlot(heldWs);
				}
			}
		}

		// A re-kit hands out a clean loadout; preround it hands out the clean body too. Once the
		// round is live a kit change is not a free heal. Immediate: healing does not touch the
		// hands.
		bool preround = IsPreround();
		if (preround)
			RK29_KitHeal.Heal_S(character);

		// the heal just stood an incapacitated player up, so the captured stance would put them
		// back down
		if (wasDown && preround)
		{
			stance = ECharacterStance.STAND;
			dynStance = 1.0;
		}

		// hands are usually already free, so the wait normally applies on this same tick
		RK29_PendingApply pending = new RK29_PendingApply();
		pending.m_iPlayerId = playerId;
		pending.m_iGen = BumpApplyGen(playerId);
		pending.m_Selection = sel;
		pending.m_Kit = kit;
		pending.m_Edited = edited;
		pending.m_aOrders = orders;
		pending.m_mLoadedMags = loadedMags;
		pending.m_iStance = stance;
		pending.m_fDynStance = dynStance;
		pending.m_iHeldSlot = heldSlot;
		pending.m_bHeldThrowable = heldThrowable;
		pending.m_fDeadline = GetGame().GetWorld().GetWorldTime() + HANDS_SETTLE_TIMEOUT_MS;
		m_mPendingApply_S.Set(playerId, pending);
		ApplyWhenHandsFree_S(pending);
	}

	// ======================================================== kit building & the spawn path

	//------------------------------------------------------------------------------------------------
	//! Capture a body, then compose over it when the kit says how. Shared by both boot passes,
	//! so a picker-only kit is identical to a loadout one. Null = the body would not capture.
	protected RK29_KitStruct BuildKit(string kitName, string factionKey, ResourceName body)
	{
		RK29_KitStruct kit = RK29_KitCapture.Capture(kitName, factionKey, body);
		if (!kit)
			return null;

		// a kit with a composition composes from config; a kit with none (a deploy-only row) is
		// identity alone - nothing dresses from it
		RK29_SideKit sideKit = m_Setup.FindKit(kitName);
		if (!sideKit || sideKit.m_sComposition == ResourceName.Empty)
			return kit;

		RK29_KitStruct composed = RK29_KitCompose.Compose(sideKit, kit);
		if (!composed)
			return kit;

		// the base is what the choice groups lay over; m_mKits keeps a separate copy resolved to
		// its defaults, so no reader can reach in and edit the shared base
		m_mKitsBase.Set(kitName, composed);
		composed = composed.DeepCopy();

		// choice groups at their defaults, so every m_mKits reader sees what a choiceless request
		// resolves. Orders and loaded magazines are dropped: boot has no body to seat them on.
		array<ref RK29_ResolvedGroup> offer = {};
		RK29_OfferBuilder.BuildOffer(sideKit, m_Setup, null, offer);
		if (Replication.IsServer())
			RK29_LintClothes.VerifyWornStarts(sideKit, m_Setup);
		if (!offer.IsEmpty())
		{
			map<int, ref array<ref RK29_LoadedPick>> defaultLoadedMags = new map<int, ref array<ref RK29_LoadedPick>>();
			array<ref RK29_AttachmentOrder> defaultOrders;
			ResourceName defaultOptic;
			RK29_KitIssue.Apply(composed, offer, null, m_Setup, defaultLoadedMags, defaultOrders,
				defaultOptic);
		}

		return composed;
	}

	//------------------------------------------------------------------------------------------------
	//! The base body this side spawns - vanilla's BaseLoadout, dressed as a plain soldier so a
	//! dedicated server's apply delay does not show a naked one. Config strips and re-dresses it.
	ResourceName SideBody(string factionKey)
	{
		if (!m_Setup || !m_Setup.m_aKits)
			return ResourceName.Empty;
		foreach (RK29_SideKit c : m_Setup.m_aKits)
		{
			if (c && c.m_sSideFactionKey == factionKey && c.m_sSideBodyPrefab != ResourceName.Empty)
				return c.m_sSideBodyPrefab;
		}
		return ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Create and store this player's first selection from the side default; null when the side
	//! has no kits.
	protected RK29_PlayerSelection SeedDefaultSelection_S(int playerId, string factionKey)
	{
		if (factionKey == "")
			return null;

		string kitName = DefaultKit(factionKey);
		if (kitName == "" || !m_mKits.Contains(kitName))
			return null;

		// no picks: every offered group at its default, exactly what an untouched picker row
		// sends
		RK29_PlayerSelection sel = new RK29_PlayerSelection();
		sel.m_sKitName = kitName;
		sel.m_sIdentityUid = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);

		m_mSelections.Set(playerId, sel);

		// the seed is a selection change like any other, and the client has to hear about it
		NotifyKitSaved_S(playerId, sel);

		RK29_Log.Trace(string.Format("[RK29] player %1 had no kit - started on '%2'",
			playerId, kitName));
		return sel;
	}

	//------------------------------------------------------------------------------------------------
	//! The stash the spawn may actually dress from, re-seeded when it no longer fits. A selection
	//! belongs to the side it was applied on and nothing clears it when the side changes, so an
	//! unfiltered spawn was the one place the row and the body could disagree. Dropping a stale
	//! stash rather than ignoring it is what re-runs the confirmation RPC and corrects the
	//! client's copy.
	protected RK29_PlayerSelection UsableSelection_S(int playerId, string factionKey)
	{
		RK29_PlayerSelection sel = m_mSelections.Get(playerId);

		// leave a good stash alone rather than lose it to a caller that could not name a side
		if (factionKey == "")
			return sel;

		if (sel)
		{
			// EffectiveKitFor answers with the stash only when it is still offered on this side,
			// so this equality is the offered-on-this-side test
			if (EffectiveKitFor(playerId, factionKey) == sel.m_sKitName)
				return sel;

			RK29_Log.Trace(string.Format("[RK29] player %1 stash '%2' does not belong to side '%3'"
				+ " (or is no longer a kit on this side) - re-seeding",
				playerId, sel.m_sKitName, factionKey));

			m_mSelections.Remove(playerId);
		}

		return SeedDefaultSelection_S(playerId, factionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! Dress a body straight from the stash, from RK29_CurrentKitLoadout.OnLoadoutSpawned: the
	//! body arrives bare, so there is nothing to strip. True means the spawn handler leaves it
	//! alone. `outLogged` comes back true on the one refusal path that already named its reason,
	//! so the caller does not print a second, vaguer line over it.
	bool ApplyStashOnSpawn_S(int playerId, IEntity body, string factionKey, out bool outLogged)
	{
		outLogged = false;
		if (!Replication.IsServer() || !body)
			return false;

		// Seed a real selection, not just a dress, so the HUD count, the picker and the respawn
		// identity agree
		RK29_PlayerSelection sel = UsableSelection_S(playerId, factionKey);
		if (!sel)
			return false;

		RK29_KitStruct kit = m_mKits.Get(sel.m_sKitName);
		if (!kit)
			return false;

		RK29_KitStruct edited;
		map<int, ref array<ref RK29_LoadedPick>> loadedMags;
		array<ref RK29_AttachmentOrder> orders;
		ResolveSelection(kit, m_Setup.FindKit(sel.m_sKitName), sel, edited, loadedMags, orders);

		array<ResourceName> droppedItems;
		if (!RK29_KitApply.Apply_S(body, edited, droppedItems, loadedMags, orders, playerId))
		{
			// a body with no inventory to dress: nothing applied, so nothing claimed
			Print(string.Format("[RK29] spawn apply failed hard for player %1 - body left as"
				+ " spawned", playerId), LogLevel.ERROR);
			outLogged = true;
			return false;
		}
		NotifyDropped_S(playerId, droppedItems);
		LogApplied_S(playerId, sel.m_sKitName, "spawn");
		// nothing stamps the body here - ApplyTraits_S is the one owner of the stamp

		RequestSpawnDraw_S(playerId, body, edited);

		m_mSpawnApplied_S.Set(playerId, BumpApplyGen(playerId));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Ask the owner to draw the fresh body's primary at possession. not done server-side: in-hands
	//! is controller state the owning client rebuilds when it takes the body, so a server equip in
	//! the spawn pass never held on a dedicated server. Vanilla needs neither because its prefabs
	//! carry a weapon in slot 0 with DefaultWeaponIndex 0, so every machine's engine arms the body
	//! at init; our body is the side's BaseLoadout with slot 0 empty.
	protected void RequestSpawnDraw_S(int playerId, notnull IEntity body, RK29_KitStruct kit)
	{
		SCR_ChimeraCharacter spawnChar = SCR_ChimeraCharacter.Cast(body);
		if (!spawnChar)
			return;

		CharacterControllerComponent ctrl = spawnChar.GetCharacterController();
		if (!ctrl)
			return;

		IEntity primary = PrimaryWeaponOf(ctrl, kit);
		if (!primary)
			return;

		SCR_PlayerController pc = PlayerControllerOf(playerId);
		if (pc)
			pc.RK29_NotifySpawnDraw_S(RplIdOf(primary), RplIdOf(body));
	}

	//------------------------------------------------------------------------------------------------
	//! Slot 0 is the primary by kit-config convention. Same slot fallback vanilla's
	//! ApplyCharacterDataLoadoutString uses when the saved slot is gone. Gun slots only:
	//! GetWeaponsSlots lists the grenade and throwable slots too, and Character_Base declares them
	//! BEFORE the gun slots, so without the index test a kit with no gun would draw a grenade
	//! (vanilla's own restore filters the same way, SCR_PlayerArsenalLoadout: slotIdx < 3). With a
	//! kit, only the slots its guns claimed: a full pack can park an item in an empty one.
	protected IEntity PrimaryWeaponOf(CharacterControllerComponent ctrl, RK29_KitStruct kit)
	{
		BaseWeaponManagerComponent wm = ctrl.GetWeaponManagerComponent();
		if (!wm)
			return null;

		array<WeaponSlotComponent> slots = {};
		wm.GetWeaponsSlots(slots);

		IEntity weapon;
		foreach (WeaponSlotComponent slot : slots)
		{
			if (!slot || !slot.GetWeaponEntity())
				continue;
			if (slot.GetWeaponSlotIndex() >= FIRST_THROWABLE_SLOT)
				continue;
			if (kit && !kit.m_mWeapons.Contains(slot.GetWeaponSlotIndex()))
				continue;
			if (slot.GetWeaponSlotIndex() == 0)
				return slot.GetWeaponEntity();
			if (!weapon)
				weapon = slot.GetWeaponEntity();
		}

		return weapon;
	}

	//------------------------------------------------------------------------------------------------
	//! Strip a body only once its hands are free, by vanilla's rule (RK29_Hands.IsBusy) - an
	//! item change cannot be interrupted. The owner drives its own commands and the server learns of
	//! them late, so the client waits on the same rule before asking and this is the backstop: it
	//! normally passes on the first tick. Re-scheduled one frame at a time: Remove() is keyed by
	//! function, so a repeating call cancelled for one player would cancel the rest.
	//! Unconfirmed fix: adopted on vanilla's rule, aimed at the still-open launcher-swap bug.
	protected void ApplyWhenHandsFree_S(RK29_PendingApply pending)
	{
		if (!pending)
			return;

		// a newer apply or a respawn has claimed this body, and owns the pending-map entry too
		int current;
		if (!m_mApplyGen_S.Find(pending.m_iPlayerId, current) || current != pending.m_iGen)
		{
			// unless nothing newer took the entry over - a respawn retires an apply without
			// queueing one
			if (m_mPendingApply_S.Get(pending.m_iPlayerId) == pending)
				m_mPendingApply_S.Remove(pending.m_iPlayerId);
			return;
		}

		// past here we are the current pending for this player; the map entry is ours to drop
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(
			GetGame().GetPlayerManager().GetPlayerControlledEntity(pending.m_iPlayerId));
		CharacterControllerComponent ctrl;
		if (character)
			ctrl = character.GetCharacterController();
		if (!ctrl || ctrl.IsDead())
		{
			m_mPendingApply_S.Remove(pending.m_iPlayerId);
			return;
		}

		// a gadget still in the hands counts as busy: it is engine-attached where the strip
		// cannot see it, so applying over it leaves the old compass beside the one the kit brings
		bool busy = RK29_Hands.IsBusy(character) || ctrl.IsGadgetInHands()
			|| ctrl.IsWeaponADS();
		if (busy && GetGame().GetWorld().GetWorldTime() < pending.m_fDeadline)
		{
			GetGame().GetCallqueue().CallLater(ApplyWhenHandsFree_S, 0, false, pending);
			return;
		}

		m_mPendingApply_S.Remove(pending.m_iPlayerId);
		if (busy)
		{
			// the body is untouched, bar the preround heal, which ran at request time
			Print(string.Format("[RK29] kit apply cancelled - hands never came free on the server"
				+ " (player %1)", pending.m_iPlayerId), LogLevel.WARNING);
			SCR_PlayerController pc = PlayerControllerOf(pending.m_iPlayerId);
			if (pc)
				pc.RK29_NotifyApplyCancelled_S();
			return;
		}

		ApplyPending_S(pending, character);
	}

	//------------------------------------------------------------------------------------------------
	//! The re-dress itself. Everything here is ordered after the apply: the announcement must
	//! never precede the gear, and the gadget manager only learns of the radio once it is
	//! inserted.
	protected void ApplyPending_S(notnull RK29_PendingApply pending,
		notnull SCR_ChimeraCharacter character)
	{
		// a body Place refuses (no storage manager) was neither stripped nor dressed, so there is
		// nothing to announce or re-tune - but Apply_S emptied the hands before asking, so the
		// restore below still runs: the old weapon is intact and goes back into the hand. Place
		// has already logged the refusal
		array<ResourceName> droppedItems;
		bool applied = RK29_KitApply.Apply_S(character, pending.m_Edited, droppedItems,
			pending.m_mLoadedMags, pending.m_aOrders, pending.m_iPlayerId);
		if (applied)
		{
			NotifyDropped_S(pending.m_iPlayerId, droppedItems);

			// mid-round the re-kit is announced rather than refused, and only for a body that got
			// dressed; the phase is read here because that is the moment the gear changed
			if (IsPreround())
				LogApplied_S(pending.m_iPlayerId, pending.m_Kit.m_sKitName, "re-kit");
			else
			{
				LogApplied_S(pending.m_iPlayerId, pending.m_Kit.m_sKitName, "re-kit, round live");
				SCR_NotificationsComponent.SendToEveryone(ENotification.RK29_LIVE_REKIT, pending.m_iPlayerId);
			}

			// the radio the dress just spawned sits on its authored channel and vanilla re-tunes
			// nothing acquired later. The spawn path needs none of this - see RK29_GroupsManager.c
			SCR_GroupsManagerComponent groups = SCR_GroupsManagerComponent.GetInstance();
			if (groups)
				groups.RK29_TuneToGroupFrequency_S(pending.m_iPlayerId, character);
		}

		RK29_KitStruct dressed;
		if (applied)
			dressed = pending.m_Edited;

		SCR_PlayerController pc = PlayerControllerOf(pending.m_iPlayerId);
		if (pc)
			pc.RK29_NotifyRestoreState_S(pending.m_iStance, pending.m_fDynStance,
				DrawTargetAfterApply(character, pending.m_iHeldSlot, pending.m_bHeldThrowable,
					dressed),
				RplIdOf(character));

		// even when Place refused the body: the request itself was good, and a spawn dresses from it
		CommitSelection_S(pending.m_iPlayerId, pending.m_Kit, pending.m_Selection);
	}

	//------------------------------------------------------------------------------------------------
	//! What the owner draws after a live re-kit: the weapon now in the slot that was drawn, else -
	//! when the new kit seats nothing in a GUN slot that was drawn (launcher drawn, re-kit to a
	//! kit without one) - the primary, the same fallback the spawn path takes. An invalid id is
	//! what the owner answers with a deliberate unarmed state. It is reserved for a hand that held
	//! no weapon slot (-1: empty, a raised gadget) and for a held throwable the new kit does not
	//! carry: a grenade in hand reports its own slot, not -1, and putting a rifle into a hand that
	//! was holding a grenade is not a restore. Throwable-ness travels as a flag because the
	//! grenade slot and the hand-weapon slot share index 3 on Character_Base.
	protected RplId DrawTargetAfterApply(notnull SCR_ChimeraCharacter character, int heldSlot,
		bool heldThrowable, RK29_KitStruct kit)
	{
		if (heldSlot < 0)
			return RplId.Invalid();

		if (heldThrowable || !kit || kit.m_mWeapons.Contains(heldSlot))
		{
			RplId inSlot = WeaponRplIdInSlot(character, heldSlot, heldThrowable);
			if (inSlot.IsValid())
				return inSlot;
		}
		if (heldThrowable)
			return RplId.Invalid();

		CharacterControllerComponent ctrl = character.GetCharacterController();
		if (!ctrl)
			return RplId.Invalid();
		return RplIdOf(PrimaryWeaponOf(ctrl, kit));
	}

	//------------------------------------------------------------------------------------------------
	protected int BumpApplyGen(int playerId)
	{
		int gen;
		m_mApplyGen_S.Find(playerId, gen);
		gen++;
		m_mApplyGen_S.Set(playerId, gen);
		return gen;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPlayerSpawned_S(int playerId, IEntity entity)
	{
		if (!Replication.IsServer() || s_Instance != this)
			return;

		// Every spawn: a mutation queued against the previous body must not dress the new one
		BumpApplyGen(playerId);

		// "Current Kit" is the only entry that dresses from the stash, on a bare body in
		// OnLoadoutSpawned. Any other entry is a request for that loadout as authored; stock
		// spawns are never mutated, and neither is a body that never came out of the loadout at
		// all.
		bool dressedBySpawnHook = m_mSpawnApplied_S.Contains(playerId);
		m_mSpawnApplied_S.Remove(playerId);

		// A stock spawn keeps its gear as authored, but a role's qualifications are config-owned
		// and selections live in server memory only - so the first spawn of a session is a stock
		// one, and a medic would bandage at rifleman speed until they opened the picker.
		if (!dressedBySpawnHook)
		{
			// a body that arrived under the Current Kit row without this manager dressing it is
			// not a bare side body, whatever the row's capture says; stamping it would strip its
			// qualifications
			string spawnedName = CurrentLoadoutName(playerId);
			RK29_KitStruct spawnedKit;
			if (!IsCurrentKitLoadoutName(spawnedName))
				spawnedKit = m_mKits.Get(spawnedName);
			if (spawnedKit && entity)
			{
				RK29_KitApply.ApplyTraits_S(entity, spawnedKit);
				RK29_FacePaint.Apply(entity, spawnedKit.m_eFacePaint, false);
			}
		}

		QueueRecompute_S();
	}

	//------------------------------------------------------------------------------------------------
	//! This player's controller as ours, or null - the ordinary state for a player
	//! mid-disconnect.
	protected static SCR_PlayerController PlayerControllerOf(int playerId)
	{
		return SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
	}

	//------------------------------------------------------------------------------------------------
	//! Tell the client what the server settled on. Every selection change comes through here -
	//! apply, seed, rejoin - or the client's stash stays empty and its mannequin composes
	//! locally.
	protected void NotifyKitSaved_S(int playerId, notnull RK29_PlayerSelection sel)
	{
		SCR_PlayerController pc = PlayerControllerOf(playerId);
		if (pc)
			pc.RK29_NotifyKitSaved_S(sel.m_sKitName, RK29_ChoicePicks.EncodePicks(sel.m_aPicks));
	}

	//------------------------------------------------------------------------------------------------
	protected static RplId RplIdOf(IEntity entity)
	{
		if (!entity)
			return RplId.Invalid();

		RplComponent rpl = RplComponent.Cast(entity.FindComponent(RplComponent));
		if (!rpl)
			return RplId.Invalid();

		return rpl.Id();
	}

	//------------------------------------------------------------------------------------------------
	//! Network id of the weapon now in `slotIndex`, so the client waits for that entity rather
	//! than for a slot to look occupied: the previous weapon may not be reaped client-side yet,
	//! and the same prefab handed back is indistinguishable by name. `throwable` picks which of
	//! the two slots sharing an index is meant (grenade vs hand-weapon, both 3).
	protected static RplId WeaponRplIdInSlot(IEntity character, int slotIndex, bool throwable)
	{
		if (!character || slotIndex < 0)
			return RplId.Invalid();

		ChimeraCharacter chimera = ChimeraCharacter.Cast(character);
		if (!chimera)
			return RplId.Invalid();
		CharacterControllerComponent ctrl = chimera.GetCharacterController();
		if (!ctrl)
			return RplId.Invalid();
		BaseWeaponManagerComponent wm = ctrl.GetWeaponManagerComponent();
		if (!wm)
			return RplId.Invalid();

		array<WeaponSlotComponent> slots = {};
		wm.GetWeaponsSlots(slots);
		foreach (WeaponSlotComponent slot : slots)
		{
			if (!slot || slot.GetWeaponSlotIndex() != slotIndex || IsThrowableSlot(slot) != throwable)
				continue;
			IEntity weapon = slot.GetWeaponEntity();
			if (!weapon)
				break;
			RplComponent rpl = RplComponent.Cast(weapon.FindComponent(RplComponent));
			if (rpl)
				return rpl.Id();
			break;
		}
		return RplId.Invalid();
	}

	//------------------------------------------------------------------------------------------------
	//! The two vanilla grenade slot classes derive from WeaponSlotComponent directly, so both casts.
	protected static bool IsThrowableSlot(notnull WeaponSlotComponent slot)
	{
		return CharacterGrenadeSlotComponent.Cast(slot) != null
			|| GrenadeSlotComponent.Cast(slot) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! The one line each successful apply to a player's body leaves in the server log.
	protected static void LogApplied_S(int playerId, string kitName, string context)
	{
		Print(string.Format("[RK29] kit '%1' applied to %2 (player %3, %4)", kitName,
			GetGame().GetPlayerManager().GetPlayerName(playerId), playerId, context),
			LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	//! One item per line, by the user's rule for every list of gear the player is shown - the menu's
	//! overflow tip reads the same way. Same prefab dropped N times folds to "Nx Name" so the
	//! hint stays one line per item rather than one per copy.
	protected void NotifyDropped_S(int playerId, array<ResourceName> droppedItems)
	{
		if (!droppedItems || droppedItems.IsEmpty())
			return;
		SCR_PlayerController pc = PlayerControllerOf(playerId);
		if (!pc)
			return;

		map<string, int> counts = new map<string, int>();
		array<string> order = {};
		foreach (ResourceName prefab : droppedItems)
		{
			string name = RK29_ItemNames.Get(prefab);
			int seen;
			if (!counts.Find(name, seen))
				order.Insert(name);
			counts.Set(name, seen + 1);
		}

		string itemList;
		foreach (string name : order)
		{
			if (itemList != string.Empty)
				itemList += "\n";
			int n = counts.Get(name);
			if (n > 1)
				itemList += n.ToString() + "x " + name;
			else
				itemList += name;
		}
		pc.RK29_NotifyItemsDropped_S(droppedItems.Count(), itemList);
	}

	// ================================================================= resolution & preview

	//------------------------------------------------------------------------------------------------
	//! Selection -> edited struct + everything the apply pass has to hang off the guns.
	//! loadedMags is always a map, empty when nothing was chosen; each weapon slot keys a list,
	//! because an underbarrel launcher is a second chamber on the same gun. orders is the one
	//! attachment channel - optics, bayonets and Nones alike - each bound to the weapon slot of
	//! the gun whose definition owns the group; three parallel outputs could only speak about the
	//! primary, which is why a SMAW in slot 1 never got its sight. resolvedOptic is for the
	//! client preview only.
	protected void ResolveSelection(RK29_KitStruct kit, RK29_SideKit sideKit, RK29_PlayerSelection sel,
		out RK29_KitStruct edited,
		out map<int, ref array<ref RK29_LoadedPick>> loadedMags,
		out array<ref RK29_AttachmentOrder> orders,
		out ResourceName resolvedOptic = ResourceName.Empty)
	{
		orders = {};
		resolvedOptic = ResourceName.Empty;
		loadedMags = new map<int, ref array<ref RK29_LoadedPick>>();

		RK29_KitStruct base = m_mKitsBase.Get(kit.m_sKitName);
		if (!base)
			base = kit;

		// the copy is the point: the group path mutates what it is handed, and the base is shared
		edited = base.DeepCopy();

		array<ref RK29_ResolvedGroup> offer = {};
		// the claim Apply just made, asked again: the irons-only guarantee speaks per slot
		map<string, int> weaponIdSlots = new map<string, int>();
		if (sideKit)
		{
			RK29_OfferBuilder.BuildOffer(sideKit, m_Setup, sel.m_aPicks, offer);
			if (!offer.IsEmpty())
			{
				RK29_KitIssue.Apply(edited, offer, sel.m_aPicks, m_Setup, loadedMags, orders,
					resolvedOptic);

				map<string, int> groupSlots = new map<string, int>();
				RK29_WeaponClaims.BuildWeaponSlotMap(offer, sel.m_aPicks, m_Setup,
					groupSlots, weaponIdSlots);
			}
		}

		AddIronsOnlyOrders(offer, weaponIdSlots, orders);
	}

	//------------------------------------------------------------------------------------------------
	//! The irons-only guarantee, per weapon slot. A gun whose offer names no optics group for it
	//! gets an unqualified None on its own slot, stripping whatever sight its prefab spawned
	//! with, so config stays the whole truth. Coverage is per slot because ownership is: one
	//! kit-wide "somebody offers optics" bool read a launcher's group as covering the primary.
	protected void AddIronsOnlyOrders(notnull array<ref RK29_ResolvedGroup> offer,
		notnull map<string, int> weaponIdSlots, notnull array<ref RK29_AttachmentOrder> orders)
	{
		array<int> claimedSlots = {};
		for (int i = 0, n = weaponIdSlots.Count(); i < n; i++)
		{
			int claimed = weaponIdSlots.GetElement(i);
			if (!claimedSlots.Contains(claimed))
				claimedSlots.Insert(claimed);
		}
		// an offer that claimed no slot is a kit whose weapons came from its composition, and the
		// primary is still the one gun it can have an opinion about
		if (claimedSlots.IsEmpty())
			claimedSlots.Insert(0);

		array<int> coveredSlots = {};
		foreach (RK29_ResolvedGroup opticGroup : offer)
		{
			if (!opticGroup || !opticGroup.m_bIsOpticsPoint)
				continue;

			int coveredSlot;
			if (!RK29_WeaponClaims.CoveredSlotOf(opticGroup, weaponIdSlots, coveredSlot))
				continue;

			if (!coveredSlots.Contains(coveredSlot))
				coveredSlots.Insert(coveredSlot);
		}

		foreach (int weaponSlot : claimedSlots)
		{
			if (coveredSlots.Contains(weaponSlot))
				continue;

			RK29_AttachmentOrder ironsOnly = new RK29_AttachmentOrder();
			ironsOnly.m_iOwnerSlot = weaponSlot;
			orders.Insert(ironsOnly);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Client-side preview only - nothing is stored and nothing is sent; the selection it builds
	//! never reaches m_mSelections, the stash or the wire. It answers on a client with no round
	//! trip because m_mKits, m_mKitsBase and m_Setup are built on every machine at boot. The
	//! orders and loaded magazines come back out because the mannequin is dressed by the real
	//! apply pass and then weighed.
	bool RK29_ResolvePreviewKit(string kitName, array<ref RK29_ChoicePick> picks,
		out RK29_KitStruct edited, out ResourceName previewOptic,
		out array<ref RK29_AttachmentOrder> orders,
		out map<int, ref array<ref RK29_LoadedPick>> loadedMags)
	{
		edited = null;
		previewOptic = ResourceName.Empty;
		orders = null;
		loadedMags = null;

		if (!m_Setup || kitName == "")
			return false;

		RK29_KitStruct kit = m_mKits.Get(kitName);
		if (!kit)
			return false;

		// copied rather than aliased, so the resolver cannot hand the menu's live array on
		RK29_PlayerSelection sel = new RK29_PlayerSelection();
		sel.m_sKitName = kitName;
		if (picks)
		{
			foreach (RK29_ChoicePick pick : picks)
			{
				if (pick)
					sel.m_aPicks.Insert(pick);
			}
		}

		map<int, ref array<ref RK29_LoadedPick>> resolvedMags;
		array<ref RK29_AttachmentOrder> resolvedOrders;
		ResolveSelection(kit, m_Setup.FindKit(kitName), sel, edited, resolvedMags, resolvedOrders,
			previewOptic);
		orders = resolvedOrders;
		loadedMags = resolvedMags;
		return edited != null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsCurrentKitLoadoutName(string loadoutName)
	{
		if (loadoutName == "")
			return false;
		return m_aCurrentKitNames.Contains(loadoutName);
	}

	//------------------------------------------------------------------------------------------------
	protected string CurrentKitLoadoutName(string factionKey)
	{
		foreach (string name : m_aIndexToKit)
		{
			if (name == "" || !IsCurrentKitLoadoutName(name))
				continue;
			RK29_KitStruct kit = m_mKits.Get(name);
			if (kit && kit.m_sFactionKey == factionKey)
				return name;
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Assigned loadout, with "Current Kit" resolved to the stashed kit. A stash from
	//! another faction (player switched sides) never resolves.
	protected string WornKitName(int playerId)
	{
		string name = CurrentLoadoutName(playerId);
		if (!IsCurrentKitLoadoutName(name))
			return name;

		RK29_PlayerSelection sel = m_mSelections.Get(playerId);
		if (!sel)
			return "";

		RK29_KitStruct pseudo = m_mKits.Get(name);
		RK29_KitStruct stash = m_mKits.Get(sel.m_sKitName);
		if (pseudo && stash && stash.m_sFactionKey != pseudo.m_sFactionKey)
			return "";
		return sel.m_sKitName;
	}

	//------------------------------------------------------------------------------------------------
	protected int KitIndexByName(string kitName)
	{
		if (kitName == "")
			return -1;

		int idx;
		if (!m_mKitIndex.Find(kitName, idx))
			return -1;

		return idx;
	}

	//------------------------------------------------------------------------------------------------
	//! m_aIndexToKit turned around, built once Init has filled it and never again - nothing writes
	//! that array afterwards. First index wins, as the scan this replaces answered; the empty
	//! slots are loadout rows that are no kit of ours and belong in no index.
	protected void RebuildKitIndex()
	{
		m_mKitIndex.Clear();
		foreach (int idx, string name : m_aIndexToKit)
		{
			if (name == "" || m_mKitIndex.Contains(name))
				continue;

			m_mKitIndex.Set(name, idx);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The kit Current Kit would spawn for this player on this side, stash or not - a player who
	//! never opened the picker still deploys through it. Order: the stash when it is this
	//! faction's, then the side's configured default, then the side's first kit; "" only when the
	//! side has no kits. The authority answers from m_mSelections; a client has none and resolves
	//! through the default path. The id check matters because on a listen host the authority runs
	//! this same code.
	string EffectiveKitFor(int playerId, string factionKey)
	{
		string stash;
		RK29_PlayerSelection sel = m_mSelections.Get(playerId);
		if (sel)
			stash = sel.m_sKitName;

		if (stash != "")
		{
			RK29_KitStruct kit = m_mKits.Get(stash);
			if (kit && (factionKey == "" || kit.m_sFactionKey == factionKey))
			{
				array<string> stashOffered = {};
				GetOfferedKits(kit.m_sFactionKey, stashOffered);
				if (stashOffered.Contains(stash))
					return stash;
			}
		}

		// without a faction there is no side to default on, so the caller must name one
		if (factionKey == "")
			return "";

		return DefaultKit(factionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! The client-side half of the test UsableSelection_S makes on the server: a stash that
	//! outlived a side change still names a real kit, so both read sites ask this before trusting
	//! it.
	bool IsKitOffered(string kitName)
	{
		RK29_KitStruct kit = m_mKits.Get(kitName);
		if (!kit)
			return false;
		array<string> offered = {};
		GetOfferedKits(kit.m_sFactionKey, offered);
		return offered.Contains(kitName);
	}

	//------------------------------------------------------------------------------------------------
	//! The side's starting kit, falling back to its first so there is always a spawnable answer.
	protected string DefaultKit(string factionKey)
	{
		array<string> offered = {};
		GetOfferedKits(factionKey, offered);
		if (offered.IsEmpty())
			return "";

		string configured = m_Setup.DefaultKitName(factionKey);
		if (configured != "" && offered.Contains(configured))
			return configured;

		if (configured != "" && !m_aDefaultlessFactionsNoted.Contains(factionKey))
		{
			m_aDefaultlessFactionsNoted.Insert(factionKey);
			RK29_Log.Trace(string.Format("[RK29] side '%1' default kit '%2' is not a kit on this"
				+ " side - Current Kit starts on '%3' instead",
				factionKey, configured, offered[0]));
		}

		return offered[0];
	}

	// ===================================================================== player lifecycle

	//------------------------------------------------------------------------------------------------
	//! The player lifecycle, off the game mode's own invokers. Subscribed rather than forwarded,
	//! so the shared game mode need not know which manager is live. Server only, outside shadow
	//! mode.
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
			gm.GetOnPlayerDisconnected().Insert(OnPlayerDisconnected_Event_S);
		if (gm.GetOnPlayerAuditSuccess())
			gm.GetOnPlayerAuditSuccess().Insert(OnPlayerAuditSuccess_S);

		// a side change is announced nowhere the game mode's invokers reach - the one gap the
		// deleted recompute poll covered
		SCR_FactionManager fm = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		if (fm && fm.GetOnPlayerFactionChanged_S())
			fm.GetOnPlayerFactionChanged_S().Insert(OnPlayerFactionChanged_S);
	}

	//------------------------------------------------------------------------------------------------
	//! A side change moves a player between tallies, and the stash stops being usable -
	//! UsableSelection_S.
	void OnPlayerFactionChanged_S(int playerId, SCR_PlayerFactionAffiliationComponent comp,
		Faction faction)
	{
		if (s_Instance != this)
			return;

		QueueRecompute_S();
	}

	//------------------------------------------------------------------------------------------------
	//! A controlled body reaped without a death takes its player out of the alive tally.
	protected void OnPlayerDeleted_S(int playerId, IEntity player)
	{
		if (s_Instance != this)
			return;

		QueueRecompute_S();
	}

	//------------------------------------------------------------------------------------------------
	//! Player ids can be recycled - a newcomer must never inherit a stranger's stash - so the
	//! leaver's stash parks under their identity uid for reconnect (bodies persist).
	protected void OnPlayerDisconnected_Event_S(int playerId, KickCauseCode cause, int timeout)
	{
		if (!Replication.IsServer() || s_Instance != this)
			return;

		RK29_PlayerSelection sel = m_mSelections.Get(playerId);
		m_mSelections.Remove(playerId);
		// the generation is bumped, not dropped: a draw check still queued for this id compares
		// against it, and a newcomer on the same id must not count back up to it
		int retiredGen;
		if (m_mApplyGen_S.Find(playerId, retiredGen))
			m_mApplyGen_S.Set(playerId, retiredGen + 1);
		m_mPendingApply_S.Remove(playerId);
		m_mLastRequestMs_S.Remove(playerId);
		m_mSpawnApplied_S.Remove(playerId);
		// the memo holds a reference to the selection it was computed from, and ids recycle
		m_mMagnified_S.Remove(playerId);
		if (sel && sel.m_sIdentityUid != "")
			m_mParkedSelections.Set(sel.m_sIdentityUid, sel);

		QueueRecompute_S();
	}

	//------------------------------------------------------------------------------------------------
	//! A death changes the alive tally and nothing else here covers it. Guarded on the current
	//! instance because a ScriptInvoker holds the object it was given and Boot replaces
	//! s_Instance per world.
	protected void OnPlayerKilled_S(notnull SCR_InstigatorContextData instigatorContextData)
	{
		if (s_Instance != this)
			return;

		QueueRecompute_S();
	}

	//------------------------------------------------------------------------------------------------
	//! Reconnect: restore a parked stash to the (possibly new) player id. The deferred
	//! re-assignment covers rejoin-on-body, where the assignment died with the old controller.
	protected void OnPlayerAuditSuccess_S(int playerId)
	{
		if (!Replication.IsServer() || s_Instance != this)
			return;

		string uid = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);
		if (uid == "")
			return;

		RK29_PlayerSelection sel = m_mParkedSelections.Get(uid);
		if (!sel)
			return;
		m_mParkedSelections.Remove(uid);
		m_mSelections.Set(playerId, sel);

		NotifyKitSaved_S(playerId, sel);

		GetGame().GetCallqueue().CallLater(RestoreRejoinIdentity, 2000, false, playerId, uid);
	}

	//------------------------------------------------------------------------------------------------
	//! `uid` is who this deferral was scheduled for. Player ids recycle, so 2s later the id may
	//! belong to somebody else entirely - re-check before touching their loadout identity.
	protected void RestoreRejoinIdentity(int playerId, string uid)
	{
		if (SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId) != uid)
			return;

		RK29_PlayerSelection sel = m_mSelections.Get(playerId);
		if (!sel)
			return;

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId));
		if (!character || !character.GetCharacterController() || character.GetCharacterController().IsDead())
			return;

		RK29_KitStruct kit = m_mKits.Get(sel.m_sKitName);
		if (!kit)
			return;

		AssignIdentity_S(playerId, IdentityKitFor(kit.m_sFactionKey, sel.m_sKitName));
		QueueRecompute_S();
	}

	//------------------------------------------------------------------------------------------------
	//! Loadout to record the player under after an apply: normally the faction's "Current Kit"
	//! entry, which is what makes the stash survive a respawn. Without one the stock entry keeps
	//! the kit but loses the stash on death - loud, because the symptom shows up a death later.
	protected string IdentityKitFor(string factionKey, string kitName)
	{
		string identityKit = CurrentKitLoadoutName(factionKey);
		if (identityKit != "")
			return identityKit;

		Print(string.Format("[RK29] config WARNING - faction '%1' has no Current Kit loadout;"
			+ " customization will not survive respawn", factionKey), LogLevel.WARNING);
		return kitName;
	}

	//------------------------------------------------------------------------------------------------
	protected void AssignIdentity_S(int playerId, string kitName)
	{
		PlayerController pc = GetGame().GetPlayerManager().GetPlayerController(playerId);
		if (!pc)
			return;
		SCR_PlayerLoadoutComponent plc = SCR_PlayerLoadoutComponent.Cast(pc.FindComponent(SCR_PlayerLoadoutComponent));
		if (!plc)
			return;

		SCR_BasePlayerLoadout loadout = FindLoadoutByName(kitName);
		if (!loadout)
			return;

		if (plc.GetAssignedLoadout() == loadout)
			return;

		plc.RK29_AssignLoadout_S(loadout);
	}

	//------------------------------------------------------------------------------------------------
	//! A tag switch changes what every kit offers, so every count stamped before it is stale.
	void OnTagsChanged()
	{
		if (!Replication.IsServer())
			return;
		m_mMagnified_S.Clear();
		QueueRecompute_S();
	}

	// ============================================================================= counting

	//------------------------------------------------------------------------------------------------
	//! Counts are rebuilt on the edge into briefing, the one moment no player event marks, and
	//! then swept every RECOMPUTE_SWEEP_TICKS. Not every tick: a rebuild per second would cost a
	//! full offer build per living player every second. Not the edge alone either - the player
	//! events do not cover every change inside the phase, which is what the sweep is for.
	protected void WatchPhase_S()
	{
		if (!Replication.IsServer() || s_Instance != this)
			return;

		bool briefing = IsBriefing();
		if (briefing && !m_bWasBriefing_S)
		{
			m_iSweepTicks_S = 0;
			QueueRecompute_S();
		}
		else if (briefing)
		{
			m_iSweepTicks_S++;
			if (m_iSweepTicks_S >= RECOMPUTE_SWEEP_TICKS)
			{
				m_iSweepTicks_S = 0;
				// piggybacking on a rebuild an event already asked for is not a missed event
				m_bSweepRecompute_S = !m_bRecomputeQueued_S;
				QueueRecompute_S();
			}
		}
		m_bWasBriefing_S = briefing;
	}

	//------------------------------------------------------------------------------------------------
	//! One rebuild per frame however many events asked for it - see m_bRecomputeQueued_S.
	protected void QueueRecompute_S()
	{
		if (!Replication.IsServer() || m_bRecomputeQueued_S)
			return;
		m_bRecomputeQueued_S = true;
		GetGame().GetCallqueue().CallLater(Recompute_S, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Always rebuilds from scratch - never increment counters.
	protected void Recompute_S()
	{
		bool sweep = m_bSweepRecompute_S;
		// only a sweep nothing else asked for verifies, which is the same condition the corrected
		// line is blamed on: a tick that piggybacked on an event proves nothing and says nothing
		bool verify = sweep && VERIFY_MAGNIFIED_CACHE;
		m_bSweepRecompute_S = false;
		m_bRecomputeQueued_S = false;
		if (!Replication.IsServer())
			return;

		// Nobody can see these outside briefing. The event path is memo reads now, so the death
		// that most often triggers this in a live round is cheap - but the verification sweep
		// still costs a full BuildOffer per living player, and there is still nothing to show any
		// of it to. Nothing is cleared on the way out; the first pass after briefing returns
		// overwrites it.
		if (!IsBriefing())
			return;

		SCR_GameModeEditor gm = SCR_GameModeEditor.Cast(GetGame().GetGameMode());
		if (!gm)
			return;

		int n = m_aIndexToKit.Count();
		array<int> alive = {};
		array<int> magnified = {};
		for (int i = 0; i < n; i++)
		{
			alive.Insert(0);
			magnified.Insert(0);
		}

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int pid : players)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetGame().GetPlayerManager().GetPlayerControlledEntity(pid));
			if (!character || !character.GetCharacterController())
				continue;
			if (character.GetCharacterController().IsDead())
				continue; // uncon counts as alive

			int idx = KitIndexByName(WornKitName(pid));
			if (idx < 0 || idx >= n || m_aIndexToKit[idx] == "")
				continue;

			alive[idx] = alive[idx] + 1;

			// the tally counts optics, not men: one player can be carrying two magnified sights.
			// DO NOT fold the call into the add - Enforce replaces a held array read with the last
			// value of an int/enum foreach run under the call, and BuildOffer ends in face paint's
			// pattern loop: `magnified[idx] + MagnifiedFor_S(...)` read 2 on every US/UK kit. Still
			// true of the cached read - a memo HIT returns without a foreach, so folding it in
			// would be right until the first miss, which is the worst way for this to break
			int counted;
			if (verify)
				counted = VerifyMagnifiedFor_S(pid, m_aIndexToKit[idx]);
			else
				counted = MagnifiedFor_S(pid, m_aIndexToKit[idx]);
			magnified[idx] = magnified[idx] + counted;
		}

		// a sweep that changes anything found a truth change no player event announced - the line
		// is the sweep's own deletion condition, see RECOMPUTE_SWEEP_TICKS
		if (gm.RK29_SetCounts_S(alive, magnified) && sweep)
			Print("[RK29] count sweep corrected the kit tally - a change reached it with no event"
				+ " (reconnect onto a held body, a deploy-menu loadout request, or a possession)",
				LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Whose picks answer for this kit - the stash when it is this kit's, else null, which
	//! RK29_KitResolve reads as the authored defaults. The one place that is decided, so the memo
	//! stamps the very thing the count was built from and cannot disagree with it.
	protected RK29_PlayerSelection PicksOwnerFor(int playerId, string kitName)
	{
		RK29_PlayerSelection sel = m_mSelections.Get(playerId);
		if (sel && sel.m_sKitName == kitName)
			return sel;

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! This player's magnified count, from the memo wherever it cannot have moved. The stamp is
	//! the kit name and the IDENTITY of the selection the picks came from - a re-pick arrives as a
	//! new RK29_PlayerSelection, so the reference test fails on its own and no site has to
	//! remember to invalidate anything. A miss on the defaults is the per-kit cache's to answer;
	//! a miss with picks is the one case that still pays for an offer build.
	protected int MagnifiedFor_S(int playerId, string kitName)
	{
		RK29_SideKit sideKit = m_Setup.FindKit(kitName);
		if (!sideKit)
			return 0;

		RK29_PlayerSelection owner = PicksOwnerFor(playerId, kitName);

		RK29_MagnifiedMemo memo = m_mMagnified_S.Get(playerId);
		if (memo && memo.m_sKitName == kitName && memo.m_Selection == owner)
			return memo.m_iCount;

		int count;
		bool offered;
		if (HasPicks(owner))
			count = RK29_MagnifiedTally.MagnifiedCount(sideKit, m_Setup, owner.m_aPicks, offered);
		else
			count = RK29_MagnifiedTally.StandardMagnifiedCount(sideKit, m_Setup, offered);

		// answered, but never STAMPED when the kit offered nothing to count. A pick-less
		// player's stamp is a seeded selection that changes on nothing but a pick or a side swap,
		// so a kept nothing-to-count zero would outlive whatever produced it - the whole briefing
		// with VERIFY_MAGNIFIED_CACHE off, since only the sweep re-stamps a matching memo
		if (offered)
			StampMagnified_S(playerId, kitName, owner, count);

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! The sweep's reading: re-derived with both caches bypassed, any disagreement named, both
	//! layers repaired. A mismatch is a WARNING and not a trace because a cache that lies puts a
	//! wrong number on every screen in the briefing and nothing else in this mod would notice.
	protected int VerifyMagnifiedFor_S(int playerId, string kitName)
	{
		RK29_SideKit sideKit = m_Setup.FindKit(kitName);
		if (!sideKit)
			return 0;

		RK29_PlayerSelection owner = PicksOwnerFor(playerId, kitName);
		bool hasPicks = HasPicks(owner);

		// the defaults path repairs the per-kit entry itself and reports what it held; a player
		// with picks has nothing cached but their own memo
		int fresh;
		int cachedStandard = -1;
		bool offered;
		if (hasPicks)
			fresh = RK29_MagnifiedTally.MagnifiedCount(sideKit, m_Setup, owner.m_aPicks, offered);
		else
			fresh = RK29_MagnifiedTally.VerifyStandardMagnified(sideKit, m_Setup, cachedStandard, offered);

		// a build that resolved nothing proves nothing: it convicts no layer and repairs none, so
		// it reports nothing and leaves both as they stand rather than overwriting a good value
		// with a transient zero and blaming the cache for it
		if (!offered)
			return fresh;

		int cachedMemo = -1;
		RK29_MagnifiedMemo memo = m_mMagnified_S.Get(playerId);
		if (memo && memo.m_sKitName == kitName && memo.m_Selection == owner)
			cachedMemo = memo.m_iCount;

		string wrong;
		if (cachedMemo >= 0 && cachedMemo != fresh)
			wrong = "the player's memo";
		if (cachedStandard >= 0 && cachedStandard != fresh)
		{
			if (wrong != "")
				wrong += " and ";
			wrong += "the kit's defaults entry";
		}

		if (wrong != "")
		{
			string picksWire = "<defaults>";
			if (hasPicks)
				picksWire = RK29_ChoicePicks.EncodePicks(owner.m_aPicks);

			Print(string.Format("[RK29] magnified cache MISMATCH - %1 disagreed with a fresh"
				+ " build: fresh %2, memo %3, defaults entry %4 (-1 = nothing held). Player %5"
				+ " (%6), kit '%7', picks %8. The cached value has been replaced.",
				wrong, fresh, cachedMemo, cachedStandard, playerId,
				GetGame().GetPlayerManager().GetPlayerName(playerId), kitName, picksWire),
				LogLevel.WARNING);
		}

		StampMagnified_S(playerId, kitName, owner, fresh);
		return fresh;
	}

	//------------------------------------------------------------------------------------------------
	//! Stamp what the count was computed from. Overwrites in place rather than re-inserting: the
	//! map is walked by nothing and keyed by player id, so one holder per player is all it needs.
	protected void StampMagnified_S(int playerId, string kitName, RK29_PlayerSelection owner,
		int count)
	{
		RK29_MagnifiedMemo memo = m_mMagnified_S.Get(playerId);
		if (!memo)
		{
			memo = new RK29_MagnifiedMemo();
			m_mMagnified_S.Set(playerId, memo);
		}

		memo.m_Selection = owner;
		memo.m_sKitName = kitName;
		memo.m_iCount = count;
	}

	//------------------------------------------------------------------------------------------------
	//! An empty pick list is the defaults, not a different answer - a seeded selection carries no
	//! picks at all - so both read the per-kit cache.
	protected static bool HasPicks(RK29_PlayerSelection sel)
	{
		return sel && sel.m_aPicks && !sel.m_aPicks.IsEmpty();
	}

	// =========================================================================== body stamp

	//------------------------------------------------------------------------------------------------
	//! The kit index for a name, for the apply pass to put on the body. -1 when the manager is
	//! not up or the name is not a kit, which is exactly the value that means "nothing stamped".
	static int KitIndexOf(string kitName)
	{
		RK29_KitManager mgr = GetInstance();
		if (!mgr)
			return -1;
		return mgr.KitIndexByName(kitName);
	}

	//------------------------------------------------------------------------------------------------
	//! Stamp one body from the kit index it carries. The client path: a machine that is not the
	//! server cannot work out what anyone is wearing, so the body tells it. Takes the component,
	//! not the entity.
	void StampEditableByIndex(SCR_EditableEntityComponent editable, int kitIndex)
	{
		if (!editable || kitIndex < 0 || kitIndex >= m_aIndexToKit.Count())
			return;

		RK29_KitStruct kit = m_mKits.Get(m_aIndexToKit[kitIndex]);
		if (kit)
			StampBody(editable, kit);
	}

	//------------------------------------------------------------------------------------------------
	//! The manager-owned identity for one kit, shared by every body wearing it because consumers
	//! cache the reference: a body that swaps kit is re-pointed rather than having its own
	//! mutated.
	RK29_KitUIInfo KitInfo(notnull RK29_KitStruct kit)
	{
		RK29_KitUIInfo info = m_mKitInfos.Get(kit.m_sKitName);
		if (info)
			return info;

		info = RK29_KitUIInfo.RK29_Create(kit);
		m_mKitInfos.Set(kit.m_sKitName, info);
		return info;
	}

	//------------------------------------------------------------------------------------------------
	protected void StampBody(SCR_EditableEntityComponent editable, notnull RK29_KitStruct kit)
	{
		if (!editable)
			return;

		RK29_KitUIInfo ours = KitInfo(kit);

		// an unstamped body answers with the prefab's own info, so the first stamp always lands
		if (RK29_KitUIInfo.Cast(editable.GetInfo()) == ours)
			return;

		editable.SetInfoInstance(ours);
	}

	//------------------------------------------------------------------------------------------------
	//! Kits a side may take: every one in its roster, in loadout order. The one chokepoint the
	//! request check, the deploy row, the default kit and the picker all read. Ordered through
	//! m_aIndexToKit so the "first kit" fallback matches on every machine. A kit in no
	//! roster is deploy-only: in m_mKits for the counts and the stamp, out of the picker, and
	//! refused if requested.
	int GetOfferedKits(string factionKey, notnull array<string> outKitNames)
	{
		outKitNames.Clear();
		foreach (string kitName : m_aIndexToKit)
		{
			RK29_KitStruct kit = m_mKits.Get(kitName);
			if (!kit || kit.m_sFactionKey != factionKey)
				continue;
			if (!m_Setup || !m_Setup.FindKit(kitName))
				continue;
			outKitNames.Insert(kitName);
		}
		return outKitNames.Count();
	}

	// ====================================================================== loadout lookups

	//------------------------------------------------------------------------------------------------
	//! Through our own null-safe lookup, not vanilla's GetLoadoutByName - see GM29_KitLoadouts.c.
	protected SCR_BasePlayerLoadout FindLoadoutByName(string kitName)
	{
		SCR_LoadoutManager lm = GetGame().GetLoadoutManager();
		if (!lm)
			return null;
		return lm.RK29_FindLoadoutByName(kitName);
	}

	//------------------------------------------------------------------------------------------------
	protected string CurrentLoadoutName(int playerId)
	{
		SCR_LoadoutManager lm = GetGame().GetLoadoutManager();
		if (!lm)
			return "";
		SCR_BasePlayerLoadout loadout = lm.GetPlayerLoadout(playerId);
		if (!loadout)
			return "";
		return loadout.GetLoadoutName();
	}
}
