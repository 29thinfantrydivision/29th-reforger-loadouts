//------------------------------------------------------------------------------------------------
//! What the columns of the loadout menu share: tying a stamped row to what it stands for, its hover text and
//! its lit plate. Clicks come back through OnRowClicked.
//------------------------------------------------------------------------------------------------
//! What one stamped row stands for, set as far as its kind needs. By name, not by object: a row can still
//! be clicked after the offer it was stamped from is gone.
class RK29_MenuRowRef
{
	RK29_Kit m_Kit;
	string m_sSavedKit;
	string m_sGroup;

	//! "" for None and for a folded tile.
	string m_sEntry;

	//! Its place in a load order, -1 for every other row.
	int m_iRun = -1;

	//! The folded tile of a version choice.
	bool m_bVersions;

	//------------------------------------------------------------------------------------------------
	static RK29_MenuRowRef Of(string groupId, string entryId = "", int run = -1)
	{
		RK29_MenuRowRef stamped = new RK29_MenuRowRef();
		stamped.m_sGroup = groupId;
		stamped.m_sEntry = entryId;
		stamped.m_iRun = run;
		return stamped;
	}
}

//------------------------------------------------------------------------------------------------
class RK29_MenuPanel
{
	protected static const string TIP_DONOR_ONLY = "Donor Only";
	protected static const float BLOCKED_DIM = 0.35;

	//! Not refs: the menu owns the panels and the kit.
	protected RK29_LoadoutMenu m_Menu;
	protected RK29_KitEdit m_Edit;

	//! Widgets do not hold on to their handlers.
	protected ref array<ref RK29_LoadoutRowHandler> m_aHandlers = {};
	protected ref array<ref RK29_MenuEditHandler> m_aEditHandlers = {};
	protected ref array<ref RK29_HoverTipHandler> m_aTips = {};

	//------------------------------------------------------------------------------------------------
	void Bind(notnull RK29_LoadoutMenu menu)
	{
		m_Menu = menu;
		m_Edit = menu.Edit();
	}

	//------------------------------------------------------------------------------------------------
	//! With the widgets of the rows, never without them.
	void ForgetRows()
	{
		m_aHandlers.Clear();
		m_aEditHandlers.Clear();
		m_aTips.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! The click comes through the button's SCR_ModularButtonComponent, which also gives the row its hover
	//! tint, focus ring and sounds. mouseAware is for a row that must know which mouse button it was, or
	//! that can be dragged.
	RK29_LoadoutRowHandler Attach(notnull Widget row, string buttonName, RK29_EMenuRowKind kind,
		RK29_MenuRowRef stamped = null, bool mouseAware = false)
	{
		SCR_ModularButtonComponent comp = null;
		Widget button = row.FindAnyWidget(buttonName);
		if (button)
			comp = SCR_ModularButtonComponent.FindComponent(button);
		if (!comp)
		{
			Print(string.Format("[RK29] loadout menu: row layout has no '%1' button - row kind %2"
				+ " is not clickable", buttonName, typename.EnumToString(RK29_EMenuRowKind, kind)), LogLevel.WARNING);
			return null;
		}

		RK29_LoadoutRowHandler handler = new RK29_LoadoutRowHandler();
		handler.m_Panel = this;
		handler.m_eKind = kind;
		handler.m_Row = stamped;
		m_aHandlers.Insert(handler);

		if (mouseAware)
			button.AddHandler(handler);

		comp.SetData(handler);
		comp.m_OnClicked.Insert(OnButtonClicked);
		return handler;
	}

	//------------------------------------------------------------------------------------------------
	//! What is typed arrives in OnTyped once it is committed.
	protected void AttachEdit(notnull EditBoxWidget edit, int maxChars, RK29_MenuRowRef stamped = null,
		bool commitOnFocusLost = false)
	{
		RK29_MenuEditHandler handler = new RK29_MenuEditHandler();
		handler.m_Panel = this;
		handler.m_Row = stamped;
		handler.m_iMaxChars = maxChars;
		handler.m_bCommitOnFocusLost = commitOnFocusLost;
		m_aEditHandlers.Insert(handler);
		edit.AddHandler(handler);
	}

	//------------------------------------------------------------------------------------------------
	protected void Tip(Widget target, string text, bool supplyIcon = false, bool keepLines = false)
	{
		if (target)
			m_Menu.HoverTip().AttachHoverTip(target, text, m_aTips, supplyIcon, keepLines);
	}

	//------------------------------------------------------------------------------------------------
	//! The amber plate of a picked row. Through the button, whose own effect shows it and colors the text;
	//! by hand where the button does not hold the plate or is not authored to toggle.
	protected static void Light(notnull Widget row, bool lit, string buttonName = "RowButton",
		string plateName = "RowBg")
	{
		Widget button = row.FindAnyWidget(buttonName);
		if (!button)
			button = row;

		SCR_ModularButtonComponent comp = SCR_ModularButtonComponent.FindComponent(button);
		if (comp && RK29_MenuRowKit.ButtonOwnsPlate(comp))
		{
			comp.SetToggled(lit, false, true);
			if (comp.GetToggled() == lit)
				return;
		}

		Widget plate = row.FindAnyWidget(plateName);
		if (plate)
			plate.SetVisible(lit);
	}

	//------------------------------------------------------------------------------------------------
	//! Every per-entry mark on the row standing for one entry: the donor bar and the badge.
	protected void ShowEntryMarks(notnull Widget row, RK29_ResolvedEntry e)
	{
		if (!e)
			return;

		if (e.IsDonorOnly())
			ShowDonorBar(row);

		ShowBadge(row, e.Badge());
	}

	//------------------------------------------------------------------------------------------------
	//! The green bar at a row's right end, and the words it answers the cursor with. All three row
	//! layouts author RowDonorBox hidden inside the right-hand padding of their line, so the bar
	//! takes no width from anything. The tip hangs on the image: it is opaque, which is what lets it
	//! raise an enter once it stops ignoring the cursor - the same move ShowExclusionWarning makes.
	//! The color is set here rather than trusted to the layout's authored one.
	protected void ShowDonorBar(notnull Widget row)
	{
		Widget box = row.FindAnyWidget("RowDonorBox");
		ImageWidget bar = ImageWidget.Cast(row.FindAnyWidget("RowDonorBar"));
		if (!box || !bar)
			return;

		bar.SetColor(UIColors.CONFIRM);
		box.SetVisible(true);

		bar.ClearFlags(WidgetFlags.IGNORE_CURSOR);
		Tip(bar, TIP_DONOR_ONLY);
	}

	//------------------------------------------------------------------------------------------------
	//! A badge's icon at the end of a row's line, just left of the donor bar, named by its tip. All
	//! three row layouts author RowBadge hidden as the line's last cell, so it takes width from the
	//! filling name only while shown. The texture is loaded here; the layout authors none.
	protected void ShowBadge(notnull Widget row, RK29_EBadge badge)
	{
		ResourceName icon = RK29_Badges.IconOf(badge);
		if (icon == ResourceName.Empty)
			return;

		ImageWidget image = ImageWidget.Cast(row.FindAnyWidget("RowBadge"));
		if (!image)
			return;

		image.LoadImageTexture(0, icon);
		image.SetVisible(true);

		image.ClearFlags(WidgetFlags.IGNORE_CURSOR);
		Tip(image, RK29_Badges.NameOf(badge));
	}

	//------------------------------------------------------------------------------------------------
	//! The white glyph on a choice that will take something away, and what it says on hover: the fact
	//! the greyed row states after the click, said before it on the row that causes it. Two hosts,
	//! one name: tile rows carry RowWarnIcon as a corner overlay, stepper rows carry it inside
	//! RowWarnCol so it takes a column rather than landing on a plus button.
	protected void ShowExclusionWarning(notnull Widget row, array<ref RK29_Exclusion> excludes)
	{
		if (!excludes)
			return;

		string note = RK29_MenuWords.ExclusionNoteOf(m_Edit.Groups(), excludes);
		if (note == "")
			return;

		Widget host = row.FindAnyWidget("RowWarnCol");
		if (!host)
			host = row.FindAnyWidget("RowWarnIcon");
		if (!host)
			return;

		host.SetVisible(true);

		// Image and size-layout widgets ignore the cursor unless a layout says otherwise (vanilla authors
		// "Ignore Cursor" 0 onto every such widget it wants hovered), so the glyph never raised an enter
		// and the tip stayed shut. Every other tip owner here is a button or holds a text child.
		host.ClearFlags(WidgetFlags.IGNORE_CURSOR);
		Tip(host, note);
	}

	//------------------------------------------------------------------------------------------------
	//! On screen to be read, not used: taken off the list, nothing would connect it to the pick that ruled it
	//! out.
	protected void StampBlocked(notnull Widget row, Widget target, notnull RK29_ResolvedGroup g,
		notnull RK29_ResolvedEntry e)
	{
		row.SetOpacity(BLOCKED_DIM);
		RK29_MenuRowKit.MuteRowButtons(row);
		Tip(target, RK29_MenuWords.BlockedTipOf(m_Edit.Groups(), g, e));
	}

	//------------------------------------------------------------------------------------------------
	//! On the panel, not on the handler: a click can rebuild the column, which frees the handler.
	protected void OnButtonClicked(SCR_ModularButtonComponent comp)
	{
		if (!comp)
			return;

		RK29_LoadoutRowHandler handler = RK29_LoadoutRowHandler.Cast(comp.GetData());
		if (handler)
			OnRowClicked(handler.m_eKind, handler.m_Row, handler.TakeMouseButton());
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRowClicked(RK29_EMenuRowKind kind, RK29_MenuRowRef stamped, int button);

	//------------------------------------------------------------------------------------------------
	//! These two only for a mouse-aware row, and with the left button.
	void OnRowPressed(RK29_MenuRowRef stamped);

	//------------------------------------------------------------------------------------------------
	void OnRowReleased(RK29_MenuRowRef stamped);

	//------------------------------------------------------------------------------------------------
	void OnTyped(notnull EditBoxWidget edit, RK29_MenuRowRef stamped);

	//------------------------------------------------------------------------------------------------
	bool IsTornDown()
	{
		return !m_Menu || m_Menu.IsTornDown();
	}
}
