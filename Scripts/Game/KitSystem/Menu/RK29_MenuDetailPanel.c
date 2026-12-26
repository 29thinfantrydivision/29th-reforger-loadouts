//------------------------------------------------------------------------------------------------
//! The detail band: the open tile's entries, as a panel for a gun, garment or gear set, as a list to pick one
//! from, or as counted rows. The tile column says which group is open, this panel what is unfolded in it.
//------------------------------------------------------------------------------------------------
class RK29_MenuDetailPanel : RK29_MenuPanel
{
	protected static const string WEAPON_HEADER = "CHANGE WEAPON";
	protected static const string ALL_FILTERED_OUT = "No guns shown. Switch Badge or Donor on.";

	protected ref RK29_MenuCountRows m_Counts = new RK29_MenuCountRows();
	protected ref RK29_GunFilter m_GunFilter = new RK29_GunFilter();
	protected Widget m_wColDetail;
	protected ScrollLayoutWidget m_wDetailScroll;
	protected TextWidget m_wDetailTitle;
	protected Widget m_wDetailTitleBand;
	protected string m_sShownPanel;
	protected bool m_bScrollTopPending;

	//! "" = none, and the mannequin shows.
	protected string m_sOpenGroup;

	//! The weapon tile that is lit, "" = none.
	protected string m_sSelectedWeaponGroup;

	//! The gun, garment or gear set's own list is open, in place of what it brings.
	protected bool m_bHostListOpen;

	//! The one list unfolded in the panel, "" = none. Also holds a version pick (RK29_MenuRowKit.VersionFoldId)
	//! or a run of a load order (RK29_LoadOrder.RunPickId).
	protected string m_sOpenAttachmentGroup;

	//------------------------------------------------------------------------------------------------
	override void Bind(notnull RK29_LoadoutMenu menu)
	{
		super.Bind(menu);
		m_Counts.Bind(menu);
	}

	//------------------------------------------------------------------------------------------------
	override void ForgetRows()
	{
		super.ForgetRows();
		m_Counts.ForgetRows();
	}

	//------------------------------------------------------------------------------------------------
	void Init(notnull RK29_LoadoutMenu menu, Widget colDetail, ScrollLayoutWidget detailScroll,
		TextWidget detailTitle, Widget titleBand)
	{
		Bind(menu);
		m_wColDetail = colDetail;
		m_wDetailScroll = detailScroll;
		m_wDetailTitle = detailTitle;
		m_wDetailTitleBand = titleBand;
		m_GunFilter.Load();
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		GetGame().GetCallqueue().Remove(SettleDetailScroll);

		ForgetRows();

		m_wColDetail = null;
		m_wDetailScroll = null;
		m_wDetailTitle = null;
		m_wDetailTitleBand = null;
	}

	//------------------------------------------------------------------------------------------------
	string OpenGroup()
	{
		return m_sOpenGroup;
	}

	//------------------------------------------------------------------------------------------------
	void SetOpenGroup(string groupId)
	{
		m_sOpenGroup = groupId;
	}

	//------------------------------------------------------------------------------------------------
	string SelectedWeaponGroup()
	{
		return m_sSelectedWeaponGroup;
	}

	//------------------------------------------------------------------------------------------------
	void SetSelectedWeaponGroup(string groupId)
	{
		m_sSelectedWeaponGroup = groupId;
	}

	//------------------------------------------------------------------------------------------------
	void ClearFold()
	{
		m_sOpenGroup = "";
		ClearInnerFold();
	}

	//------------------------------------------------------------------------------------------------
	string OpenAttachmentGroup()
	{
		return m_sOpenAttachmentGroup;
	}

	//------------------------------------------------------------------------------------------------
	void SetOpenAttachmentGroup(string groupId)
	{
		m_sOpenAttachmentGroup = groupId;
	}

	//------------------------------------------------------------------------------------------------
	void ClearInnerFold()
	{
		m_bHostListOpen = false;
		m_sOpenAttachmentGroup = "";
	}

	//------------------------------------------------------------------------------------------------
	void ShowAllGunTypes()
	{
		m_GunFilter.PickAllTypes();
	}

	//------------------------------------------------------------------------------------------------
	void BuildDetail()
	{
		if (!m_wColDetail)
			return;

		string panel = string.Format("%1|%2", m_sOpenGroup, m_bHostListOpen);
		if (panel != m_sShownPanel)
		{
			m_sShownPanel = panel;
			m_bScrollTopPending = true;
			if (m_wDetailScroll)
				m_wDetailScroll.SetSliderPos(0, 0);
		}

		GetGame().GetCallqueue().Remove(SettleDetailScroll);
		GetGame().GetCallqueue().CallLater(SettleDetailScroll, 0, false);

		m_Menu.HoverTip().HideHoverTip();
		RK29_WidgetUtil.ClearChildren(m_wColDetail);
		ForgetRows();

		if (m_sOpenGroup == "")
		{
			SetDetailTitle("");
			m_Menu.Mannequin().RevealMannequin();
			return;
		}

		m_Menu.Mannequin().ShowMannequin(false);

		RK29_ResolvedGroup g = m_Edit.Group(m_sOpenGroup);
		if (!g)
		{
			SetDetailTitle("");
			return;
		}

		// this panel names itself
		if (g.m_sOwnerWeapon == "" && g.IsWeaponGroup())
		{
			SetDetailTitle("");
			BuildWeaponPanel(g);
			return;
		}

		// a panel and not a list, so that its versions and what sits on it can be picked. One that holds nothing
		// but a version pick has no caption of its own, so that one gets the title
		if (OpensAsGarmentPanel(g))
		{
			string title;
			if (g.RowCount() < 2
				&& !RK29_MenuRowKit.SlotHostsAttachment(m_Edit.Groups(), g.m_sWornSlot))
				title = g.m_sDisplayName;

			SetDetailTitle(title);
			BuildGarmentPanel(g);
			return;
		}

		if (g.IsGearSetPick())
		{
			SetDetailTitle("");
			BuildGearSetPanel(g);
			return;
		}

		// nothing else names these rows
		if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
		{
			SetDetailTitle(g.m_sDisplayName);
			BuildExclusiveDetail(g);
			return;
		}

		// the header right under it has the same name
		SetDetailTitle("");
		StampCountedHeader(g);
		m_Counts.Build(m_wColDetail, g);
	}

	//------------------------------------------------------------------------------------------------
	protected void SettleDetailScroll()
	{
		if (!m_wDetailScroll || m_Menu.IsTornDown())
			return;

		if (m_bScrollTopPending)
		{
			m_bScrollTopPending = false;
			m_wDetailScroll.SetSliderPos(0, 0);
			return;
		}

		float x, y;
		m_wDetailScroll.GetSliderPos(x, y);
		m_wDetailScroll.SetSliderPos(0, 0);
		m_wDetailScroll.SetSliderPos(x, y);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampCountedHeader(notnull RK29_ResolvedGroup g)
	{
		RK29_EHeaderFlags flags;
		RK29_HeaderSupply supply;
		string caption = CountedHeaderCaption(g, flags, supply);
		RK29_MenuRowKit.StampHeader(m_wColDetail, caption, flags, supply);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetDetailTitle(string title)
	{
		if (m_wDetailTitle)
			m_wDetailTitle.SetText(title);

		if (m_wDetailTitleBand)
			m_wDetailTitleBand.SetVisible(title != "");
	}

	//------------------------------------------------------------------------------------------------
	//! The gun's tile and everything the gun brings, or the open list of guns in their place.
	protected void BuildWeaponPanel(notnull RK29_ResolvedGroup g)
	{
		if (m_bHostListOpen && g.RowCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, WEAPON_HEADER);
			BuildGunList(g);
			return;
		}

		// with one answer there is nothing to change, so neither caption nor tile
		if (g.RowCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, WEAPON_HEADER);
			StampFoldTile(g, RK29_MenuWords.GunNameOf(m_Edit.Answer(g)), RK29_MenuWords.PictureOf(m_Edit.Answer(g)),
				RK29_EMenuRowKind.HOST_FOLD, false, false);
		}

		StampVersionChoice(g);

		string weaponId = m_Edit.GunOf(g);
		if (weaponId == "")
			return;

		StampOwnedGroups(weaponId);
	}

	//------------------------------------------------------------------------------------------------
	protected bool OpensAsGarmentPanel(notnull RK29_ResolvedGroup g)
	{
		if (!g.IsClothingGroup())
			return false;

		return RK29_MenuRowKit.SlotHostsAttachment(m_Edit.Groups(), g.m_sWornSlot)
			|| g.FoldsVersions();
	}

	//------------------------------------------------------------------------------------------------
	//! As BuildWeaponPanel, but by slot: what sits on a garment stays when the garment is swapped.
	protected void BuildGarmentPanel(notnull RK29_ResolvedGroup g)
	{
		string caption = "CHANGE " + RK29_MenuRowKit.Upper(g.m_sDisplayName);

		if (m_bHostListOpen && g.RowCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			BuildExclusiveDetail(g);
			return;
		}

		if (g.RowCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			StampFoldTile(g, m_Edit.AnswerText(g), RK29_MenuWords.PictureOf(m_Edit.Answer(g)),
				RK29_EMenuRowKind.HOST_FOLD, false, false);
		}

		StampVersionChoice(g);
		StampHostedGroups(g.m_sWornSlot);
	}

	//------------------------------------------------------------------------------------------------
	//! As BuildWeaponPanel: the set's tile, its variant, then its groups in the order the set's definition has.
	protected void BuildGearSetPanel(notnull RK29_ResolvedGroup g)
	{
		string caption = "CHANGE " + RK29_MenuRowKit.Upper(g.m_sDisplayName);

		if (m_bHostListOpen && g.AnswerCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			BuildExclusiveDetail(g);
			return;
		}

		RK29_ResolvedEntry chosen = m_Edit.Answer(g);
		if (g.AnswerCount() > 1)
		{
			RK29_MenuRowKit.StampHeader(m_wColDetail, caption);
			StampFoldTile(g, RK29_MenuWords.NameOf(chosen), RK29_MenuWords.PictureOf(m_Edit.Answer(g)),
				RK29_EMenuRowKind.HOST_FOLD, false, false);
		}

		if (!chosen)
			return;

		RK29_ResolvedGroup variants = m_Edit.VariantChoiceOf(chosen.m_sId);
		if (variants)
			StampOwnedChoice(variants);

		RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(chosen.m_Def);
		if (!gearSet)
			return;

		array<string> ids = {};
		gearSet.CollectGroupIds(ids, false);
		foreach (string id : ids)
		{
			// not offered: the variant, the kit or the side rules it out
			RK29_ResolvedGroup setGroup = m_Edit.Group(id);
			if (!setGroup || setGroup.m_sOwnerGearSet != chosen.m_sId)
				continue;

			if (setGroup.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
			{
				StampCountedHeader(setGroup);
				m_Counts.Build(m_wColDetail, setGroup);
				continue;
			}

			// with one answer too, unlike a gun's part: this is the only place that lists what the set issues
			if (setGroup.AnswerCount() > 0)
				StampOwnedChoice(setGroup);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A part the garment refuses stays on screen with every row blocked: this is the panel where the garment
	//! that would take it is picked.
	protected void StampHostedGroups(string garmentSlot)
	{
		foreach (RK29_ResolvedGroup g : m_Edit.Groups())
		{
			if (!g || !g.IsGarmentAttachmentGroup() || g.m_sGarmentSlot != garmentSlot)
				continue;

			if (g.AnswerCount() < 2 && !g.IsRefusedByHost())
				continue;

			StampOwnedChoice(g);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The tile of a closed list: its current answer, and "+N more" to say that it opens.
	protected void StampFoldTile(notnull RK29_ResolvedGroup g, string label, ResourceName prefab,
		RK29_EMenuRowKind kind, bool magnifiedBadge, bool showZoom)
	{
		Widget row = RK29_MenuRowKit.StampTile(m_wColDetail, label);
		if (!row)
			return;

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId);

		// the label of a part the garment refuses is the reason, not an answer
		if (!g.IsRefusedByHost())
			ShowEntryMarks(row, m_Edit.Answer(g));

		RK29_MenuRowKit.FillPreview(row, prefab);
		RK29_MenuRowKit.FillGearSetIcon(row, m_Edit.Answer(g));
		RK29_MenuRowKit.ShowMoreHint(row, g.RowCount() - 1);

		if (magnifiedBadge)
			RK29_MenuRowKit.ShowMagnifiedBadge(row, "RowMagIcon");

		if (showZoom)
			RK29_MenuRowKit.ShowZoomText(row, prefab);

		Attach(row, "RowButton", kind, stamped);
	}

	//------------------------------------------------------------------------------------------------
	//! The gun's parts, then its other pick-one groups, then its counted ones, each in the offer's order. The
	//! loaded magazine has no section: it is the LOADED mark on the count rows.
	protected void StampOwnedGroups(string weaponId)
	{
		array<RK29_ResolvedGroup> seats = {};
		array<RK29_ResolvedGroup> choices = {};
		array<RK29_ResolvedGroup> counted = {};

		foreach (RK29_ResolvedGroup g : m_Edit.Groups())
		{
			if (!g || g.m_sOwnerWeapon != weaponId)
				continue;

			if (g.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
			{
				counted.Insert(g);
				continue;
			}

			if (g.m_bLoaded)
				continue;

			// a part another pick rules out stays, grayed with its reason
			bool ruledOut = g.IsAttachmentGroup() && g.HasBlockedEntry();
			if (g.AnswerCount() < 2 && !ruledOut)
				continue;

			if (g.IsAttachmentGroup())
				seats.Insert(g);
			else
				choices.Insert(g);
		}

		foreach (RK29_ResolvedGroup seat : seats)
			StampOwnedChoice(seat);

		foreach (RK29_ResolvedGroup choice : choices)
			StampOwnedChoice(choice);

		foreach (RK29_ResolvedGroup count : counted)
		{
			StampCountedHeader(count);
			m_Counts.Build(m_wColDetail, count);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StampOwnedChoice(notnull RK29_ResolvedGroup g)
	{
		RK29_MenuRowKit.StampHeader(m_wColDetail, g.m_sDisplayName);

		if (m_sOpenAttachmentGroup == g.m_sId)
		{
			BuildExclusiveDetail(g);
			return;
		}

		RK29_ResolvedEntry chosen = m_Edit.Answer(g);

		// "None" would say the player chose none, where the garment cannot take one
		string label = m_Edit.AnswerText(g);
		if (g.IsRefusedByHost())
			label = RK29_MenuWords.HostIncompatibleOf(m_Edit.Groups(), g);

		StampFoldTile(g, label, RK29_MenuWords.PictureOf(chosen),
			RK29_EMenuRowKind.ATTACHMENT_FOLD,
			chosen && g.IsMagnified(chosen),
			chosen != null && g.m_bIsOpticsPoint);

		StampVersionChoice(g);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampVersionChoice(notnull RK29_ResolvedGroup g)
	{
		RK29_ResolvedEntry chosen = m_Edit.Answer(g);
		if (!chosen)
			return;

		array<RK29_ResolvedEntry> versions = {};
		RK29_Versions.VersionsIn(g, chosen, versions);
		if (versions.Count() < 2)
			return;

		RK29_MenuRowKit.StampHeader(m_wColDetail,
			RK29_Versions.HeadingOf(chosen));

		if (m_sOpenAttachmentGroup == RK29_MenuRowKit.VersionFoldId(g.m_sId))
		{
			foreach (RK29_ResolvedEntry e : versions)
				StampEntryRow(g, e, chosen, VersionLabelIn(g, e));

			return;
		}

		Widget row = RK29_MenuRowKit.StampTile(m_wColDetail, VersionLabelIn(g, chosen));
		if (!row)
			return;

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId);
		stamped.m_bVersions = true;

		RK29_MenuRowKit.FillPreview(row, chosen.Picture());
		RK29_MenuRowKit.ShowMoreHint(row, versions.Count() - 1);
		Attach(row, "RowButton", RK29_EMenuRowKind.ATTACHMENT_FOLD, stamped);
	}

	//------------------------------------------------------------------------------------------------
	protected string VersionLabelIn(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e)
	{
		string name = RK29_Versions.NameOf(e);
		if (name != "")
			return name;

		return e.Label();
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildGunList(notnull RK29_ResolvedGroup g)
	{
		array<RK29_ResolvedEntry> rows = {};
		CollectRows(g, rows);

		if (RK29_GunFilter.IsNeeded(rows))
		{
			StampGunFilter(g, rows);
			m_GunFilter.Keep(rows);
			if (rows.IsEmpty())
				RK29_MenuRowKit.StampHeader(m_wColDetail, ALL_FILTERED_OUT);
		}

		StampRows(g, rows);
	}

	//------------------------------------------------------------------------------------------------
	protected void StampGunFilter(notnull RK29_ResolvedGroup g, notnull array<RK29_ResolvedEntry> rows)
	{
		Widget bar = RK29_MenuRowKit.StampGunFilterBar(m_wColDetail);
		if (!bar)
			return;

		int listedTypes = RK29_GunFilter.TypesIn(rows);
		bool severalTypes = RK29_GunFilter.HasSeveralTypes(rows);
		if (severalTypes)
			StampGunFilterButton(bar, g, "All", RK29_GunFilter.CountTypes(rows), RK29_EGunCategory.NONE,
				listedTypes, m_GunFilter.AreAllTypesShown(listedTypes));

		array<RK29_EGunCategory> categories = {};
		RK29_GunFilter.CategoriesIn(rows, categories);

		bool gapBefore = severalTypes;
		foreach (RK29_EGunCategory category : categories)
		{
			bool mark = RK29_GunFilter.IsMark(category);
			if (!mark && !severalTypes)
				continue;

			bool lit = m_GunFilter.IsTypeLit(category, listedTypes);
			if (mark)
				lit = m_GunFilter.IsMarkShown(category);

			StampGunFilterButton(bar, g, RK29_GunFilter.NameOf(category),
				RK29_GunFilter.CountOf(rows, category), category, listedTypes, lit, mark && gapBefore);
			if (mark)
				gapBefore = false;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StampGunFilterButton(notnull Widget bar, notnull RK29_ResolvedGroup g, string label,
		int count, RK29_EGunCategory category, int listedTypes, bool lit, bool gapBefore = false)
	{
		Widget button = RK29_MenuRowKit.StampGunFilterButton(bar, label + " (" + count + ")", gapBefore);
		if (!button)
			return;

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId);
		stamped.m_eGunCategory = category;
		stamped.m_iListedGunTypes = listedTypes;

		Light(button, lit, "FilterButton", "FilterBg");
		Attach(button, "FilterButton", RK29_EMenuRowKind.GUN_FILTER, stamped);
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildExclusiveDetail(notnull RK29_ResolvedGroup g)
	{
		array<RK29_ResolvedEntry> rows = {};
		CollectRows(g, rows);
		StampRows(g, rows);
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectRows(notnull RK29_ResolvedGroup g, notnull array<RK29_ResolvedEntry> outRows)
	{
		RK29_RowList.Collect(g, outRows);
		RK29_Versions.Collapse(outRows, m_Edit.Answer(g));
	}

	//------------------------------------------------------------------------------------------------
	protected void StampRows(notnull RK29_ResolvedGroup g, notnull array<RK29_ResolvedEntry> rows)
	{
		RK29_ResolvedEntry current = m_Edit.Answer(g);

		StampNoneRow(g, current);

		foreach (RK29_ResolvedEntry e : rows)
		{
			Widget row = StampEntryRow(g, e, current);
			if (row && g.IsMagnified(e))
				RK29_MenuRowKit.ShowMagnifiedBadge(row, "RowMagIcon");

			if (row && g.IsSpecialtyGroup())
				RK29_MenuRowKit.FillSpecialty(row, e);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! As tall as the other answers: a shorter row read as a heading.
	protected void StampNoneRow(notnull RK29_ResolvedGroup g, RK29_ResolvedEntry current)
	{
		// a None withheld by a rule is left out, not grayed: no entry stands behind it to say what blocked it
		if (!g.NoneAllowed())
			return;

		Widget noneRow = RK29_MenuRowKit.StampTile(m_wColDetail, "None");
		if (!noneRow)
			return;

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId);

		// an empty picture box reads as a picture that failed to load
		Widget noneIcon = noneRow.FindAnyWidget("RowNoneIcon");
		if (noneIcon)
			noneIcon.SetVisible(true);

		Light(noneRow, current == null);
		ShowExclusionWarning(noneRow, g.m_aNoneExcludes);

		Attach(noneRow, "RowButton", RK29_EMenuRowKind.DETAIL_ENTRY, stamped);
	}

	//------------------------------------------------------------------------------------------------
	//! `label` "" = the entry's own.
	protected Widget StampEntryRow(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		RK29_ResolvedEntry current, string label = "")
	{
		if (label == "")
			label = e.Label();

		Widget row = RK29_MenuRowKit.StampTile(m_wColDetail, label);
		if (!row)
			return null;

		RK29_MenuRowRef stamped = RK29_MenuRowRef.Of(g.m_sId, e.m_sId);

		if (g.m_bIsOpticsPoint)
			RK29_MenuRowKit.ShowZoomText(row, e.Picture());

		Light(row, current && current.m_sId == e.m_sId);

		RK29_MenuRowKit.FillPreview(row, e.Picture());
		RK29_MenuRowKit.FillGearSetIcon(row, e);

		// before the return: a grayed row keeps its marks
		ShowEntryMarks(row, e);

		if (e.m_bBlocked)
		{
			StampBlocked(row, row.FindAnyWidget("RowButton"), g, e);
			return row;
		}

		ShowExclusionWarning(row, e.m_aExcludes);

		Attach(row, "RowButton", RK29_EMenuRowKind.DETAIL_ENTRY, stamped);
		return row;
	}

	//------------------------------------------------------------------------------------------------
	//! outSupply is null for a group without a budget.
	protected string CountedHeaderCaption(notnull RK29_ResolvedGroup g,
		out RK29_EHeaderFlags outFlags, out RK29_HeaderSupply outSupply)
	{
		outFlags = RK29_EHeaderFlags.NONE;
		outSupply = null;

		if (g.m_eKind != RK29_EChoiceKind.BUDGETED || g.m_iBudget <= 0)
			return g.m_sDisplayName;

		outFlags = RK29_EHeaderFlags.SUPPLY;
		outSupply = new RK29_HeaderSupply();
		outSupply.m_iSpend = m_Edit.SpendOf(g);
		outSupply.m_iMin = g.m_iBudgetMin;
		outSupply.m_iMax = g.m_iBudget;
		return g.m_sDisplayName;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnAttachmentGroupClicked(notnull RK29_MenuRowRef stamped)
	{
		if (stamped.m_bVersions)
		{
			m_sOpenAttachmentGroup = RK29_MenuRowKit.VersionFoldId(stamped.m_sGroup);
			m_bHostListOpen = false;
			BuildDetail();
			return;
		}

		m_sOpenAttachmentGroup = stamped.m_sGroup;
		m_bHostListOpen = false;
		BuildDetail();
	}

	//------------------------------------------------------------------------------------------------
	protected void ToggleHostList()
	{
		m_bHostListOpen = !m_bHostListOpen;
		m_sOpenAttachmentGroup = "";
		BuildDetail();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnGunFilterClicked(notnull RK29_MenuRowRef stamped)
	{
		if (stamped.m_eGunCategory == RK29_EGunCategory.NONE)
			m_GunFilter.PickAllTypes();
		else if (RK29_GunFilter.IsMark(stamped.m_eGunCategory))
			m_GunFilter.ToggleMark(stamped.m_eGunCategory);
		else
			m_GunFilter.ToggleType(stamped.m_eGunCategory, stamped.m_iListedGunTypes);

		BuildDetail();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnDetailClicked(notnull RK29_MenuRowRef stamped)
	{
		ClearInnerFold();

		string groupId = stamped.m_sGroup;
		string entryId = stamped.m_sEntry;

		m_Edit.Pick(groupId, entryId);

		// a garment or face paint is best judged on the soldier, so its list closes and the mannequin comes back.
		// A garment with a panel stays open, as a gun does: the pick may be what lets it take a part. A counted
		// group stays open because its numbers are still being edited
		RK29_ResolvedGroup picked = m_Edit.Group(groupId);
		if (picked && (picked.IsClothingGroup() || picked.IsGarmentAttachmentGroup())
			&& !RK29_MenuRowKit.SlotHostsAttachment(m_Edit.Groups(), GarmentSlotOf(picked))
			&& !OpensAsGarmentPanel(picked))
			SetOpenGroup("");
		else if (picked && picked.IsFacePaintGroup())
			SetOpenGroup("");

		m_Menu.AfterPickChanged();
	}

	//------------------------------------------------------------------------------------------------
	//! The slot a garment fills, or the slot of the garment a part sits on.
	protected string GarmentSlotOf(notnull RK29_ResolvedGroup g)
	{
		if (g.IsClothingGroup())
			return g.m_sWornSlot;

		return g.m_sGarmentSlot;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnRowClicked(RK29_EMenuRowKind kind, RK29_MenuRowRef stamped, int button)
	{
		if (!stamped)
			return;

		switch (kind)
		{
			case RK29_EMenuRowKind.DETAIL_ENTRY: OnDetailClicked(stamped); break;
			case RK29_EMenuRowKind.HOST_FOLD: ToggleHostList(); break;
			case RK29_EMenuRowKind.ATTACHMENT_FOLD: OnAttachmentGroupClicked(stamped); break;
			case RK29_EMenuRowKind.GUN_FILTER: OnGunFilterClicked(stamped); break;
		}
	}
}
