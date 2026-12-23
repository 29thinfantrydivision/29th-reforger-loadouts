//------------------------------------------------------------------------------------------------
//! The menu a right-click on a saved kit opens: save or clear its quick bar, overwrite it, delete it. What
//! the items do is in RK29_MenuSavedKits.
//------------------------------------------------------------------------------------------------
class RK29_PresetMenu
{
	protected static const string MENU_LAYER = "PresetMenuLayer";

	protected static const string MENU_FRAME = "RK29_LoadoutMenu";
	protected static const string MENU_PANEL = "PresetMenu";
	protected static const string MENU_OVERWRITE = "PresetMenuOverwrite";
	protected static const string MENU_DELETE = "PresetMenuDelete";
	protected static const string MENU_QUICKBAR = "PresetMenuQuickBar";
	protected static const string MENU_QUICKBAR_CLEAR = "PresetMenuQuickBarClear";

	//! Shown per row. The SizeLayout is what is hidden, so the list closes the gap.
	protected static const string MENU_QUICKBAR_SIZE = "PresetMenuQuickBarSize";
	protected static const string MENU_QUICKBAR_CLEAR_SIZE = "PresetMenuQuickBarClearSize";
	protected static const string MENU_QUICKBAR_LABEL = "PresetMenuQuickBarLabel";
	protected static const string QUICKBAR_SAVE_TEXT = "Save Quick Bar";
	protected static const string QUICKBAR_UPDATE_TEXT = "Update Quick Bar";

	//! Stated, because GetScreenSize answers zero in the frame the panel is first shown. MENU_WIDTH must
	//! match the layout's WidthOverride, ITEM_HEIGHT the items' HeightOverride, and MENU_PADDING the padding
	//! of PresetMenuItems.
	protected static const float MENU_WIDTH = 160.0;
	protected static const float ITEM_HEIGHT = 30.0;
	protected static const float MENU_PADDING = 8.0;

	protected static const float MENU_OFFSET_Y = 2.0;
	protected static const float MENU_MARGIN = 8.0;

	//! The dialog's OnCancel for the same press comes in the same frame or not at all. A time and not a flag,
	//! so a press that never reaches it does not swallow the next one.
	protected static const float BACK_GRACE_MS = 100.0;

	protected RK29_MenuSavedKits m_Owner;

	//! Null while the loadout menu is closed; every call here is then a no-op.
	protected Widget m_wLayer;
	protected Widget m_wPanel;

	//! Measured in place of m_wLayer, which has the same rectangle but is hidden in the layout: a widget
	//! never shown has no size, and the first menu of a session would open off the dialog. Not
	//! RK29_LoadoutMenu.Root(), the larger rectangle of the vanilla dialog.
	protected Widget m_wFrame;

	//! By name, because a row index is only good until the band is stamped again.
	protected string m_sPreset;

	protected bool m_bOpen;

	protected float m_fHeight;

	//! World time in ms when a back press closed this menu, 0 once TookBack has read it.
	protected float m_fBackClosedMs;

	protected ref array<ref RK29_LoadoutRowHandler> m_aHandlers = {};

	protected ref RK29_PresetMenuModalHandler m_Modal;

	//------------------------------------------------------------------------------------------------
	void Init(notnull RK29_MenuSavedKits owner, Widget root)
	{
		m_Owner = owner;
		if (!root)
			return;

		m_wLayer = root.FindAnyWidget(MENU_LAYER);
		m_wFrame = root.FindAnyWidget(MENU_FRAME);
		if (!m_wFrame)
			m_wFrame = m_wLayer;
		m_wPanel = root.FindAnyWidget(MENU_PANEL);
		if (!m_wLayer || !m_wPanel)
		{
			Print("[RK29] loadout menu: the saved-kit context menu is missing from the layout",
				LogLevel.WARNING);
			return;
		}

		m_Modal = new RK29_PresetMenuModalHandler();
		m_Modal.m_Menu = this;
		m_wPanel.AddHandler(m_Modal);

		m_aHandlers.Insert(owner.Attach(m_wPanel, MENU_OVERWRITE, RK29_EMenuRowKind.PRESET_MENU_OVERWRITE));
		m_aHandlers.Insert(owner.Attach(m_wPanel, MENU_DELETE, RK29_EMenuRowKind.PRESET_MENU_DELETE));
		m_aHandlers.Insert(owner.Attach(m_wPanel, MENU_QUICKBAR, RK29_EMenuRowKind.PRESET_MENU_QUICKBAR_SAVE));
		m_aHandlers.Insert(owner.Attach(m_wPanel, MENU_QUICKBAR_CLEAR, RK29_EMenuRowKind.PRESET_MENU_QUICKBAR_CLEAR));
	}

	//------------------------------------------------------------------------------------------------
	//! Close first: the workspace must not hold a modal widget the dialog is about to free.
	void Teardown()
	{
		Close();

		m_aHandlers.Clear();
		m_Modal = null;
		m_wPanel = null;
		m_wLayer = null;
		m_wFrame = null;
		m_Owner = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Modal, so a click anywhere else closes it and does not reach the row below. Closed first, because
	//! AddModal refuses a widget that is already modal. `hasBar` shows Clear and turns Save into Update.
	void Open(Widget anchor, string preset, bool canSaveBar, bool hasBar)
	{
		if (!m_wPanel || !m_wLayer || !anchor || preset == "")
			return;

		Close();

		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws)
			return;

		if (m_Owner)
			m_Owner.HideTip();

		m_sPreset = preset;
		m_bOpen = true;

		ShowQuickBarItems(canSaveBar, hasBar);

		m_wLayer.SetVisible(true);
		m_wPanel.SetVisible(true);
		PlaceUnder(ws, anchor);

		string first = MENU_OVERWRITE;
		if (canSaveBar)
			first = MENU_QUICKBAR;
		else if (hasBar)
			first = MENU_QUICKBAR_CLEAR;
		ws.AddModal(m_wPanel, m_wPanel.FindAnyWidget(first));

		// the dialog gets no ESC while a modal is up, so listen for it as SCR_ComboBoxComponent does.
		// MENU_ACTION_BACK_WB is the same press in the Workbench
		InputManager input = GetGame().GetInputManager();
		if (input)
		{
			input.AddActionListener(UIConstants.MENU_ACTION_BACK, EActionTrigger.DOWN, OnMenuBack);
			input.AddActionListener(UIConstants.MENU_ACTION_BACK_WB, EActionTrigger.DOWN, OnMenuBack);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Before PlaceUnder, which reads the height set here.
	protected void ShowQuickBarItems(bool canSaveBar, bool hasBar)
	{
		int items = 2;

		Widget saveSize = m_wPanel.FindAnyWidget(MENU_QUICKBAR_SIZE);
		if (saveSize)
		{
			saveSize.SetVisible(canSaveBar);
			if (canSaveBar)
				items++;
		}

		Widget clearSize = m_wPanel.FindAnyWidget(MENU_QUICKBAR_CLEAR_SIZE);
		if (clearSize)
		{
			clearSize.SetVisible(hasBar);
			if (hasBar)
				items++;
		}

		TextWidget label = TextWidget.Cast(m_wPanel.FindAnyWidget(MENU_QUICKBAR_LABEL));
		if (label)
		{
			if (hasBar)
				label.SetText(QUICKBAR_UPDATE_TEXT);
			else
				label.SetText(QUICKBAR_SAVE_TEXT);
		}

		m_fHeight = MENU_PADDING + ITEM_HEIGHT * items;

		SizeLayoutWidget size = SizeLayoutWidget.Cast(m_wPanel);
		if (size)
			size.SetHeightOverride(m_fHeight);
	}

	//------------------------------------------------------------------------------------------------
	//! True when it was open. Safe on a menu that never was.
	bool Close()
	{
		if (!m_bOpen)
			return false;

		m_bOpen = false;
		m_sPreset = "";

		InputManager input = GetGame().GetInputManager();
		if (input)
		{
			input.RemoveActionListener(UIConstants.MENU_ACTION_BACK, EActionTrigger.DOWN, OnMenuBack);
			input.RemoveActionListener(UIConstants.MENU_ACTION_BACK_WB, EActionTrigger.DOWN,
				OnMenuBack);
		}

		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (ws && m_wPanel)
			ws.RemoveModal(m_wPanel);

		if (m_wPanel)
			m_wPanel.SetVisible(false);
		if (m_wLayer)
			m_wLayer.SetVisible(false);

		if (m_Owner)
			m_Owner.OnRowMenuClosed();

		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool IsOpen()
	{
		return m_bOpen;
	}

	//------------------------------------------------------------------------------------------------
	//! The dialog may still handle the same press, so the time is kept for
	//! RK29_LoadoutMenu.RetreatFromDetail, which asks TookBack.
	protected void OnMenuBack()
	{
		if (!Close())
			return;

		m_fBackClosedMs = GetGame().GetWorld().GetWorldTime();
	}

	//------------------------------------------------------------------------------------------------
	//! True once, for the press that closed this menu.
	bool TookBack()
	{
		if (m_fBackClosedMs <= 0)
			return false;

		bool fresh = GetGame().GetWorld().GetWorldTime() - m_fBackClosedMs < BACK_GRACE_MS;
		m_fBackClosedMs = 0;
		return fresh;
	}

	//------------------------------------------------------------------------------------------------
	//! Returns the saved kit the menu was open for, and closes it.
	string Take()
	{
		string preset = m_sPreset;
		Close();
		return preset;
	}

	//------------------------------------------------------------------------------------------------
	//! Layout units, as FrameSlot takes them. Right-aligned under the anchor, or above it without room below.
	protected void PlaceUnder(notnull WorkspaceWidget ws, notnull Widget anchor)
	{
		float anchorX, anchorY, anchorW, anchorH, layerX, layerY, layerW, layerH;
		anchor.GetScreenPos(anchorX, anchorY);
		anchor.GetScreenSize(anchorW, anchorH);
		m_wFrame.GetScreenPos(layerX, layerY);
		m_wFrame.GetScreenSize(layerW, layerH);

		float x = ws.DPIUnscale(anchorX + anchorW - layerX) - MENU_WIDTH;
		float y = ws.DPIUnscale(anchorY + anchorH - layerY) + MENU_OFFSET_Y;

		// with a size of zero this would pin the panel to the top left
		if (layerW > 0 && layerH > 0)
		{
			float rightLimit = ws.DPIUnscale(layerW) - MENU_WIDTH - MENU_MARGIN;
			if (x > rightLimit)
				x = rightLimit;

			if (y + m_fHeight > ws.DPIUnscale(layerH) - MENU_MARGIN)
				y = ws.DPIUnscale(anchorY - layerY) - m_fHeight - MENU_OFFSET_Y;
		}

		if (x < MENU_MARGIN)
			x = MENU_MARGIN;
		if (y < MENU_MARGIN)
			y = MENU_MARGIN;

		FrameSlot.SetPos(m_wPanel, x, y);
	}
}

//------------------------------------------------------------------------------------------------
//! Closes the menu on a click outside it. Answering true keeps the click from the row below.
//------------------------------------------------------------------------------------------------
class RK29_PresetMenuModalHandler : ScriptedWidgetEventHandler
{
	RK29_PresetMenu m_Menu;

	//------------------------------------------------------------------------------------------------
	override bool OnModalClickOut(Widget modalRoot, int x, int y, int button)
	{
		if (m_Menu)
			m_Menu.Close();

		return true;
	}
}
