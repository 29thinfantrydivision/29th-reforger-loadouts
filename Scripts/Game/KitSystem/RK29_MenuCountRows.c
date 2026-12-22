//------------------------------------------------------------------------------------------------
//! A counted group's rows: a stepper each, the mark on the round the gun starts loaded with, and the load
//! order of a gun that offers one under them.
//------------------------------------------------------------------------------------------------
class RK29_MenuCountRows : RK29_MenuStepperPanel
{
	protected static const ResourceName COUNT_ROW_LAYOUT = "{AB29C0FFEEB21500}UI/KitSystem/RK29_CountRow.layout";

	//! The layout's own grey: the seated row overwrites it with black and nothing else puts it back.
	protected static const ref Color LOADED_IDLE = UIColors.NEUTRAL_ACTIVE_STANDBY;

	//! The seated plate when the row it sits on issues NONE: the gun starts empty. Two ways in, and
	//! the plate cannot tell them apart - the player marked this row while it was empty, or every row
	//! feeding the chamber is at zero. Any other zero row loses the mark to a stocked one
	//! (RK29_LoadedChamber.SeatedLoadedEntry), so this paint always means the chamber is empty and not
	//! merely that this row is. See StampLoadedToggle.
	protected static const ref Color LOADED_EMPTY = UIColors.WARNING;

	//! No number in it on purpose: the glyph the tip panel draws after these words names the
	//! currency that ran out, matching the section caption and the cost tip.
	protected static const string TIP_EXCEEDS_ALLOWED = "Exceeds allowed";

	protected ref RK29_MenuLoadOrder m_LoadOrder = new RK29_MenuLoadOrder();

	//------------------------------------------------------------------------------------------------
	override void Bind(notnull RK29_LoadoutMenu menu)
	{
		super.Bind(menu);
		m_LoadOrder.Bind(menu);
	}

	//------------------------------------------------------------------------------------------------
	override void ForgetRows()
	{
		super.ForgetRows();
		m_LoadOrder.ForgetRows();
	}

	//------------------------------------------------------------------------------------------------
	//! With a load order of its own the gun is not loaded with one round, so no row wears the mark.
	void Build(notnull Widget column, notnull RK29_ResolvedGroup g)
	{
		RK29_LoadOrderEdit order = RK29_LoadOrderEdit.Of(m_Edit, g);

		RK29_ResolvedGroup loadedGroup = null;
		if (!order || !order.m_bCustom)
			loadedGroup = m_Edit.LoadedSiblingOf(g);
		string loadedId = m_Edit.SeatedIdOf(loadedGroup);

		int spend = m_Edit.SpendOf(g);
		array<RK29_ResolvedEntry> rows = {};
		RK29_RowList.Collect(g, rows);
		foreach (RK29_ResolvedEntry e : rows)
		{
			if (RK29_EntryItem.Cast(e.m_Def))
				StampCountRow(column, g, e, spend, loadedGroup, loadedId != "" && e.m_sId == loadedId);
		}

		if (order)
			m_LoadOrder.Build(column, order);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampCountRow(notnull Widget column, notnull RK29_ResolvedGroup g,
		notnull RK29_ResolvedEntry e, int spend, RK29_ResolvedGroup loadedGroup, bool isLoaded)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(COUNT_ROW_LAYOUT, column);
		if (!row)
			return;

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId, e.m_sId);

		RK29_WidgetUtil.SetText(row, "RowName", e.Label());
		StampCountRowPicture(row, e);

		// before the blocked return: a greyed row still wears its marks
		ShowEntryMarks(row, e);

		if (e.m_bBlocked)
		{
			StampCountCell(row, 0, true, stamped);
			StripStepperColumns(row);
			StampBlocked(row, row, g, e);
			return;
		}

		ShowExclusionWarning(row, e.m_aExcludes);

		int current = m_Edit.CountOf(g, e);
		bool pinned = e.IsPinned();
		StampCountCell(row, current, pinned, stamped);

		// on the number it is spent on, pinned or not
		if (g.m_eKind == RK29_EChoiceKind.BUDGETED && g.m_iBudget > 0)
			Tip(row.FindAnyWidget("RowCountSize"), RK29_MenuWords.CostTipOf(e), true);

		if (pinned)
		{
			StripStepperColumns(row);
			ShowPinnedLock(row);
		}
		else
		{
			StampCountSteppers(row, g, e, current, spend, stamped);
		}

		// survives the pin: which magazine the gun starts on is a separate choice
		StampLoadedToggle(row, loadedGroup, isLoaded, current, stamped);
	}

	//------------------------------------------------------------------------------------------------
	//! Each greyed at the bound it stands on and naming that bound on hover.
	protected void StampCountSteppers(notnull Widget row, notnull RK29_ResolvedGroup g,
		notnull RK29_ResolvedEntry e, int current, int spend, notnull RK29_MenuRowRef stamped)
	{
		DimStepper(row, "BtnMinus", current > e.Floor());
		DimStepper(row, "BtnPlus", CanAddOne(g, e, current, spend));

		Attach(row, "BtnMinus", RK29_EMenuRowKind.COUNT_MINUS, stamped);
		Attach(row, "BtnPlus", RK29_EMenuRowKind.COUNT_PLUS, stamped);

		Tip(row.FindAnyWidget("BtnMinus"), RK29_MenuWords.MinusTipOf(e));

		// the row's own cap wins when both bind: raising the budget cannot help a row on its ceiling
		Widget plus = row.FindAnyWidget("BtnPlus");
		if (current < e.Ceiling() && BudgetBlocksAdd(g, e, spend))
			Tip(plus, TIP_EXCEEDS_ALLOWED, true);
		else
			Tip(plus, RK29_MenuWords.PlusTipOf(e));
	}

	//------------------------------------------------------------------------------------------------
	//! Under its own cap, and - on a BUDGETED group - still inside the budget with this cost added.
	protected static bool CanAddOne(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		int current, int spend)
	{
		if (current >= e.Ceiling())
			return false;

		return !BudgetBlocksAdd(g, e, spend);
	}

	//------------------------------------------------------------------------------------------------
	//! Whether the supplies, rather than the row's own cap, are what stops one more. Split out of
	//! CanAddOne so the greying and the tip explaining it read the same test: one test for both
	//! reasons says "Max: 3" where the budget bound, sending the player after a cap that is not in
	//! their way.
	protected static bool BudgetBlocksAdd(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		int spend)
	{
		return g.OverBudget(spend + e.m_iCost);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes a pinned row's two stepper columns away whole - the SizeLayout wrappers, not the buttons
	//! inside them: hiding only the button leaves 60px of reserved nothing with the count in the
	//! hole. Count rows only - BtnMinusSize and BtnPlusSize are RK29_CountRow.layout's alone.
	protected static void StripStepperColumns(notnull Widget row)
	{
		Widget minusCol = row.FindAnyWidget("BtnMinusSize");
		if (minusCol)
			minusCol.SetVisible(false);

		Widget plusCol = row.FindAnyWidget("BtnPlusSize");
		if (plusCol)
			plusCol.SetVisible(false);
	}

	//------------------------------------------------------------------------------------------------
	//! The padlock on one count row, standing in the width StripStepperColumns just took back.
	//! Per-row on purpose: one entry of a group can be fixed while the one under it is still stepped.
	//! The top-level locks are a different mark in a different place - StampHeader's LOCK flag on the
	//! caption. Only CountRow authors the pair.
	protected static void ShowPinnedLock(notnull Widget row)
	{
		// the quad is authored on the widget; only the trait icons need LoadImageFromSet, because which
		// quad they draw differs per row
		RK29_WidgetUtil.RevealPair(row, "LockBox", "LockIcon", true);
	}

	//------------------------------------------------------------------------------------------------
	//! The LOADED toggle on one counted row: lit on the entry the gun is seated with, dim on the
	//! others, clickable while the loaded sibling has more than one answer. No sibling means no
	//! toggle (see RK29_LoadedChamber.LoadedSiblingOf); a one-answer sibling lights but takes no handler. The count does not
	//! gate the mark - which row wears it is SeatedLoadedEntry's answer, not this stamp's - it only
	//! colors it, amber for a seated round the kit carries and red for a chamber with nothing left.
	protected void StampLoadedToggle(notnull Widget row, RK29_ResolvedGroup loadedGroup,
		bool isLoaded, int count, notnull RK29_MenuRowRef stamped)
	{
		Widget box = row.FindAnyWidget("LoadedBox");

		if (!loadedGroup)
		{
			if (box)
				box.SetVisible(false);
			return;
		}

		if (box)
			box.SetVisible(true);

		Light(row, isLoaded, "BtnLoaded", "LoadedBg");

		// seated on a row held at zero means the whole chamber is dry - see LOADED_EMPTY. Only the
		// red case is painted: the row is built fresh every stamp, with the layout's amber
		if (isLoaded && count <= 0)
		{
			ImageWidget plate = ImageWidget.Cast(row.FindAnyWidget("LoadedBg"));
			if (plate)
				plate.SetColor(LOADED_EMPTY);
		}

		// the layout's light grey on the seated row's orange plate is barely a word; black is what reads
		TextWidget mark = TextWidget.Cast(row.FindAnyWidget("LoadedMark"));
		if (mark)
		{
			if (isLoaded)
			{
				mark.SetColor(Color.Black);
				mark.SetOpacity(RK29_MenuRowKit.STEP_LIT);
			}
			else
			{
				mark.SetColor(LOADED_IDLE);
				mark.SetOpacity(RK29_MenuRowKit.LOADED_DIM);
			}
		}

		if (loadedGroup.AnswerCount() > 1)
			Attach(row, "BtnLoaded", RK29_EMenuRowKind.LOADED_TOGGLE, stamped);
	}

	//------------------------------------------------------------------------------------------------
	//! The most this row can hold now. Its floor wins over a spent budget: no kit issues less than that.
	protected int TopOf(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e, int current)
	{
		int top = Math.MinInt(e.Ceiling(), m_Edit.BudgetCeilingOf(g, e, current));
		return Math.MaxInt(e.Floor(), top);
	}

	//------------------------------------------------------------------------------------------------
	//! The bounds hold here because the server resets a whole kit whose picks go over a budget.
	protected void OnCountStep(notnull RK29_MenuRowRef stamped, int step)
	{
		RK29_ResolvedGroup g = m_Edit.Group(stamped.m_sGroup);
		if (!g)
			return;

		RK29_ResolvedEntry e = g.FindEntry(stamped.m_sEntry);
		if (!e)
			return;

		int current = m_Edit.CountOf(g, e);
		int next = Stepped(current, step, e.Floor(), TopOf(g, e, current));
		if (next == current)
			return;

		m_Edit.SetCount(g.m_sId, e.m_sId, next);
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	override void OnTyped(notnull EditBoxWidget edit, RK29_MenuRowRef stamped)
	{
		RK29_ResolvedGroup g = m_Edit.Group(stamped.m_sGroup);
		if (!g)
			return;

		RK29_ResolvedEntry e = g.FindEntry(stamped.m_sEntry);
		if (!e)
			return;

		int current = m_Edit.CountOf(g, e);
		int next = TypedCount(edit, current, e.Floor(), TopOf(g, e, current));
		if (next == current)
			return;

		m_Edit.SetCount(g.m_sId, e.m_sId, next);
		m_Menu.QueuePickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! The pick lands on the ammo group's loaded sibling, naming the entry this row is for; the
	//! ordinary pick path rebuilds from there, which moves the mark onto the row just clicked.
	protected void OnLoadedToggle(notnull RK29_MenuRowRef stamped)
	{
		RK29_ResolvedGroup g = m_Edit.Group(stamped.m_sGroup);
		if (!g)
			return;

		RK29_ResolvedGroup loaded = m_Edit.LoadedSiblingOf(g);
		if (!loaded)
			return;

		RK29_ResolvedEntry clicked = loaded.FindEntry(stamped.m_sEntry);
		if (!clicked)
			return;

		m_Edit.PickLoaded(loaded, clicked);
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnRowClicked(RK29_EMenuRowKind kind, RK29_MenuRowRef stamped, int button)
	{
		if (!stamped)
			return;

		switch (kind)
		{
			case RK29_EMenuRowKind.COUNT_MINUS: OnCountStep(stamped, -1); break;
			case RK29_EMenuRowKind.COUNT_PLUS: OnCountStep(stamped, 1); break;
			case RK29_EMenuRowKind.LOADED_TOGGLE: OnLoadedToggle(stamped); break;
		}
	}
}
