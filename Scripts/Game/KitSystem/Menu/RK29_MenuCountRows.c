//------------------------------------------------------------------------------------------------
//! A counted group's rows: a stepper each, the mark on the round the gun starts loaded with, and the load
//! order of a gun that offers one under them.
//------------------------------------------------------------------------------------------------
class RK29_MenuCountRows : RK29_MenuStepperPanel
{
	protected static const ResourceName COUNT_ROW_LAYOUT = "{AB29C0FFEEB21500}UI/KitSystem/RK29_CountRow.layout";

	//! The gray the layout authors.
	protected static const ref Color LOADED_IDLE = UIColors.NEUTRAL_ACTIVE_STANDBY;

	//! The mark on a row the kit carries none of. RK29_LoadedChamber.SeatedLoadedEntry moves the mark off such a
	//! row unless the player asked for an empty gun or carries nothing for it, so it always means the gun starts
	//! empty.
	protected static const ref Color LOADED_EMPTY = UIColors.WARNING;

	//! The hover tip draws the supplies icon after this.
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

		// before the return: a grayed row keeps its marks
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

		// on a pinned row too: which magazine the gun starts with is a separate choice
		StampLoadedToggle(row, loadedGroup, isLoaded, current, stamped);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampCountSteppers(notnull Widget row, notnull RK29_ResolvedGroup g,
		notnull RK29_ResolvedEntry e, int current, int spend, notnull RK29_MenuRowRef stamped)
	{
		DimStepper(row, "BtnMinus", current > e.Floor());
		DimStepper(row, "BtnPlus", CanAddOne(g, e, current, spend));

		Attach(row, "BtnMinus", RK29_EMenuRowKind.COUNT_MINUS, stamped);
		Attach(row, "BtnPlus", RK29_EMenuRowKind.COUNT_PLUS, stamped);

		Tip(row.FindAnyWidget("BtnMinus"), RK29_MenuWords.MinusTipOf(e));

		// the row's own maximum first: a bigger budget would not help there
		Widget plus = row.FindAnyWidget("BtnPlus");
		if (current < e.Ceiling() && BudgetBlocksAdd(g, e, spend))
			Tip(plus, TIP_EXCEEDS_ALLOWED, true);
		else
			Tip(plus, RK29_MenuWords.PlusTipOf(e));
	}

	//------------------------------------------------------------------------------------------------
	protected static bool CanAddOne(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		int current, int spend)
	{
		if (current >= e.Ceiling())
			return false;

		return !BudgetBlocksAdd(g, e, spend);
	}

	//------------------------------------------------------------------------------------------------
	//! Apart from CanAddOne, so that the tip can name the bound that stops the row.
	protected static bool BudgetBlocksAdd(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		int spend)
	{
		return g.OverBudget(spend + e.m_iCost);
	}

	//------------------------------------------------------------------------------------------------
	//! The wrappers, not the buttons in them: with only the buttons hidden their width stays empty.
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
	//! For one row, as the next one may be adjustable. A group with nothing to change has its lock on the
	//! caption.
	protected static void ShowPinnedLock(notnull Widget row)
	{
		RK29_WidgetUtil.RevealPair(row, "LockBox", "LockIcon", true);
	}

	//------------------------------------------------------------------------------------------------
	//! Lit on the entry the gun starts with. Without a loaded group there is no mark; with one answer in it, the
	//! mark cannot be clicked.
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

		// only this case is painted: the row is new, with the layout's amber
		if (isLoaded && count <= 0)
		{
			ImageWidget plate = ImageWidget.Cast(row.FindAnyWidget("LoadedBg"));
			if (plate)
				plate.SetColor(LOADED_EMPTY);
		}

		// the layout's gray cannot be read on the lit plate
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
	//! The bounds have to hold here: a group whose picks go over its budget is issued at its defaults.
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
