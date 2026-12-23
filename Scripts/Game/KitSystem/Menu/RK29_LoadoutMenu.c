//------------------------------------------------------------------------------------------------
//! The loadout menu: the side's kits, the open kit's groups as tiles, and the open tile's entries. Picks stay
//! on this client until Apply, and the server checks them against an offer it builds itself.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
class RK29_LoadoutMenu
{
	protected static const ResourceName DIALOGS_CONF = "{AB29C0FFEEB21070}Configs/UI/RK29_Dialogs.conf";

	//! These multiply the alphas the vanilla layout authors. Much lower, and the world shows through the text.
	protected static const float DIALOG_PANEL_OPACITY = 0.95;
	protected static const float DIALOG_DIM_OPACITY = 0.9;

	//! Times the width vanilla's Big dialog authors.
	protected static const float DIALOG_WIDTH_SCALE = 1.15;

	//! For when that width cannot be read.
	protected static const float DIALOG_BIG_WIDTH = 1284.0;

	//! The SizeLayout of vanilla's dialog that holds the width.
	protected static const string DIALOG_SIZE_WIDGET = "SizeBase";

	//! Layout units left free at the screen edges where the widened dialog would not fit, as on 4:3.
	protected static const float DIALOG_SCREEN_MARGIN = 40.0;
	protected static const string APPLY_ERROR_TITLE = "Can't apply kit";
	protected static const int NOTIFY_HOLD_SECONDS = 3;
	protected static const int WATCH_MS = 500;

	//! World time in ms. PopupMsg queues, so without this every press of the key would add a popup.
	protected static float s_fNextNotifyTime;

	//! Null when the menu was opened dead.
	protected IEntity m_BodyAtOpen;

	//! The engine's close and the dialog's own can both arrive for one closing.
	protected bool m_bTornDown;
	protected static ref RK29_LoadoutMenu s_Instance;

	protected SCR_ConfigurableDialogUi m_Dialog;
	protected Widget m_wRoot;

	//! The band that says why an Apply was refused. The next rebuild hides it.
	protected Widget m_wApplyError;

	//! Made here and not on open, so they can be called before the dialog exists and after it is gone.
	protected ref RK29_HoverTip m_HoverTip = new RK29_HoverTip();
	protected ref RK29_MannequinView m_Mannequin = new RK29_MannequinView();

	protected ref RK29_MenuKitColumn m_Kits = new RK29_MenuKitColumn();
	protected ref RK29_MenuTileColumn m_Tiles = new RK29_MenuTileColumn();
	protected ref RK29_MenuDetailPanel m_Detail = new RK29_MenuDetailPanel();
	protected ref RK29_MenuInfoBand m_Info = new RK29_MenuInfoBand();

	protected ref RK29_KitEdit m_Edit = new RK29_KitEdit();

	//! False for a menu that failed halfway. Toggle closes that one too.
	protected bool m_bOpened;

	//------------------------------------------------------------------------------------------------
	//! Removed first, so that calling this again does not add a second listener.
	static void RegisterListeners()
	{
		InputManager im = GetGame().GetInputManager();
		if (!im)
			return;

		im.RemoveActionListener("RK29_ToggleKitMenu", EActionTrigger.DOWN, OnToggleStatic);
		im.AddActionListener("RK29_ToggleKitMenu", EActionTrigger.DOWN, OnToggleStatic);
	}

	//------------------------------------------------------------------------------------------------
	//! Tells the player why, except when dead with no deploy menu: that is also the gap between dying and the
	//! deploy menu coming up.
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
	//! A popup, because the refusal is client side: the notification log only shows ENotification values, which
	//! arrive by RPC.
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
	//! From pressing Deploy until the world has streamed in. Reads only the first of the game mode's spawn
	//! request components, so it can miss one; WatchRound covers that.
	protected static bool IsLocalPreloading()
	{
		PlayerController pc = GetGame().GetPlayerController();
		if (!pc)
			return false;
		SCR_SpawnRequestComponent req = SCR_SpawnRequestComponent.Cast(pc.FindComponent(SCR_SpawnRequestComponent));
		return req && req.IsPreloading();
	}

	//------------------------------------------------------------------------------------------------
	//! The round phase never closes the menu, a changed body or side does. A Game Master can change the side
	//! without touching the body or the deploy menu, and the server would then refuse the Apply without a word.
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
	//! For when the world goes away: statics and queued calls outlive it.
	static void ForgetSession()
	{
		// not closed: its widgets and its body are already gone
		if (s_Instance)
		{
			s_Instance.AbandonWithWorld();
			s_Instance = null;
		}

		RK29_KitEdit.ForgetSession();
		// world time starts over with the next world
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

		// a failed open is closed too: its dialog may already be up
		RK29_LoadoutMenu menu = new RK29_LoadoutMenu();
		if (menu.Open(mgr))
			s_Instance = menu;
		else
			menu.Close();
	}

	//------------------------------------------------------------------------------------------------
	//! False where a step failed. It undoes nothing itself: Toggle then closes the menu.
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

		// or a second Open would leave two watches running
		GetGame().GetCallqueue().Remove(WatchRound);
		GetGame().GetCallqueue().CallLater(WatchRound, WATCH_MS, false);

		m_bOpened = true;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! CreateFromPreset takes our own dialog object only because ConfigurableDialog.layout authors no dialog
	//! handler. ReleaseBookkeeping removes the two listeners.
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
	//! From script only: every other dialog uses the same vanilla layout. In RK29_LoadoutMenu.layout ColDetail
	//! is the one column with no fixed width, so it is what shrinks when WidenDialog runs out of screen. The
	//! columns are 720 tall because the Big dialog is fixed at 951.
	protected void StyleDialog()
	{
		// the dialog centers its content, which leaves empty bands above and below the columns; the slot itself
		// fills everything from the title to the buttons
		Widget content = RK29_WidgetUtil.Require(m_wRoot, "RK29_LoadoutMenu");
		if (content)
			AlignableSlot.SetVerticalAlign(content, LayoutVerticalAlign.Stretch);

		// vanilla's names: the panel behind the columns, and the dimmed screen around it
		Widget dialogPanel = m_wRoot.FindAnyWidget("Background");
		if (dialogPanel)
			dialogPanel.SetOpacity(DIALOG_PANEL_OPACITY);

		Widget outerDim = m_wRoot.FindAnyWidget("OuterBackgroundOverlay");
		if (outerDim)
			outerDim.SetOpacity(DIALOG_DIM_OPACITY);

		WidenDialog();
	}

	//------------------------------------------------------------------------------------------------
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

		m_HoverTip.Bind(m_wRoot);
		m_Mannequin.Init(m_wRoot);
	}

	//------------------------------------------------------------------------------------------------
	//! GetWidthOverride answers what the layout authored, not what was laid out, so it can be read in the frame
	//! the dialog is made in. Every open makes a new dialog, so the scale never adds up.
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
			// its close callback does the rest
			m_Dialog.Close();
			return;
		}
		OnDialogClosed();
	}

	//------------------------------------------------------------------------------------------------
	//! From RK29_LoadoutDialog.OnMenuClose. On an ordinary close m_OnClose calls OnDialogClosed as well.
	void OnDialogClosedByEngine()
	{
		if (m_Dialog)
			OnDialogClosed();
	}

	//------------------------------------------------------------------------------------------------
	//! What both teardowns let go of. The menu manager holds the dialog, so a listener left on it would keep
	//! this object alive. The picks and the mannequin are not here: the two teardowns treat those differently.
	protected void ReleaseBookkeeping()
	{
		GetGame().GetCallqueue().Remove(WatchRound);
		GetGame().GetCallqueue().Remove(AfterPickChangedDeferred);

		m_HoverTip.Teardown();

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
	//! For a menu whose world is gone, and the mannequin's body with it: nothing is saved and nothing deleted.
	void AbandonWithWorld()
	{
		if (m_bTornDown)
			return;
		m_bTornDown = true;

		m_Mannequin.AbandonWithWorld();
		ReleaseBookkeeping();
	}

	//------------------------------------------------------------------------------------------------
	//! A failed open must not save over the player's picks, nor tear down a mannequin that was never set up.
	//! `dialog` is null from the callers other than m_OnClose.
	protected void OnDialogClosed(SCR_ConfigurableDialogUi dialog = null)
	{
		if (m_bTornDown)
			return;
		m_bTornDown = true;

		if (m_bOpened)
		{
			m_Edit.Save();

			m_Mannequin.Teardown();
		}

		ReleaseBookkeeping();

		if (s_Instance == this)
			s_Instance = null;
	}

	//------------------------------------------------------------------------------------------------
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
	//! Everything again after the picks moved. The body is dressed before the tiles, which picture its guns, and
	//! before the info band, which weighs it. It is a full dress, cargo included (about 14 ms), or the weight
	//! would be wrong. A click that moves no pick calls BuildTiles and BuildDetail alone.
	protected void RefreshAll(bool rebuildKitColumn)
	{
		if (!m_Info.SavedKits().JustRefusedSave())
			HideApplyError();

		m_Edit.Refresh();

		// the open group can go with the pick, as a gun's own groups do when another gun is taken
		if (m_Detail.OpenGroup() != "" && !m_Edit.Group(m_Detail.OpenGroup()))
			m_Detail.ClearFold();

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
		m_Detail.ShowAllGunTypes();
		RefreshAll(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Next frame, for a count typed into a box: the rebuild frees the box.
	void QueuePickChanged()
	{
		GetGame().GetCallqueue().CallLater(AfterPickChangedDeferred, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	//! A body that could not be dressed is taken away, not left in the last kit.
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
	//! What ESC does first: closes the open panel and shows the mannequin again. True swallows the press, false
	//! lets vanilla close the dialog.
	bool RetreatFromDetail()
	{
		// a saved kit's menu lies over the panel and closes on its own
		if (m_Info.SavedKits().TookBack())
			return true;

		if (m_Detail.OpenGroup() == "")
			return false;

		m_Detail.ClearFold();

		m_Tiles.BuildTiles();
		m_Detail.BuildDetail();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void AfterPickChangedDeferred()
	{
		if (m_bTornDown)
			return;
		AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! True when Apply is turned away, with the reasons on screen and the sound played. Has to run before
	//! vanilla's OnConfirm, which closes the menu. What does not fit is checked only here: the server would have
	//! to dress a second body to know.
	bool RefuseApply()
	{
		// a typed count commits when this very press takes the focus, and rebuilds a frame later: do that now
		GetGame().GetCallqueue().Remove(AfterPickChangedDeferred);
		RefreshAll(false);

		// the same goes for a typed name: why it was not saved is read first, the kit's own faults next time
		if (m_Info.SavedKits().JustRefusedSave())
			return true;

		array<string> reasons = {};
		if (!RK29_ApplyCheck.Reasons(m_Edit, m_Mannequin.Dropped(), reasons))
			return false;

		ShowRefusal(APPLY_ERROR_TITLE, reasons);
		SCR_UISoundEntity.SoundEvent(SCR_SoundEvent.ACTION_FAILED);
		return true;
	}

	//------------------------------------------------------------------------------------------------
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
	//! Changes nothing here: the server answers with the kit.
	protected void Confirm()
	{
		RK29_Kit kit = m_Edit.Kit();
		if (!kit)
			return;

		SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!pc)
			return;

		string wire = m_Edit.Wire();
		string savedKit = m_Info.SavedKits().LitName(wire);
		RK29_KitLastUsedStore.GetInstance().NoteApplying(kit.m_sName, savedKit);
		pc.RK29_RequestKit(kit.m_sName, wire);
		RK29_Log.Trace(string.Format("[RK29] loadout menu: applying '%1' picks='%2'",
			kit.m_sName, wire));
	}
}
