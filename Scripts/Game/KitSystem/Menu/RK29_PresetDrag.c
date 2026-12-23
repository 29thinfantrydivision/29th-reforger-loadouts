//------------------------------------------------------------------------------------------------
//! Reorders the saved kits by dragging a row. The engine has no drag events, so a press starts a repeating
//! call that reads the cursor. The whole row is the handle: it is a drag only past DRAG_THRESHOLD, and only a
//! drop that moved the row counts as one instead of a click.
//------------------------------------------------------------------------------------------------
class RK29_PresetDrag
{
	protected static const string DRAG_LAYER = "PresetDragLayer";

	//! The layer's parent, with the same rectangle: see RK29_PresetMenu.m_wFrame.
	protected static const string DRAG_FRAME = "RK29_LoadoutMenu";
	protected static const string DRAG_GHOST = "PresetDragGhost";
	protected static const string DRAG_NAME = "PresetDragName";
	protected static const string DROP_LINE = "PresetDropLine";

	//! Physical pixels, as mouse coordinates and GetScreenPos both are, so a high-DPI screen spends them
	//! sooner. At 6 ordinary clicks became drags.
	protected static const float DRAG_THRESHOLD = 14.0;

	protected static const int DRAG_TICK_MS = 16;

	protected static const float DRAG_SOURCE_DIM = 0.35;

	protected RK29_MenuSavedKits m_Owner;

	protected Widget m_wLayer;
	protected Widget m_wFrame;
	protected Widget m_wGhost;
	protected Widget m_wLine;
	protected TextWidget m_wGhostName;

	protected string m_sPreset;
	protected int m_iFrom;

	//! The dragged row in the list, faded while the drag lasts.
	protected Widget m_wSource;

	//! m_iInsert is a gap between rows: 0 is above the first, the row count is below the last.
	protected float m_fPressX;
	protected float m_fPressY;
	protected int m_iInsert;

	//! Screen pixels, taken from the row: the ghost itself measures zero in the frame it is first shown.
	protected float m_fGhostH;

	//! Armed is pressed but inside the threshold, dragging is past it. Never both.
	protected bool m_bArmed;
	protected bool m_bDragging;
	protected bool m_bPumpRunning;

	//! This release moved a row, so a click from it must not load the kit. Gone by the next frame, or it would
	//! swallow an Enter or a gamepad press, which come with no press of the mouse to clear it.
	protected bool m_bTookClick;

	//------------------------------------------------------------------------------------------------
	void Init(notnull RK29_MenuSavedKits owner, Widget root)
	{
		m_Owner = owner;
		if (!root)
			return;

		m_wLayer = root.FindAnyWidget(DRAG_LAYER);
		m_wFrame = root.FindAnyWidget(DRAG_FRAME);
		if (!m_wFrame)
			m_wFrame = m_wLayer;
		m_wGhost = root.FindAnyWidget(DRAG_GHOST);
		m_wLine = root.FindAnyWidget(DROP_LINE);
		m_wGhostName = TextWidget.Cast(root.FindAnyWidget(DRAG_NAME));

		if (!m_wLayer || !m_wGhost || !m_wLine)
		{
			Print("[RK29] loadout menu: the saved-kit drag layer is missing from the layout",
				LogLevel.WARNING);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A repeating call on a dead object crashes, so the pump has to stop here.
	void Teardown()
	{
		Cancel();
		StopPump();
		GetGame().GetCallqueue().Remove(ForgetClick);

		m_wGhostName = null;
		m_wLine = null;
		m_wGhost = null;
		m_wLayer = null;
		m_wFrame = null;
		m_Owner = null;
	}

	//------------------------------------------------------------------------------------------------
	void Press(int index, string preset)
	{
		if (!m_wLayer || preset == "")
			return;

		Cancel();

		int cursorX, cursorY;
		WidgetManager.GetMousePos(cursorX, cursorY);

		m_sPreset = preset;
		m_iFrom = index;
		m_iInsert = index;
		m_fPressX = cursorX;
		m_fPressY = cursorY;
		m_bArmed = true;

		StartPump();
	}

	//------------------------------------------------------------------------------------------------
	//! Also raised when the button comes up over another row. Cancel runs before Drop: the drop has the rows
	//! stamped again, and the fade has to come off while this row still exists.
	void Release()
	{
		bool dropped = m_bDragging;
		string preset = m_sPreset;
		int from = m_iFrom;
		int insert = m_iInsert;

		Cancel();
		StopPump();

		if (!dropped)
			return;

		// a press that passed the threshold and came back is still a click
		m_bTookClick = Drop(preset, from, insert);
		if (m_bTookClick)
			GetGame().GetCallqueue().CallLater(ForgetClick, 0, false);
	}

	//------------------------------------------------------------------------------------------------
	bool TookClick()
	{
		return m_bTookClick;
	}

	//------------------------------------------------------------------------------------------------
	protected void ForgetClick()
	{
		m_bTookClick = false;
	}

	//------------------------------------------------------------------------------------------------
	void Cancel()
	{
		if (m_wSource)
			m_wSource.SetOpacity(1.0);

		m_wSource = null;
		m_sPreset = "";
		m_bArmed = false;
		m_bDragging = false;

		if (m_wGhost)
			m_wGhost.SetVisible(false);
		if (m_wLine)
			m_wLine.SetVisible(false);
		if (m_wLayer)
			m_wLayer.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartPump()
	{
		if (m_bPumpRunning)
			return;

		ScriptCallQueue queue = GetGame().GetCallqueue();
		if (!queue)
			return;

		m_bPumpRunning = true;
		queue.CallLater(DragFrame, DRAG_TICK_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void StopPump()
	{
		if (!m_bPumpRunning)
			return;

		m_bPumpRunning = false;

		ScriptCallQueue queue = GetGame().GetCallqueue();
		if (queue)
			queue.Remove(DragFrame);
	}

	//------------------------------------------------------------------------------------------------
	//! The first test is for a menu that closed with the button still down.
	protected void DragFrame()
	{
		if (!m_Owner || m_Owner.IsTornDown() || (!m_bArmed && !m_bDragging))
		{
			Cancel();
			StopPump();
			return;
		}

		int cursorX, cursorY;
		WidgetManager.GetMousePos(cursorX, cursorY);

		if (m_bArmed)
		{
			float dx = cursorX - m_fPressX;
			float dy = cursorY - m_fPressY;
			if (dx * dx + dy * dy < DRAG_THRESHOLD * DRAG_THRESHOLD)
				return;

			Begin();
		}

		// the rows under the ghost still get the cursor
		m_Owner.HideTip();

		PlaceGhost(cursorX, cursorY);
		m_iInsert = InsertPointAt(cursorY);
		PlaceLine(m_iInsert);
	}

	//------------------------------------------------------------------------------------------------
	//! The width is measured, because the column narrows on a 4:3 screen.
	protected void Begin()
	{
		m_bArmed = false;
		m_bDragging = true;

		if (m_wGhostName)
			m_wGhostName.SetText(m_sPreset);

		array<Widget> anchors = m_Owner.Anchors();
		if (anchors.IsIndexValid(m_iFrom))
			m_wSource = anchors[m_iFrom];
		if (m_wSource)
		{
			float rowW, rowH;
			m_wSource.GetScreenSize(rowW, rowH);
			SizeRow(m_wGhost, rowW, rowH);
			SizeRow(m_wLine, rowW, -1);
			m_fGhostH = rowH;

			m_wSource.SetOpacity(DRAG_SOURCE_DIM);
		}

		m_wLayer.SetVisible(true);
		m_wGhost.SetVisible(true);
		m_wLine.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes screen pixels. A height of -1 keeps the layout's.
	protected void SizeRow(Widget w, float screenW, float screenH)
	{
		SizeLayoutWidget size = SizeLayoutWidget.Cast(w);
		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!size || !ws)
			return;

		size.SetWidthOverride(ws.DPIUnscale(screenW));
		if (screenH > 0)
			size.SetHeightOverride(ws.DPIUnscale(screenH));
	}

	//------------------------------------------------------------------------------------------------
	protected void LayerOrigin(out float originX, out float originY)
	{
		m_wFrame.GetScreenPos(originX, originY);
	}

	//------------------------------------------------------------------------------------------------
	//! To the right of the cursor, so the name is not covered.
	protected void PlaceGhost(float cursorX, float cursorY)
	{
		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws)
			return;

		float layerX, layerY;
		LayerOrigin(layerX, layerY);

		FrameSlot.SetPos(m_wGhost, ws.DPIUnscale(cursorX - layerX),
			ws.DPIUnscale(cursorY - layerY - m_fGhostH * 0.5));
	}

	//------------------------------------------------------------------------------------------------
	//! A row's top half means the gap before it. Uses the rows' screen positions, so scrolling is no problem.
	protected int InsertPointAt(float cursorY)
	{
		array<Widget> anchors = m_Owner.Anchors();
		if (!anchors)
			return m_iFrom;

		foreach (int i, Widget anchor : anchors)
		{
			if (!anchor)
				continue;

			float rowX, rowY, rowW, rowH;
			anchor.GetScreenPos(rowX, rowY);
			anchor.GetScreenSize(rowW, rowH);

			if (cursorY < rowY + rowH * 0.5)
				return i;
		}

		return anchors.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! At the top edge of the row it would push down, or below the last row.
	protected void PlaceLine(int insert)
	{
		array<Widget> anchors = m_Owner.Anchors();
		if (!anchors || anchors.IsEmpty())
			return;

		WorkspaceWidget ws = GetGame().GetWorkspace();
		if (!ws)
			return;

		bool below = insert >= anchors.Count();
		Widget anchor;
		if (below)
			anchor = anchors[anchors.Count() - 1];
		else
			anchor = anchors[insert];

		if (!anchor)
			return;

		float rowX, rowY, rowW, rowH, layerX, layerY;
		anchor.GetScreenPos(rowX, rowY);
		anchor.GetScreenSize(rowW, rowH);
		LayerOrigin(layerX, layerY);

		float edge = rowY;
		if (below)
			edge = rowY + rowH;

		FrameSlot.SetPos(m_wLine, ws.DPIUnscale(rowX - layerX), ws.DPIUnscale(edge - layerY));
	}

	//------------------------------------------------------------------------------------------------
	//! `insert` counts gaps with the dragged row still in the list, the store counts places without it, so a
	//! gap below the row is one less. False when the row stays where it was.
	protected bool Drop(string preset, int from, int insert)
	{
		int to = insert;
		if (to > from)
			to--;

		if (to == from || !m_Owner)
			return false;

		m_Owner.OnDropped(preset, to);
		return true;
	}
}
