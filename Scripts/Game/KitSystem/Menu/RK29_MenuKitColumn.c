//------------------------------------------------------------------------------------------------
//! The menu's first column: the side's kits.
//------------------------------------------------------------------------------------------------
class RK29_MenuKitColumn : RK29_MenuPanel
{
	protected Widget m_wColumn;

	//------------------------------------------------------------------------------------------------
	void Init(notnull RK29_LoadoutMenu menu, Widget column)
	{
		Bind(menu);
		m_wColumn = column;
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		ForgetRows();
		m_wColumn = null;
	}

	//------------------------------------------------------------------------------------------------
	void Build()
	{
		if (!m_wColumn)
			return;

		RK29_WidgetUtil.ClearChildren(m_wColumn);
		ForgetRows();

		foreach (RK29_Kit kit : m_Edit.Kits())
		{
			Widget row = GetGame().GetWorkspace().CreateWidgets(RK29_MenuRowKit.ROW_LAYOUT, m_wColumn);
			if (!row)
				continue;

			RK29_MenuRowKit.TrimRowColumns(row);
			RK29_WidgetUtil.SetText(row, "RowName", kit.Label());
			Light(row, kit == m_Edit.Kit());

			ImageWidget icon = ImageWidget.Cast(row.FindAnyWidget("RowIcon"));
			if (icon)
				RK29_KitHud.SetKitIcon(kit, icon);

			RK29_MenuRowRef stamped = new RK29_MenuRowRef();
			stamped.m_Kit = kit;
			Attach(row, "RowButton", RK29_EMenuRowKind.CLASS_ROW, stamped);
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnRowClicked(RK29_EMenuRowKind kind, RK29_MenuRowRef stamped, int button)
	{
		if (stamped && stamped.m_Kit && m_Edit.SelectKit(stamped.m_Kit))
			m_Menu.OnKitChanged();
	}
}
