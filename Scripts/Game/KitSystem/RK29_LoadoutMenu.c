//------------------------------------------------------------------------------------------------
//! The loadout menu: the faction's kits, the chosen kit's resolved groups as tiles, and the
//! open tile's entries. Every pick is local until Apply; the server re-validates its own offer.
//! ESC arrives through the shared dialog but this menu answers first - see RetreatFromDetail. Row
//! text that outgrows its cell side-scrolls, authored in the row layouts (clip +
//! SCR_AutomaticScrollComponent over SizeToContent), which have no comment syntax of their own.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
class RK29_LoadoutMenu
{
	protected static const ResourceName DIALOGS_CONF = "{AB29C0FFEEB21070}Configs/UI/RK29_Dialogs.conf";

	//! Opacity multiplies the vanilla dialog widgets' authored alphas, so this thins the panel and
	//! the dim without touching the shared layout. The earlier 0.85/0.6 let the world fight the text.
	protected static const float DIALOG_PANEL_OPACITY = 0.95;
	protected static const float DIALOG_DIM_OPACITY = 0.9;

	//! How much wider than vanilla's Big dialog this menu opens. Applied to what the layout actually
	//! authors - ConfigurableDialog_Big.layout's "SizeBase" SizeLayout, read back through
	//! SizeLayoutWidget.GetWidthOverride() - so a vanilla resize of the Big dialog is only scaled.
	protected static const float DIALOG_WIDTH_SCALE = 1.15;

	//! Fallback for a read that answers nothing - a zero width would scale to zero.
	protected static const float DIALOG_BIG_WIDTH = 1284.0;

	//! The vanilla SizeLayout carrying the dialog's width; unique in this hierarchy.
	protected static const string DIALOG_SIZE_WIDGET = "SizeBase";

	//! Layout units kept free of the screen edges when the widened dialog would not fit - a 4:3
	//! screen is 1440 units wide against the 1476 the scale asks for. The detail column is the
	//! only fill-sized band, so it is what gives.
	protected static const float DIALOG_SCREEN_MARGIN = 40.0;
	//! The heading over a refused Apply; the lines under it name what to fix, at most this many
	//! before the rest are counted off - see TrimReasons.
	protected static const string APPLY_ERROR_TITLE = "Can't apply kit";
	protected static const int APPLY_ERROR_MAX_LINES = 8;
	protected static const int NOTIFY_HOLD_SECONDS = 3;
	protected static const int WATCH_MS = 500;

	//! World time (ms) gate: PopupMsg queues, so a hammered open key would bank a popup per press.
	protected static float s_fNextNotifyTime;

	//! The body (or no body) the menu was opened over; a change of body closes the menu.
	protected IEntity m_BodyAtOpen;

	//! Set by the first teardown: the engine-close path and the dialog's own close callback can both
	//! arrive for one closing, and the second must find nothing left to do.
	protected bool m_bTornDown;
	protected static ref RK29_LoadoutMenu s_Instance;

	protected SCR_ConfigurableDialogUi m_Dialog;
	protected Widget m_wRoot;

	//! The refusal band along the bottom of the content, raised only by RefuseApply and taken down
	//! by the next rebuild. Held rather than looked up per press: it belongs to no column, so no
	//! panel owns it.
	protected Widget m_wApplyError;

	//! Built here rather than on first open, so every call into them is safe before the dialog exists
	//! and after it has gone; each is handed the root on open and torn down on close.
	protected ref RK29_HoverTip m_HoverTip = new RK29_HoverTip();
	protected ref RK29_MannequinView m_Mannequin = new RK29_MannequinView();

	protected ref RK29_MenuKitColumn m_Kits = new RK29_MenuKitColumn();
	protected ref RK29_MenuTileColumn m_Tiles = new RK29_MenuTileColumn();
	protected ref RK29_MenuDetailPanel m_Detail = new RK29_MenuDetailPanel();
	protected ref RK29_MenuInfoBand m_Info = new RK29_MenuInfoBand();

	protected ref RK29_KitEdit m_Edit = new RK29_KitEdit();

	//! Whether Open() got all the way through. A half-built menu is still Closed by Toggle, so every
	//! close-side step is gated on this.
	protected bool m_bOpened;

	//------------------------------------------------------------------------------------------------
	//! Remove-then-Insert so repeat calls and scenario changes never stack duplicate listeners.
	static void RegisterListeners()
	{
		InputManager im = GetGame().GetInputManager();
		if (!im)
			return;

		im.RemoveActionListener("RK29_ToggleKitMenu", EActionTrigger.DOWN, OnToggleStatic);
		im.AddActionListener("RK29_ToggleKitMenu", EActionTrigger.DOWN, OnToggleStatic);
	}

	//------------------------------------------------------------------------------------------------
	//! Whether the menu may open right now, and the player told why not. Alive: a faction and nothing
	//! more - a live re-kit is legal at any point in the round. Dead: the deploy menu must be open,
	//! and that refusal is silent because it also covers the gap between dying and the menu
	//! appearing. Preloading is refused too: the body is moments away.
	protected static bool OpenRefused()
	{
		if (IsLocalAlive())
		{
			PlayerController pc = GetGame().GetPlayerController();
			if (!pc || !SCR_FactionManager.SGetPlayerFaction(pc.GetPlayerId()))
			{
				RK29_Log.Trace("[RK29] kit menu refused - no faction yet");
				NotifyDisabled("you have not joined a faction yet");
				return true;
			}
			return false;
		}

		if (!IsDeployMenuOpen())
		{
			RK29_Log.Trace("[RK29] kit menu refused - dead and not in the deploy menu");
			return true;
		}
		if (IsLocalPreloading())
		{
			RK29_Log.Trace("[RK29] kit menu refused - spawn preloading");
			NotifyDisabled("you are spawning in");
			return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The popup and not the notification log: that feed is keyed on ENotification values whose text
	//! lives in the notifications conf and only arrives by RPC, while this refusal is client-side.
	protected static void NotifyDisabled(string reason)
	{
		float now = GetGame().GetWorld().GetWorldTime();
		if (now < s_fNextNotifyTime)
			return;
		s_fNextNotifyTime = now + NOTIFY_HOLD_SECONDS * 1000;

		SCR_PopUpNotification popup = SCR_PopUpNotification.GetInstance();
		if (popup)
			popup.PopupMsg("Kit Menu currently disabled", NOTIFY_HOLD_SECONDS, "Reason: " + reason);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsLocalAlive()
	{
		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return false;
		SCR_ChimeraCharacter body = SCR_ChimeraCharacter.Cast(pc.GetControlledEntity());
		if (!body)
			return false;
		CharacterControllerComponent ctrl = body.GetCharacterController();
		return ctrl && !ctrl.IsDead();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsDeployMenuOpen()
	{
		MenuManager mm = GetGame().GetMenuManager();
		return mm && mm.FindMenuByPreset(ChimeraMenuPreset.RespawnSuperMenu) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! True between pressing Deploy and the world finishing streaming in. Best-effort: a game mode
	//! registers one request component per spawn type and we read the first - the watcher covers it.
	protected static bool IsLocalPreloading()
	{
		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return false;
		SCR_SpawnRequestComponent req = SCR_SpawnRequestComponent.Cast(pc.FindComponent(SCR_SpawnRequestComponent));
		return req && req.IsPreloading();
	}

	//------------------------------------------------------------------------------------------------
	//! Re-checked while open: a changed body, a changed side, or dead with no deploy menu, closes the
	//! menu. The round phase never does - a live re-kit is legal at any point, and a dead pick stashes
	//! for the next body. The side check matters because a GM reassignment neither despawns the body
	//! nor closes the deploy menu, and the kits here were resolved for the side at open: a Confirm
	//! after the change is refused server-side without any feedback to the player.
	protected void WatchRound()
	{
		if (!m_Dialog)
			return;

		PlayerController pc = GetGame().GetPlayerController();
		if (pc && pc.GetControlledEntity() != m_BodyAtOpen)
		{
			RK29_Log.Trace("[RK29] kit menu closed - body changed");
			Close();
			return;
		}
		Faction faction;
		if (pc)
			faction = SCR_FactionManager.SGetPlayerFaction(pc.GetPlayerId());
		if (!faction || faction.GetFactionKey() != m_Edit.FactionKey())
		{
			RK29_Log.Trace("[RK29] kit menu closed - side changed");
			Close();
			return;
		}
		if (!IsLocalAlive() && !IsDeployMenuOpen())
		{
			RK29_Log.Trace("[RK29] kit menu closed - no live body and no deploy menu");
			Close();
			return;
		}

		GetGame().GetCallqueue().CallLater(WatchRound, WATCH_MS, false);
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnToggleStatic()
	{
		Toggle();
	}

	//------------------------------------------------------------------------------------------------
	//! Forget which kit the menu last opened on - a static outlives the world.
	static void ForgetSession()
	{
		// A menu open when the world went away: its widgets and body died with the world, but the
		// instance, its round watch and the mannequin pump are queued on the game's call queue, which
		// outlives it. Abandoned, never closed - there is nothing left to close.
		if (s_Instance)
		{
			s_Instance.AbandonWithWorld();
			s_Instance = null;
		}

		RK29_KitEdit.ForgetSession();
		// the popup rate limit is world time, which restarts with the world
		s_fNextNotifyTime = 0;
		RK29_AmmoGlyphs.ClearCaches();
	}

	//------------------------------------------------------------------------------------------------
	static void Toggle()
	{
		if (s_Instance)
		{
			s_Instance.Close();
			return;
		}

		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (!mgr || !mgr.Setup())
		{
			Print("[RK29] loadout menu: not booted", LogLevel.WARNING);
			return;
		}

		if (OpenRefused())
			return;

		// A failed open is still Closed: a dialog may already be standing when the failure is found. What
		// that close must not do is the work of a real close - see m_bOpened and OnDialogClosed.
		RK29_LoadoutMenu menu = new RK29_LoadoutMenu();
		if (menu.Open(mgr))
			s_Instance = menu;
		else
			menu.Close();
	}

	//------------------------------------------------------------------------------------------------
	//! Answers false for any step that could not be completed, and Toggle then Closes the half-built
	//! menu. Nothing here undoes its own work: the close is the one teardown path, and m_bOpened is
	//! what tells it how far this got.
	protected bool Open(notnull RK29_KitManager mgr)
	{
		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return false;

		Faction faction = SCR_FactionManager.SGetPlayerFaction(pc.GetPlayerId());
		if (!faction)
		{
			Print("[RK29] loadout menu: no faction yet - join a side first", LogLevel.WARNING);
			return false;
		}

		string side = faction.GetFactionKey();
		if (!m_Edit.Open(mgr.Kits(), side))
		{
			Print(string.Format("[RK29] loadout menu: no kit found for faction %1", side), LogLevel.WARNING);
			return false;
		}

		if (!CreateDialog())
			return false;

		StyleDialog();
		BindWidgets();

		RefreshAll(true);

		RK29_Log.Trace(string.Format("[RK29] loadout menu: %1 kit(s) for faction %2",
			m_Edit.Kits().Count(), side));

		m_BodyAtOpen = pc.GetControlledEntity();

		// removed before it is armed: a second Open would otherwise leave two watches running, each
		// closing the menu the other is still watching
		GetGame().GetCallqueue().Remove(WatchRound);
		GetGame().GetCallqueue().CallLater(WatchRound, WATCH_MS, false);

		m_bOpened = true;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Hosts the menu in the shared dialog preset, which provides the action context, the cursor and
	//! ESC. The dialog object is ours so ESC can be caught before it closes - see RK29_LoadoutDialog.
	//! CreateByPreset adopts a provided object only where the base layout authors no dialog handler,
	//! which ConfigurableDialog.layout does not. Both inserts come back in ReleaseBookkeeping.
	protected bool CreateDialog()
	{
		RK29_LoadoutDialog loadoutDialog = new RK29_LoadoutDialog();
		loadoutDialog.m_Menu = this;

		m_Dialog = SCR_ConfigurableDialogUi.CreateFromPreset(DIALOGS_CONF, "loadout", loadoutDialog);
		if (!m_Dialog)
		{
			Print("[RK29] loadout menu: dialog preset failed to open", LogLevel.WARNING);
			return false;
		}

		m_Dialog.m_OnClose.Insert(OnDialogClosed);
		m_Dialog.m_OnConfirm.Insert(OnConfirmDialog);

		m_wRoot = m_Dialog.GetRootWidget();
		return m_wRoot != null;
	}

	//------------------------------------------------------------------------------------------------
	//! What this menu asks of the shared dialog preset, from script only - nothing here may be
	//! written into the layout, which every other dialog in the game also uses.
	//!
	//! The four bands are sized in RK29_LoadoutMenu.layout and not here, so read them there before
	//! changing anything below:
	//!  - ColKits  WidthOverride 240 - a kit name beside its icon, and nothing longer.
	//!  - ColTiles    WidthOverride 311 - a 64-tall TileRow: render, name, spare-magazine count.
	//!  - ColInfo     WidthOverride 230 - weight, traits and a preset name.
	//!  - ColDetail   no width at all - the one fill band, which is therefore what gives when
	//!    WidenDialog runs out of screen (see DIALOG_SCREEN_MARGIN).
	//!  - all four   HeightOverride 720 - what fits between the title row and the button row of the
	//!    Big dialog's fixed 951 (ConfigurableDialog_Big.layout Min/MaxDesiredHeight).
	protected void StyleDialog()
	{
		// The dialog drops our content into a centred slot, leaving dead bands above and below the
		// columns. ContentLayoutContainer is a Fill slot running from under the title to the button row,
		// so stretching it hands the columns that whole run instead of a centred band inside it
		// (CreateByPreset does the horizontal setter of the same slot class on this very widget).
		Widget content = RK29_WidgetUtil.Require(m_wRoot, "RK29_LoadoutMenu");
		if (content)
			AlignableSlot.SetVerticalAlign(content, LayoutVerticalAlign.Stretch);

		// thin the dialog's own paint so the world stays present behind the menu. "Background" is the
		// panel behind the columns and "OuterBackgroundOverlay" the screen dim - vanilla names, unique
		// here
		Widget dialogPanel = m_wRoot.FindAnyWidget("Background");
		if (dialogPanel)
			dialogPanel.SetOpacity(DIALOG_PANEL_OPACITY);

		Widget outerDim = m_wRoot.FindAnyWidget("OuterBackgroundOverlay");
		if (outerDim)
			outerDim.SetOpacity(DIALOG_DIM_OPACITY);

		WidenDialog();
	}

	//------------------------------------------------------------------------------------------------
	//! Each column is required rather than merely looked up: a column that is not there is a band
	//! that silently never fills, and the warning is what names which one. The panels are handed
	//! theirs and own them from here.
	protected void BindWidgets()
	{
		Widget colKits = RK29_WidgetUtil.Require(m_wRoot, "ColKits");
		Widget colTiles = RK29_WidgetUtil.Require(m_wRoot, "ColTiles");
		Widget colDetail = RK29_WidgetUtil.Require(m_wRoot, "ColDetail");
		Widget colInfo = RK29_WidgetUtil.Require(m_wRoot, "ColInfo");
		ScrollLayoutWidget detailScroll = ScrollLayoutWidget.Cast(
			RK29_WidgetUtil.Require(m_wRoot, "DetailScroll"));
		TextWidget detailTitle = TextWidget.Cast(RK29_WidgetUtil.Require(m_wRoot, "DetailTitle"));
		Widget detailTitleBand = RK29_WidgetUtil.Require(m_wRoot, "DetailTitleSize");
		m_wApplyError = RK29_WidgetUtil.Require(m_wRoot, "ApplyError");

		m_Kits.Init(this, colKits);
		m_Tiles.Init(this, colTiles);
		m_Detail.Init(this, colDetail, detailScroll, detailTitle, detailTitleBand);
		m_Info.Init(this, colInfo);

		// all three find their own widgets off the root handed to them here, and all three are given
		// back
		m_HoverTip.Bind(m_wRoot);
		m_Mannequin.Init(m_wRoot);
	}

	//------------------------------------------------------------------------------------------------
	//! Opens the shared Big dialog wider than vanilla authors it, from script only. The authored
	//! width is read and multiplied: GetWidthOverride() is a plain accessor for what the layout set
	//! at creation, not a laid-out result, so it is honest in the frame the dialog is built in. The
	//! widget is created fresh by CreateByPreset on every opening, so this cannot compound.
	protected void WidenDialog()
	{
		Widget sizeBase = m_wRoot.FindAnyWidget(DIALOG_SIZE_WIDGET);
		SizeLayoutWidget dialogSize = SizeLayoutWidget.Cast(sizeBase);
		if (!dialogSize)
			return;

		float authored = dialogSize.GetWidthOverride();
		if (authored <= 0)
			authored = DIALOG_BIG_WIDTH;

		float width = authored * DIALOG_WIDTH_SCALE;
		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (ws)
		{
			float available = ws.DPIUnscale(ws.GetWidth()) - DIALOG_SCREEN_MARGIN;
			if (available > 0 && width > available)
				width = available;
		}
		dialogSize.SetWidthOverride(width);
	}

	//------------------------------------------------------------------------------------------------
	void Close()
	{
		if (m_Dialog)
		{
			// the close callback runs the cleanup
			m_Dialog.Close();
			return;
		}
		OnDialogClosed();
	}

	//------------------------------------------------------------------------------------------------
	//! The dialog went away without telling us - see RK29_LoadoutDialog.OnMenuClose. Same teardown,
	//! once: the ordinary close arrives through m_OnClose a moment later and must find nothing to do.
	void OnDialogClosedByEngine()
	{
		if (m_Dialog)
			OnDialogClosed();
	}

	//------------------------------------------------------------------------------------------------
	//! What both teardown paths let go of, in one place: the queued calls this object owns, which
	//! outlive the world; every stamped row's handler and the books indexing those rows, which the
	//! three panels give back themselves; and every handle into the dialog's tree, the two invoker
	//! listeners included - the dialog is held by the menu manager, so a listener left on it keeps
	//! this whole object alive. not here, because the paths disagree: parking the picks, and tearing
	//! the mannequin's body out of the world.
	protected void ReleaseBookkeeping()
	{
		GetGame().GetCallqueue().Remove(WatchRound);
		GetGame().GetCallqueue().Remove(AfterPickChangedDeferred);

		// dropped before the root it was found through - a stale owner would outlive the row it names
		m_HoverTip.Teardown();

		// each column's own handlers, books and widget handles, the queued call one of them owns
		// included
		m_Kits.Release();
		m_Tiles.Release();
		m_Detail.Release();
		m_Info.Release();

		m_Edit.Release();

		if (m_Dialog)
		{
			m_Dialog.m_OnClose.Remove(OnDialogClosed);
			m_Dialog.m_OnConfirm.Remove(OnConfirmDialog);
		}

		m_Dialog = null;
		m_wRoot = null;
		m_wApplyError = null;
	}

	//------------------------------------------------------------------------------------------------
	//! ForgetSession's path for a menu whose world is gone: marked torn down so a late engine close
	//! is a no-op, nothing saved, and the mannequin abandoned - the body it would delete died with
	//! the world.
	void AbandonWithWorld()
	{
		if (m_bTornDown)
			return;
		m_bTornDown = true;

		m_Mannequin.AbandonWithWorld();
		ReleaseBookkeeping();
	}

	//------------------------------------------------------------------------------------------------
	//! The ordinary close, inside a living world. Both halves that are not ReleaseBookkeeping's are
	//! gated on the menu having actually opened: a failed Open is Closed too (see Toggle) and must
	//! not park an empty pick set over the player's real edits, nor tear down subsystems never handed
	//! a root.
	//! The dialog's m_OnClose invokes with the dialog; the two direct callers pass nothing.
	protected void OnDialogClosed(SCR_ConfigurableDialogUi dialog = null)
	{
		if (m_bTornDown)
			return;
		m_bTornDown = true;

		if (m_bOpened)
		{
			m_Edit.Save();

			// the pump off the call queue, the camera handler off the workspace, the body out of the world,
			// in that order and for the reasons stated there
			m_Mannequin.Teardown();
		}

		ReleaseBookkeeping();

		if (s_Instance == this)
			s_Instance = null;
	}

	RK29_KitEdit Edit()
	{
		return m_Edit;
	}

	//------------------------------------------------------------------------------------------------
	RK29_HoverTip HoverTip()
	{
		return m_HoverTip;
	}

	//------------------------------------------------------------------------------------------------
	RK29_MannequinView Mannequin()
	{
		return m_Mannequin;
	}

	//------------------------------------------------------------------------------------------------
	Widget Root()
	{
		return m_wRoot;
	}

	//------------------------------------------------------------------------------------------------
	bool IsTornDown()
	{
		return m_bTornDown;
	}

	//------------------------------------------------------------------------------------------------
	RK29_MenuDetailPanel Detail()
	{
		return m_Detail;
	}

	//------------------------------------------------------------------------------------------------
	RK29_MenuInfoBand Info()
	{
		return m_Info;
	}

	//------------------------------------------------------------------------------------------------
	//! The whole rebuild, in the one order all three flows that move the offer need. The order is
	//! load-bearing: the tiles picture the body's guns and the weight row weighs the body itself, so
	//! the body must carry the new kit before either is stamped. one resolve feeds all three, and the
	//! dress is the real placement pass, cargo and all (~14 ms), because a dressed-only body cannot
	//! be weighed. A pick never moves the kit column, but always the weight half.
	//! Not every rebuild comes through here: a path that moves no pick may call BuildTiles and
	//! BuildDetail alone - RetreatFromDetail, OnTileClicked and OnModeClicked all do.
	void RefreshAll(bool rebuildKitColumn)
	{
		// whatever the last press was refused for, the picks have moved since - the band is raised
		// again by the next press if it is still true, and a stale refusal must not outlive the state
		// it was about
		HideApplyError();

		m_Edit.Refresh();

		// the panel itself can have gone away with what moved the offer - a weapon swap takes that
		// weapon's own groups with it - and then both of its folds go too
		if (m_Detail.OpenGroup() != "" && !m_Edit.Group(m_Detail.OpenGroup()))
			m_Detail.ClearFold();

		// a weapon pick keeps its own group selected - only the owned set behind it swaps - but a
		// override can still take the group itself away
		if (m_Detail.SelectedWeaponGroup() != "" && !m_Edit.Group(m_Detail.SelectedWeaponGroup()))
			m_Detail.SetSelectedWeaponGroup("");

		DressMannequin();

		if (rebuildKitColumn)
			m_Kits.Build();

		m_Tiles.BuildTiles();
		m_Detail.BuildDetail();
		m_Info.BuildInfoPanel();
	}

	//------------------------------------------------------------------------------------------------
	void AfterPickChanged()
	{
		RefreshAll(false);
	}

	//------------------------------------------------------------------------------------------------
	void OnKitChanged()
	{
		m_Detail.ClearFold();
		m_Detail.SetSelectedWeaponGroup("");
		RefreshAll(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Next frame, for a count typed into a box: the rebuild frees the box.
	void QueuePickChanged()
	{
		GetGame().GetCallqueue().CallLater(AfterPickChangedDeferred, 0, false);
	}
	//------------------------------------------------------------------------------------------------
	//! Before the tiles, which picture the guns on this body, and the info band, which weighs it. A body
	//! that could not be dressed is taken away, not left in the last kit.
	protected void DressMannequin()
	{
		RK29_Kit kit = m_Edit.Kit();
		RK29_ResolvedKit resolved = m_Edit.Resolved();
		if (!kit || !resolved)
		{
			m_Mannequin.ClearMannequin();
			return;
		}

		m_Mannequin.DressLoaded(kit.m_SideKit.m_Side.m_sBodyPrefab, resolved, "mannequin '" + kit.m_sName + "'");
	}

	//------------------------------------------------------------------------------------------------
	//! ESC while something is open goes back one step instead of closing: the detail band returns to
	//! the mannequin, and the folds that belonged to the panel go with it. Only an ESC pressed from
	//! the mannequin state closes the dialog, which is what the second press does. Answers whether it
	//! actually retreated - true swallows the press, false lets vanilla close; called by
	//! RK29_LoadoutDialog. No pick moves and no offer is re-resolved.
	bool RetreatFromDetail()
	{
		// a saved kit's menu lies over the band and must not cost the open panel as well
		if (m_Info.SavedKits().TookBack())
			return true;

		if (m_Detail.OpenGroup() == "")
			return false;

		m_Detail.ClearFold();

		m_Tiles.BuildTiles();
		m_Detail.BuildDetail();
		return true;
	}

	protected void AfterPickChangedDeferred()
	{
		if (m_bTornDown)
			return;
		AfterPickChanged();
	}

	//============================================================================================
	// Apply
	//============================================================================================
	//------------------------------------------------------------------------------------------------
	//! Whether this Apply press must be turned away, and the whole refusal if so: the band naming
	//! every reason and the refusal sound - the confirm button's own click is muted in
	//! RK29_LoadoutDialog.OnMenuOpen so this is the only sound the press makes. Called from
	//! RK29_LoadoutDialog.OnConfirm, BEFORE the dialog's own confirm runs - vanilla's OnConfirm
	//! closes the menu, so a refusal that returned afterwards would be a message on a closing screen.
	//!
	//! Every refusal is client-side, and only the floor is re-read by the server: what does not fit
	//! can only be answered by dressing a body, which the menu has already done for its preview and
	//! the server would have to do a second time to ask the same question.
	bool RefuseApply()
	{
		// a count typed into a row commits on focus loss and rebuilds a frame later - the very press
		// that takes the focus away - so the queued rebuild is pulled forward rather than judged
		// against the answers of the rebuild before it
		GetGame().GetCallqueue().Remove(AfterPickChangedDeferred);
		RefreshAll(false);

		array<string> reasons = {};
		if (!ApplyBlockers(reasons))
			return false;

		ShowApplyError(reasons);
		SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.ACTION_FAILED);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Every reason this kit cannot be issued, one line each, in the order a player would fix them:
	//! the pools that are short first - they are answered in the picker - then what the body could
	//! not carry. One item per line either way; a comma-joined list of six magazines is unreadable.
	protected bool ApplyBlockers(notnull array<string> outReasons)
	{
		// by id: a kit carrying two grenade launchers offers their grenades twice, and picks are keyed
		// by group id, so both copies are the same shortfall said once
		array<string> named = {};
		foreach (RK29_ResolvedGroup g : m_Edit.Groups())
		{
			if (!g || named.Contains(g.m_sId))
				continue;

			int spend = m_Edit.SpendOf(g);
			if (!g.UnderMin(spend))
				continue;

			named.Insert(g.m_sId);
			outReasons.Insert(string.Format("%1: needs at least %2 supplies, has %3", g.m_sDisplayName,
				g.m_iBudgetMin, spend));
		}

		array<string> ordered = {};
		foreach (RK29_ResolvedGroup g : m_Edit.Groups())
		{
			if (!g || !g.m_bOffersLoadOrder || ordered.Contains(g.m_sId))
				continue;

			ordered.Insert(g.m_sId);
			array<string> shortLines = {};
			m_Detail.LoadOrderShortfallLines(g, shortLines);
			foreach (string shortLine : shortLines)
				outReasons.Insert("Load order: " + shortLine);
		}

		// over the wire's caps the server refuses the whole list and issues every default in silence.
		// The list's length is the offer's, not the player's doing, so this is a config fault to report
		if (!RK29_ChoicePicks.WireFits(m_Edit.Wire()))
			outReasons.Insert("This kit is too large to send - please report it to the mod team");

		// the dress the preview just ran is what answers this: anything it could not place is gear the
		// player would spawn without, which is exactly what the weight row goes red about
		array<string> dropped = {};
		RK29_MenuWords.DroppedLines(m_Mannequin.Dropped(), dropped);
		foreach (string line : dropped)
			outReasons.Insert("Does not fit: " + line);

		TrimReasons(outReasons);
		return !outReasons.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! The band grows with its lines and stands over the columns, so a kit that drops a dozen items
	//! would bury the picker it is telling the player to go back to. The tail is counted instead;
	//! the weight row's own tip still names every one of them.
	protected void TrimReasons(notnull array<string> reasons)
	{
		if (reasons.Count() <= APPLY_ERROR_MAX_LINES)
			return;

		int hidden = reasons.Count() - APPLY_ERROR_MAX_LINES;
		while (reasons.Count() > APPLY_ERROR_MAX_LINES)
			reasons.RemoveOrdered(reasons.Count() - 1);

		reasons.Insert(string.Format("...and %1 more", hidden));
	}

	//------------------------------------------------------------------------------------------------
	protected void ShowApplyError(notnull array<string> reasons)
	{
		ShowRefusal(APPLY_ERROR_TITLE, reasons);
	}

	//------------------------------------------------------------------------------------------------
	//! The apply refusal's band, for any refusal of the menu's own: gone again on the next pick
	//! change, like the apply's.
	void ShowRefusal(string title, notnull array<string> reasons)
	{
		if (!m_wApplyError)
			return;

		string text;
		foreach (int i, string reason : reasons)
		{
			if (i > 0)
				text += "\n";
			text += reason;
		}

		RK29_WidgetUtil.SetText(m_wApplyError, "ApplyErrorTitle", title);
		RK29_WidgetUtil.SetText(m_wApplyError, "ApplyErrorText", text);
		m_wApplyError.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	void HideApplyError()
	{
		if (m_wApplyError)
			m_wApplyError.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnConfirmDialog(SCR_ConfigurableDialogUi dlg)
	{
		Confirm();
	}

	//------------------------------------------------------------------------------------------------
	//! Sends the picks and changes nothing locally - the menu stays open for another edit and apply.
	protected void Confirm()
	{
		RK29_Kit kit = m_Edit.Kit();
		if (!kit)
			return;

		SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!pc)
			return;

		string wire = m_Edit.Wire();
		RK29_QuickBarRestore.NoteIntent(kit.m_sName, m_Info.SavedKits().ChosenName(wire));
		pc.RK29_RequestKit(kit.m_sName, wire);
		RK29_Log.Trace(string.Format("[RK29] loadout menu: applying '%1' picks='%2'",
			kit.m_sName, wire));
	}

}
