//------------------------------------------------------------------------------------------------
//! The load order under a gun's shells: the switch between one round throughout and an order of its own, a row
//! for each run of one shell, and the shells the order asks for and the kit lacks.
//------------------------------------------------------------------------------------------------
class RK29_MenuLoadOrder : RK29_MenuStepperPanel
{
	protected static const ResourceName RUN_ROW_LAYOUT = "{AB29C0FFEEC2A000}UI/KitSystem/RK29_RunRow.layout";
	protected static const ResourceName ADD_ROW_LAYOUT = "{AB29C0FFEEC2A0A0}UI/KitSystem/RK29_AddRow.layout";
	protected static const ResourceName WARNING_IMAGESET = "{2EFEA2AF1F38E7F0}UI/Textures/Icons/icons_wrapperUI-64.imageset";
	protected static const string LOAD_ORDER_CAPTION = "Load order";
	protected static const string LOAD_ORDER_UNIFORM = "Uniform";
	protected static const string LOAD_ORDER_CUSTOM = "Custom";

	//------------------------------------------------------------------------------------------------
	void Build(notnull Widget column, notnull RK29_LoadOrderEdit order)
	{
		StampSwitch(column, order);
		if (!order.m_bCustom)
			return;

		string open = m_Menu.Detail().OpenAttachmentGroup();
		RK29_ResolvedGroup g = order.Group();
		foreach (int run, RK29_LoadRun each : order.m_aRuns)
		{
			StampRunRow(column, order, run);
			if (open == RK29_LoadOrder.RunPickId(g.m_sId, run))
				StampRunShells(column, g, run, each.m_sEntry);
		}

		StampRunAdd(column, order);
		StampRunShortfall(column, order);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampSwitch(notnull Widget column, notnull RK29_LoadOrderEdit order)
	{
		string state = LOAD_ORDER_UNIFORM;
		if (order.m_bCustom)
			state = LOAD_ORDER_CUSTOM;

		Widget header = RK29_MenuRowKit.StampActionHeader(column, "",
			LOAD_ORDER_CAPTION + ": " + state);
		if (!header)
			return;

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(order.Group().m_sId);
		Attach(header, "HeaderAction", RK29_EMenuRowKind.LOAD_ORDER_SWITCH, stamped);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampRunRow(notnull Widget column, notnull RK29_LoadOrderEdit order, int run)
	{
		RK29_ResolvedGroup g = order.Group();
		array<ref RK29_LoadRun> runs = order.m_aRuns;
		RK29_LoadRun each = runs[run];
		RK29_ResolvedEntry e = g.FindEntry(each.m_sEntry);
		if (!e)
			return;

		Widget row = GetGame().GetWorkspace().CreateWidgets(RUN_ROW_LAYOUT, column);
		if (!row)
			return;

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId, each.m_sEntry, run);

		RK29_WidgetUtil.SetText(row, "RunIndex", (run + 1).ToString());
		RK29_WidgetUtil.SetText(row, "RowName", e.Label());
		StampCountRowPicture(row, e);
		RK29_MenuRowKit.ShowMoreHint(row, order.ShellChoices() - 1);
		Attach(row, "RunShell", RK29_EMenuRowKind.ATTACHMENT_FOLD, stamped);

		if (!RK29_LoadOrder.IsLeadRun(runs, run))
		{
			StampCountCell(row, RK29_LoadOrder.RestLength(runs, order.m_iCapacity), true, stamped);

			array<string> unused = {"BtnRemove", "BtnMinus", "BtnPlus"};
			foreach (string name : unused)
			{
				Widget button = row.FindAnyWidget(name);
				if (button)
					button.SetVisible(false);
			}
			return;
		}

		int max = order.MaxOf(run);
		StampCountCell(row, each.m_iLength, false, stamped);
		DimStepper(row, "BtnMinus", each.m_iLength > 1);
		DimStepper(row, "BtnPlus", each.m_iLength < max);

		Attach(row, "BtnMinus", RK29_EMenuRowKind.COUNT_MINUS, stamped);
		Attach(row, "BtnPlus", RK29_EMenuRowKind.COUNT_PLUS, stamped);
		Attach(row, "BtnRemove", RK29_EMenuRowKind.RUN_REMOVE, stamped);

		Tip(row.FindAnyWidget("BtnMinus"), "Min: 1");
		Tip(row.FindAnyWidget("BtnPlus"), "Max: " + max.ToString());
	}

	//------------------------------------------------------------------------------------------------
	protected void StampRunShells(notnull Widget column, notnull RK29_ResolvedGroup g, int run, string current)
	{
		array<RK29_ResolvedEntry> rows = {};
		RK29_RowList.Collect(g, rows);
		foreach (RK29_ResolvedEntry e : rows)
		{
			if (!RK29_LoadOrder.IsRunShell(e))
				continue;

			Widget row = RK29_MenuRowKit.StampSlimRow(column, "");
			if (!row)
				continue;

			RK29_WidgetUtil.SetText(row, "RowName", e.Label());
			RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId, e.m_sId, run);
			Light(row, e.m_sId == current);
			Attach(row, "RowButton", RK29_EMenuRowKind.DETAIL_ENTRY, stamped);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StampRunAdd(notnull Widget column, notnull RK29_LoadOrderEdit order)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(ADD_ROW_LAYOUT, column);
		if (!row)
			return;

		if (!RK29_LoadOrder.CanAddRun(order.m_aRuns, order.m_iCapacity))
		{
			Widget button = row.FindAnyWidget("BtnAdd");
			if (!button)
				return;

			button.SetOpacity(BLOCKED_DIM);
			SCR_ModularButtonComponent comp = SCR_ModularButtonComponent.FindComponent(button);
			if (comp)
				comp.IgnoreStandardInputs(true);
			return;
		}

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(order.Group().m_sId);
		Attach(row, "BtnAdd", RK29_EMenuRowKind.RUN_ADD, stamped);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampRunShortfall(notnull Widget column, notnull RK29_LoadOrderEdit order)
	{
		array<string> lines = {};
		order.Shortfalls(lines);
		if (lines.IsEmpty())
			return;

		string text;
		foreach (int i, string line : lines)
		{
			if (i > 0)
				text += " | ";
			text += line;
		}

		Widget row = RK29_MenuRowKit.StampSlimRow(column, "");
		if (!row)
			return;

		RK29_WidgetUtil.SetText(row, "RowName", text);
		RK29_MenuRowKit.MuteRowButtons(row);

		ImageWidget icon = ImageWidget.Cast(row.FindAnyWidget("RowIcon"));
		if (!icon)
			return;

		icon.LoadImageFromSet(0, WARNING_IMAGESET, "warning");
		icon.SetSize(18, 18);
		icon.SetVisible(true);
	}

	//------------------------------------------------------------------------------------------------
	//! The order a click or a typed length is for, null where the gun has none.
	protected RK29_LoadOrderEdit OrderOf(notnull RK29_MenuRowRef stamped)
	{
		RK29_LoadOrderEdit order = RK29_LoadOrderEdit.Of(m_Edit, m_Edit.Group(stamped.m_sGroup));
		if (!order || !order.m_bCustom)
			return null;
		return order;
	}

	//------------------------------------------------------------------------------------------------
	protected void Commit(notnull RK29_LoadOrderEdit order)
	{
		order.Write();
		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFold(notnull RK29_MenuRowRef stamped)
	{
		string fold = RK29_LoadOrder.RunPickId(stamped.m_sGroup, stamped.m_iRun);
		if (m_Menu.Detail().OpenAttachmentGroup() == fold)
			fold = "";
		m_Menu.Detail().SetOpenAttachmentGroup(fold);
		m_Menu.Detail().BuildDetail();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnSwitch(notnull RK29_MenuRowRef stamped)
	{
		RK29_LoadOrderEdit order = RK29_LoadOrderEdit.Of(m_Edit, m_Edit.Group(stamped.m_sGroup));
		if (!order || !order.Switch())
			return;

		m_Menu.Detail().SetOpenAttachmentGroup("");
		Commit(order);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnAdd(notnull RK29_MenuRowRef stamped)
	{
		RK29_LoadOrderEdit order = OrderOf(stamped);
		if (!order || !RK29_LoadOrder.CanAddRun(order.m_aRuns, order.m_iCapacity))
			return;

		RK29_LoadOrder.AddRun(order.Group(), order.m_aRuns);
		m_Menu.Detail().SetOpenAttachmentGroup("");
		Commit(order);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRemove(notnull RK29_MenuRowRef stamped)
	{
		RK29_LoadOrderEdit order = OrderOf(stamped);
		if (!order || !RK29_LoadOrder.IsLeadRun(order.m_aRuns, stamped.m_iRun))
			return;

		order.m_aRuns.RemoveOrdered(stamped.m_iRun);
		m_Menu.Detail().SetOpenAttachmentGroup("");
		Commit(order);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnShellPicked(notnull RK29_MenuRowRef stamped)
	{
		RK29_LoadOrderEdit order = OrderOf(stamped);
		if (!order || !order.m_aRuns.IsIndexValid(stamped.m_iRun)
			|| !RK29_LoadOrder.IsRunShell(order.Group().FindEntry(stamped.m_sEntry)))
			return;

		RK29_LoadRun picked = order.m_aRuns[stamped.m_iRun];
		picked.m_sEntry = stamped.m_sEntry;
		if (RK29_LoadOrder.IsLeadRun(order.m_aRuns, stamped.m_iRun))
			picked.m_iLength = Math.MinInt(picked.m_iLength, order.MaxOf(stamped.m_iRun));

		m_Menu.Detail().SetOpenAttachmentGroup("");
		Commit(order);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnStep(notnull RK29_MenuRowRef stamped, int step)
	{
		RK29_LoadOrderEdit order = OrderOf(stamped);
		if (!order || !RK29_LoadOrder.IsLeadRun(order.m_aRuns, stamped.m_iRun))
			return;

		RK29_LoadRun each = order.m_aRuns[stamped.m_iRun];
		int next = Stepped(each.m_iLength, step, 1, order.MaxOf(stamped.m_iRun));
		if (next == each.m_iLength)
			return;

		each.m_iLength = next;
		Commit(order);
	}

	//------------------------------------------------------------------------------------------------
	override void OnTyped(notnull EditBoxWidget edit, RK29_MenuRowRef stamped)
	{
		RK29_LoadOrderEdit order = OrderOf(stamped);
		if (!order || !RK29_LoadOrder.IsLeadRun(order.m_aRuns, stamped.m_iRun))
			return;

		RK29_LoadRun each = order.m_aRuns[stamped.m_iRun];
		int next = TypedCount(edit, each.m_iLength, 1, order.MaxOf(stamped.m_iRun));
		if (next == each.m_iLength)
			return;

		each.m_iLength = next;
		order.Write();
		m_Menu.QueuePickChanged();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnRowClicked(RK29_EMenuRowKind kind, RK29_MenuRowRef stamped, int button)
	{
		if (!stamped)
			return;

		switch (kind)
		{
			case RK29_EMenuRowKind.LOAD_ORDER_SWITCH: OnSwitch(stamped); break;
			case RK29_EMenuRowKind.ATTACHMENT_FOLD: OnFold(stamped); break;
			case RK29_EMenuRowKind.DETAIL_ENTRY: OnShellPicked(stamped); break;
			case RK29_EMenuRowKind.COUNT_MINUS: OnStep(stamped, -1); break;
			case RK29_EMenuRowKind.COUNT_PLUS: OnStep(stamped, 1); break;
			case RK29_EMenuRowKind.RUN_ADD: OnAdd(stamped); break;
			case RK29_EMenuRowKind.RUN_REMOVE: OnRemove(stamped); break;
		}
	}
}
