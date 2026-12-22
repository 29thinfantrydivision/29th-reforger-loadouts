//------------------------------------------------------------------------------------------------
//! The right-hand band: weight, traits and saved kits. The only column that is about the player as
//! well as the kit, and the only one holding a store of its own - the preset staleness cache.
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

	//============================================================================================
	// Kit info
	//============================================================================================
	//------------------------------------------------------------------------------------------------
	//! The band on the right of the columns: weight, then traits, then saved kits. Weight is the sum
	//! of the current picks, so the whole band is rebuilt from AfterPickChanged as well as on a kit
	//! change, and it leads so it does not ride below a trait list of varying length. Each section
	//! stamps nothing when it has nothing to say, header included.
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

		// Weight first: it pins the one number that moves on every pick to the top of the band, where it
		// stands in the same place on every kit
		BuildWeightSection();

		RK29_ResolvedKit resolved = m_Edit.Resolved();
		if (resolved && resolved.m_Kit.m_aTraits)
			BuildTraitSection(resolved.m_Kit);

		// Last, and below traits: the only section about the player rather than the kit, and the only one
		// that grows - a band whose top half moved would put weight somewhere new on every save
		m_SavedKits.Build(m_wColInfo, kit);
	}

	//------------------------------------------------------------------------------------------------
	//! What the kit weighs, as one plain row; stated, never asked. It is a measurement, not a sum:
	//! pricing each prefab and adding the buckets up got flares, the M72 family and the radios wrong.
	//! RK29_KitWeight.LiveTotal asks the dressed preview body vanilla's own
	//! GetTotalWeightOfAllStorages. Order is load-bearing: the body must already wear the current
	//! picks. No body means no row, header included; reading low by one item's mass is a dress fault.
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

		// the number is what fits; anything the dress could not place is not in it, so the row goes
		// red and names the overflow until the picks fit again
		array<ResourceName> dropped = m_Menu.Mannequin().Dropped();
		if (!dropped || dropped.IsEmpty())
			return;

		TextWidget name = TextWidget.Cast(row.FindAnyWidget("RowName"));
		if (name)
			name.SetColor(UIColors.WARNING);
		// one item per line as authored: a long round name must not be cut by the tip's budget
		Tip(row, OverflowTipOf(dropped), false, true);
	}

	//------------------------------------------------------------------------------------------------
	//! "Does not fit:" then one "2x Bandage" line per item name, in drop order.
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
	//! NONE is the enum's "unset" rather than a qualification, so it is counted out before the header
	//! is stamped: a kit whose only entry is NONE has no traits to caption.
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
	//! One trait, stated and never asked - no click handler, no bookkeeping slot. What it carries is
	//! hover text saying what the qualification does, the one thing the name alone cannot say. The
	//! tip hangs on the row's own button, the deepest widget the cursor answers with here.
	protected void StampTraitRow(RK29_ETrait trait)
	{
		Widget row = GetGame().GetWorkspace().CreateWidgets(TRAIT_ROW_LAYOUT, m_wColInfo);
		if (!row)
			return;

		RK29_WidgetUtil.SetText(row, "RowName", RK29_Traits.TitleOf(trait));

		// a trait this menu has no words for yet still gets a tip naming itself - a hover answered with
		// nothing reads as text that failed to load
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

		// a texture that failed to load must leave RowIcon hidden rather than show a blank square -
		// SCR_FactionPlayerList makes the same pair of moves on its own icons
		icon.SetVisible(icon.LoadImageTexture(0, texture));
	}
}
