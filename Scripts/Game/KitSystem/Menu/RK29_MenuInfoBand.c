//------------------------------------------------------------------------------------------------
//! The right-hand band: weight, traits and saved kits.
//------------------------------------------------------------------------------------------------
class RK29_MenuInfoBand : RK29_MenuPanel
{
	protected static const ResourceName TRAIT_ROW_LAYOUT = "{AB29C0FFEEB22300}UI/KitSystem/RK29_TraitRow.layout";
	protected static const string TRAITS_HEADER = "TRAITS";
	protected static const string WEIGHT_HEADER = "WEIGHT";

	protected ref RK29_MenuSavedKits m_SavedKits = new RK29_MenuSavedKits();
	protected Widget m_wColInfo;

	//------------------------------------------------------------------------------------------------
	void Init(notnull RK29_LoadoutMenu menu, Widget colInfo)
	{
		Bind(menu);
		m_wColInfo = colInfo;
		m_SavedKits.Init(menu, menu.Root());
	}

	//------------------------------------------------------------------------------------------------
	RK29_MenuSavedKits SavedKits()
	{
		return m_SavedKits;
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		m_SavedKits.Release();
		ForgetRows();
		m_wColInfo = null;
	}

	//------------------------------------------------------------------------------------------------
	override void ForgetRows()
	{
		super.ForgetRows();
		m_SavedKits.ForgetRows();
	}

	//------------------------------------------------------------------------------------------------
	void BuildInfoPanel()
	{
		if (!m_wColInfo)
			return;

		m_SavedKits.LetGo();
		m_Menu.HoverTip().HideHoverTip();
		RK29_WidgetUtil.ClearChildren(m_wColInfo);
		ForgetRows();

		RK29_Kit kit = m_Edit.Kit();
		if (!kit)
			return;

		// first, so that it stands in the same place on every kit
		BuildWeightSection();

		RK29_ResolvedKit resolved = m_Edit.Resolved();
		if (resolved && resolved.m_Kit.m_aTraits)
			BuildTraitSection(resolved.m_Kit);

		// last, because it is the one section that grows
		m_SavedKits.Build(m_wColInfo, kit);
	}

	//------------------------------------------------------------------------------------------------
	//! Measured on the dressed body: adding up prefab weights got flares, the M72s and the radios wrong. So the
	//! body must already wear the current picks. No body, no row.
	protected void BuildWeightSection()
	{
		float total = RK29_KitWeight.LiveTotal(m_Menu.Mannequin().Body());
		if (total < 0)
			return;

		RK29_MenuRowKit.StampHeader(m_wColInfo, WEIGHT_HEADER);

		Widget row = GetGame().GetWorkspace().CreateWidgets(RK29_MenuRowKit.ROW_LAYOUT, m_wColInfo);
		if (!row)
			return;

		RK29_MenuRowKit.TrimRowColumns(row);
		RK29_WidgetUtil.SetText(row, "RowName", RK29_KitWeight.WeightLabel(total));

		// what did not fit is not in the number
		array<ResourceName> dropped = m_Menu.Mannequin().Dropped();
		if (!dropped || dropped.IsEmpty())
			return;

		TextWidget name = TextWidget.Cast(row.FindAnyWidget("RowName"));
		if (name)
			name.SetColor(UIColors.WARNING);
		// already one item a line: the tip must not break a long name
		Tip(row, OverflowTipOf(dropped), false, true);
	}

	//------------------------------------------------------------------------------------------------
	protected static string OverflowTipOf(notnull array<ResourceName> dropped)
	{
		array<string> lines = {};
		RK29_MenuWords.DroppedLines(dropped, lines);

		string text = "Does not fit:";
		foreach (string line : lines)
			text += "\n" + line;
		return text;
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildTraitSection(notnull RK29_KitStruct kit)
	{
		array<RK29_ETrait> shown = {};
		foreach (RK29_ETrait trait : kit.m_aTraits)
		{
			if (trait != RK29_ETrait.NONE && !shown.Contains(trait))
				shown.Insert(trait);
		}

		if (shown.IsEmpty())
			return;

		RK29_MenuRowKit.StampHeader(m_wColInfo, TRAITS_HEADER);

		foreach (RK29_ETrait entry : shown)
			StampTraitRow(entry);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampTraitRow(RK29_ETrait trait)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(TRAIT_ROW_LAYOUT, m_wColInfo);
		if (!row)
			return;

		RK29_WidgetUtil.SetText(row, "RowName", RK29_Traits.TitleOf(trait));

		// no words for it yet: its own name, or nothing would show on hover
		string description = RK29_Traits.DescriptionOf(trait);
		if (description == "")
			description = RK29_Traits.TitleOf(trait);

		Widget button = row.FindAnyWidget("RowButton");
		if (!button)
			button = row;
		Tip(button, description);

		ResourceName texture = RK29_Traits.IconOf(trait);
		if (texture == ResourceName.Empty)
			return;

		ImageWidget icon = ImageWidget.Cast(row.FindAnyWidget("RowIcon"));
		if (!icon)
			return;

		// a texture that did not load would show as a blank square
		icon.SetVisible(icon.LoadImageTexture(0, texture));
	}
}
